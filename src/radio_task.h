/*
 * The radio task, the command queue into it, and the snapshot out of it.
 *
 * The radio owns core 0 and the tuner, and nothing else touches that chip.
 * Everything else runs on core 1 and talks to it two ways only: a command goes
 * in through a queue, and a snapshot of the state comes out from behind a lock.
 * No shared variable, ever.
 *
 * That is what stops a slow web request making the radio drop RDS groups,
 * which happens to firmware that runs everything in one cooperative loop.
 *
 * This file sits outside the five layers on purpose. It is a glue file that
 * joins `core/` and `drivers/`, in the same way main.cpp is. Nothing in
 * `core/` may include it.
 */
#ifndef RADIO_TASK_H
#define RADIO_TASK_H

#include <stdbool.h>
#include <stdint.h>

#include "core/cue.h"
#include "core/dx_sweep.h"
#include "core/memory.h"
#include "core/radio.h"
#include "core/rds.h"
#include "core/seek.h"
#include "core/squelch.h"
#include "drivers/tef668x.h"

/*
 * How often the task reads the tuner, in milliseconds.
 *
 * The RDS read below keeps its own faster deadline, and the task wakes for
 * whichever comes first, so on FM it comes round about thirty times a second
 * rather than ten. Measured on the radio: 30.8 ms a round on FM against 99.8
 * on medium wave, which is what 1/0.043 plus 1/0.1 predicts.
 * Only the deadline that is actually due does any work, but the state
 * snapshot goes out on every round either way.
 */
#define RADIO_POLL_INTERVAL_MS 100

/*
 * How often the RDS decoder is asked for a group, in milliseconds.
 *
 * A station sends about 11.4 groups a second, so a group arrives every 87 ms.
 * Asking twice as often is what stops one being overwritten by the next
 * before it has been read, and it is the cadence the reference firmware uses
 * on this same chip.
 */
#define RADIO_RDS_INTERVAL_MS 43

/*
 * How many raw groups are kept for capturing real RDS off the radio.
 *
 * A station sends about 11.4 groups a second, so 128 of them is about eleven
 * seconds. That is long enough that a client polling every second cannot
 * miss one.
 *
 * It costs 2560 bytes, not 1280: the web handler keeps its own copy so that
 * the lock is released before anything goes out on the network. That is the
 * price of the only way to get real groups off this radio, because there is
 * no serial cable on it.
 */
#define RADIO_RDS_RAW_DEPTH 128

/*
 * How long the radio task will wait for the lock to store a raw group, in ms.
 *
 * Short on purpose. The ring is for capturing RDS off the radio, and the tuner
 * cadence matters more than a capture does, so a group is given up rather than
 * the radio task held.
 */
#define RADIO_RDS_RING_WAIT_MS 5

/* One group exactly as the tuner handed it over. */
typedef struct {
  uint16_t block[4]; /* A, B, C, D. */
  /* Two bits per block, block A in the top pair, as the chip packs them. */
  uint8_t error;
} RadioRdsRaw;

/* How many commands can be waiting before a caller is told to try later. */
#define RADIO_QUEUE_DEPTH 8

/* How many command outcomes the snapshot remembers. One per queue slot. */
#define RADIO_OUTCOMES RADIO_QUEUE_DEPTH

/* What the state machine made of one command. */
typedef struct {
  uint32_t ticket;   /* Which command this was. 0 means an unused slot. */
  RadioError result; /* RADIO_OK, or why it was refused. */
} RadioOutcome;

/* Everything a reader needs, copied out in one go so it cannot tear. */
typedef struct {
  RadioSettings settings; /* What the radio is set to. */
  Tef668xQuality quality; /* The last reading from the tuner. */
  /*
   * The signal level, smoothed, in tenths of a dBuV.
   *
   * For anything a person looks at. One reading of this tuner moves several
   * dB between polls on a signal that is not moving, so a meter or a number
   * driven off `quality.levelDbuVTenths` jumps far more than the signal
   * does. Both are published rather than one replacing the other: a sweep
   * wants the reading it took, and a person wants the signal.
   *
   * It is the same running average core/signal.h applies before any of the
   * radio's own decisions. The average is started again on a retune and at
   * the end of a seek, so the first reading from the new station is taken as
   * the answer rather than averaged in with the old one.
   *
   * Starting the average again does not change this field. It holds the last
   * value a reading produced until the next reading arrives, which is what
   * `quality` beside it does, so the two are always from the same read. For
   * the one poll interval after a retune both still describe where the dial
   * was. Zeroing it instead would put a level of 0.0 dBuV on the panel, and
   * a reading of zero is a real reading, so that would be a worse lie than a
   * tenth of a second of an old one.
   */
  int16_t levelSmoothedTenths;
  /*
   * What the volume AGC is doing, so it can be watched rather than guessed
   * at.
   *
   * A working AGC and one that decided to do nothing look identical from
   * outside: both leave the volume alone. These four fields show which.
   *
   * `agcGainDb` is what actually reached the chip, which is not always what
   * the AGC asked for: it is clamped to the range the chip takes.
   * `agcAverageTenths` is the running average of the modulation it works
   * from, in tenths of a per cent, and `agcSettled` says whether that average
   * has seen enough of this station to be worth acting on. `agcOn` says
   * whether the AGC is switched on at all.
   */
  int8_t agcGainDb;
  int16_t agcAverageTenths;
  bool agcSettled;
  bool agcOn;
  /*
   * Whether that level was read at the station this snapshot describes.
   *
   * False for the round or two between a retune and the next reading. The
   * dial moves as soon as the command is worked through, but the reading
   * keeps its own hundred millisecond cadence, so there is a snapshot
   * carrying the new frequency and the previous station's level.
   *
   * Anything that holds a value still has to know. A screen that resets its
   * held reading on the frequency changing, and is then handed the old
   * station's level, latches that instead of the new one and sits there.
   */
  bool levelSmoothedValid;
  /*
   * What the RDS decoder has made of this station.
   *
   * Every band. On AM it is cleared and stays cleared, because the retune
   * onto an AM band resets it and nothing feeds it there, so `synchronised`
   * false and every `has` flag false is the truthful answer rather than a
   * leftover from the last FM station.
   */
  RdsInfo rds;
  Tef668xProcessing processing; /* What the chip is doing to the audio. */
  bool processingValid;         /* False when that read failed or is AM. */
  bool qualityValid;            /* False when the last read failed. */
  /*
   * How many quality reads have come back good.
   *
   * For a reader that has to act once per reading rather than once per look.
   * The screen polls every 40 ms and the tuner is read every 100, so anything
   * that averages or counts would otherwise see the same reading two or three
   * times and run that much faster than it was measured at.
   */
  uint32_t qualityReads;
  bool tunerReady;        /* The tuner started up. */
  Tef668xError lastError; /* What the tuner last complained about. */
  uint32_t sequence;      /* Goes up every time. Spots a stalled task. */
  uint32_t applied;       /* How many commands the task has worked through. */
  /* Where the running seek started, the station a save keeps while it runs.
   * 0 when no seek is running. Beside the other words, so it adds no
   * padding. */
  uint32_t seekFromKHz;
  bool bandwidthWide; /* The adaptive filter is allowed to open. */
  /*
   * What the tuner was last told about the mute.
   *
   * Not the same as settings.muted, which is what the person asked for. The
   * tuner is told that, or silence because the squelch is shut. When the
   * radio has gone quiet for no reason the page can give, the difference
   * between these two is the first thing worth seeing.
   */
  bool tunerMuted;
  SquelchMode squelchMode; /* What decides whether the audio is open. */
  bool squelchOpen;        /* Whether the squelch is letting sound through. */
  /*
   * A seek is running, so the dial is moving on its own.
   *
   * Worth publishing rather than leaving the caller to guess from a
   * frequency that keeps changing. A screen that cannot tell seeking from a
   * person spinning the knob shows the same thing for both.
   */
  bool seeking;
  /* The last seek found a station. False means it came back empty. */
  bool seekFound;
  /* A tone is sounding now. */
  bool beeping;
  /* What Manual is set to, or SQUELCH_THRESHOLD_NOT_SET. */
  int16_t squelchThresholdTenths;
  /*
   * Which stored channel the radio is on, or MEMORY_NO_SLOT, counted from 0.
   *
   * Worked out from the band and the frequency, not from what memory mode
   * last did, so it is true however the radio got there. A station reached
   * with the keypad that happens to be stored shows its slot.
   */
  int16_t memorySlot;
  /* What came of the last few commands, so a caller can be told the truth
   *  about its own one rather than about the state that followed it. */
  RadioOutcome outcomes[RADIO_OUTCOMES];
} RadioSnapshot;

/*
 * Start the radio task.
 *
 * Brings the tuner up, then pins a task to core 0 that owns it. Returns once
 * the task is running, whether or not the tuner came up: a radio with a dead
 * tuner still has to be reachable, because that is how a fix gets installed.
 *
 * All of it is given here rather than posted as commands afterwards. The task
 * unmutes at the end of its first push, so anything sent after that is heard:
 * a frequency posted later gives a burst of noise from the default frequency,
 * and a volume posted later gives a moment at full volume before the knob's
 * value arrives.
 */
bool radioTaskStart(const Settings *settings, const BandPlanConfig *plan,
                    int8_t startVolumeDb);

/*
 * Ask the radio to do something.
 *
 * Safe from any task. Returns as soon as the command is queued, not when it
 * has been carried out, so a caller that needs to see the result reads a
 * snapshot afterwards.
 */
bool radioPost(const RadioCommand *command);

/* What came of asking the radio to do something and waiting for it. */
typedef enum {
  RADIO_POST_DONE, /* The radio has worked through it. */
  RADIO_POST_BUSY, /* The queue was full. Nothing was taken. */
  RADIO_POST_SLOW  /* Taken, but not carried out inside the wait. */
} RadioPostResult;

/*
 * Ask the radio to do something, and wait until it has been done.
 *
 * The same queue as radioPost, but it returns only once the task has taken
 * the command off the queue and published the state that came of it. A
 * snapshot read after this call shows the result, so a caller can report what
 * actually happened rather than what it hoped would happen.
 *
 * Waiting costs one poll interval at worst. It blocks the calling task, never
 * the radio task, so the HTTP API can use it and the radio keeps its cadence.
 *
 * The three answers are kept apart on purpose. A command that was taken but
 * not finished in time is not a command that failed: it is still on the queue
 * and will be carried out. Telling a caller it failed would have them send it
 * again, and the radio would do it twice.
 *
 * RADIO_POST_DONE means the radio dealt with the command, not that it liked
 * it. What it made of it comes back in `result`, which is the state machine's
 * own answer about this exact command rather than a guess made beforehand
 * against a state that may since have moved.
 */
RadioPostResult radioPostAndSettle(const RadioCommand *command, uint32_t waitMs,
                                   RadioError *result);

/* radioPostAndSettle, for a caller that only needs to know the radio carried
 * the command out with no error inside `waitMs`. */
bool radioPostOk(const RadioCommand *command, uint32_t waitMs);

/*
 * How long a scan's end waits for its tune back to be carried out, in ms.
 *
 * One round of the radio task at worst, RADIO_POLL_INTERVAL_MS, and room for
 * the post to take its lock. Not a measured number: a tune back still waiting
 * after it ends the scan anyway and follows in its turn.
 */
#define RADIO_TUNE_BACK_WAIT_MS 300

/*
 * The band plan the radio task is working to.
 *
 * A caller that has to work out which band a frequency is in must use this
 * one, not its own defaults. The two agree today and would stop agreeing the
 * moment the plan comes from settings, and then the answer given to a caller
 * would be about a different band from the one the radio tuned.
 */
bool radioTaskPlan(BandPlanConfig *out);

/*
 * Choose what decides whether the audio is open.
 *
 * Safe from any task.
 */
void radioSetSquelchMode(SquelchMode mode);

/*
 * Start hunting for the next station.
 *
 * Returns as soon as the command is queued. The seek itself takes as long as
 * it takes, up to one full pass of the band, and the snapshot says while it
 * is running. Any other command stops it where it stands.
 */
bool radioSeek(bool up);

/*
 * Sound a short tone.
 *
 * Safe from any task. Returns as soon as it is queued. The tone is played
 * through the tuner's own generator and stops on its own.
 *
 * A radio that is muted stays silent: the tone goes through the same output
 * mute as everything else, and lifting the mute to beep at somebody who asked
 * for quiet would be the wrong way round.
 */
bool radioBeep(uint16_t ms);

bool radioBeepAt(uint16_t ms, uint16_t hz, uint16_t hz2);

/* Play an audio cue, in place of whatever tone is playing. A cue with no
 * tones stops it. Safe from any task. */
bool radioPlayCue(const Cue *cue);

/* Whether a preset stays silent until its own station's PI is heard. Safe
 * from any task. */
void radioSetPiSquelch(bool on);

/*
 * How long the audio ramps down before it is cut, in milliseconds.
 *
 * Zero cuts instantly, which is what switching the ramp off has to mean.
 * Safe from any task.
 */
void radioSetSoftMuteMs(uint16_t ms);

/*
 * Fade the sound down before the radio sleeps, or bring it back.
 *
 * On, the volume walks from where it is to the bottom over `overMs`,
 * AUTO_OFF_FADE_MS for auto off's last half minute and the few seconds of the
 * sleep message for a sleep asked for, on top of the knob's volume and the
 * AGC, which both keep acting on it. Off, it comes back up the unmute's
 * ramp. Nothing is saved: the volume a person set is left as it was. Safe
 * from any task.
 */
void radioSetSleepFade(bool on, uint32_t overMs);

/*
 * Whether the dial wrapping at a band edge makes a sound.
 *
 * Decided here rather than by the caller that turns the knob, because only
 * the radio knows the dial wrapped: the encoder sends a number of steps and
 * never learns where they landed.
 */
void radioSetEdgeBeep(bool on);

/*
 * The level an FM signal has to reach before the auto squelch opens.
 *
 * The channel beside a strong station passes every other test the squelch
 * applies, because the sidebands of the station next door really are in the
 * channel. Only level separates them, and how strong that channel reads
 * depends on where the radio is, so this is settable rather than fixed.
 */
void radioSetSquelchFloor(uint8_t dbuv);

/*
 * Take the audio down and mute, then return.
 *
 * For a reboot or a firmware update, so neither ends in a click. Blocks for
 * the length of the ramp, which is the point: the caller is about to stop the
 * radio, so there is nothing left to be responsive for.
 *
 * **The radio does not come back from this on its own.** The radio task is
 * parked before the ramp starts and stays parked: it reads nothing, writes
 * nothing, publishes nothing and takes nothing off the queue, so the knob,
 * the buttons and the API all stop reaching the tuner. Call it on the way to
 * a restart, or call radioResume if the restart is called off.
 *
 * Parked and not merely silent, because a firmware write holds this for
 * fifteen seconds or more. A radio that is only muted still reads the
 * quality ten times a second and a group twice that on FM, on the same I2C
 * bus this function ramps the audio down on, while the image that is going
 * to replace it is being written.
 *
 * The snapshot stops moving with it, so `GET /api/state` reports the radio
 * as it was when the hush started. That is the truth: it is not tuning, not
 * listening and not measuring anything.
 *
 * It waits up to half a second for the task to answer and carries on if it
 * does not, so a restart is never held up by a busy radio.
 *
 * Safe when the radio task never started, in which case it mutes the tuner
 * and returns.
 */
void radioHush(void);

/*
 * Say a band scan is walking the dial, or has stopped.
 *
 * While it is on the radio treats the scan the way it treats a seek. The
 * audio stays down, with no ramp, and the squelch and the volume AGC are
 * not fed the readings, which are of channels nobody is listening to. The
 * scan's probes leave the dial on each channel until the next one, so
 * without this every channel it passes is heard. When it goes off the
 * audio fades back up on wherever the dial is.
 *
 * Safe from any task except the radio task.
 */
void radioSetScanning(bool on);

/*
 * Let the radio speak again after radioHush.
 *
 * For a caller that hushed the radio for a restart that then did not happen.
 * An update over the air is the case that needs it: the transfer is hushed
 * the moment it starts and can still fail halfway, and without this the
 * radio stays silent until somebody power cycles it while still answering
 * every request with a normal frequency and a good signal.
 *
 * The task starts running again, and its first round takes a fresh reading
 * and a fresh group rather than working through the deadlines it missed
 * while it was parked. The audio comes back up the same ramp an unmute uses.
 * Safe to call when the radio was never hushed, and safe when the task never
 * started.
 */
void radioResume(void);

/* The longest settle time, and the longest gap between two readings, that
 * one probe may ask for, in ms. */
#define RADIO_PROBE_MAX_MS 2000

/* The most the whole probe may take, settle plus every gap, in ms. */
#define RADIO_PROBE_MAX_TOTAL_MS 3000

/* The most readings one probe will take. */
#define RADIO_PROBE_MAX_READS 8

/* Why a probe did not produce readings. */
typedef enum {
  RADIO_PROBE_OK = 0,    /* The readings are in `out`. */
  RADIO_PROBE_REFUSED,   /* The request was not one the radio would take. */
  RADIO_PROBE_NO_READ,   /* It ran, and the tuner did not answer. */
  RADIO_PROBE_NO_ANSWER, /* The radio task never got to it in time. */
  RADIO_PROBE_MOVED      /* The dial was not at `expectKHz`. Nothing done. */
} RadioProbeResult;

/*
 * Tune somewhere, wait, and take fresh readings, the way a seek does.
 *
 * One reading by default, or as many as `reads` asks for. It shows what a
 * seek decides on. `GET /api/state` serves the last polled reading, which is
 * up to a poll interval old and often describes the channel before this one.
 * A seek reads the tuner directly a few tens of milliseconds after its own
 * retune, and whether that reading has settled by then decides the seek.
 *
 * So this walks the same path: the frequency goes out through the ordinary
 * push, then the task waits exactly `settleMs` and reads the tuner. Nothing
 * about it is a special case, so the answer is the one a seek would see.
 *
 * The radio task is doing nothing else while it waits, so the whole probe is
 * capped: `settleMs` plus the gaps between the readings may not exceed
 * RADIO_PROBE_MAX_TOTAL_MS. Without that cap one request could hold the tuner
 * poll, the squelch and the RDS read for sixteen seconds, which reads as the
 * radio having hung.
 *
 * **It leaves the dial where it put it**, like a sweep does. The caller tunes
 * back afterwards.
 *
 * `reads` readings are taken, `gapMs` apart, and `out` has to have room for
 * all of them. More than one answers a different question from the settle
 * time: whether a channel that looks like a station on one reading still
 * looks like one on the next. The shoulder of a strong station drifts with
 * that station's modulation, so whether two readings taken a few tens of
 * milliseconds apart are independent decides whether confirming a candidate
 * is worth anything.
 *
 * `moved` says whether the dial actually went anywhere. Asking about the
 * frequency the radio is already on settles nothing, because there was no
 * retune to settle from, and the reading that comes back is a fully settled
 * one wearing whatever settle time was asked for. A caller measuring settling
 * has to park the dial elsewhere first and check this.
 *
 * `expectKHz`, when not 0, is where the caller last left the dial. If the
 * dial is anywhere else when the probe would run, because a person or a
 * script tuned it in between, the probe does nothing and answers
 * RADIO_PROBE_MOVED. It is checked again in the radio task's own round, so a
 * knob step that arrives while the probe waits is never tuned over. A caller
 * that walks the dial by itself, like the band scan, uses this to let go the
 * moment somebody reaches for it. A running seek counts as moved. By the time
 * this answers RADIO_PROBE_OK or RADIO_PROBE_NO_READ, `radioGetSnapshot`
 * already shows the dial on `khz`, unless somebody tuned since, so `khz` is
 * the right `expectKHz` for the next probe.
 *
 * Blocks the calling task until the radio has done it. Refused while a seek
 * is running or the radio is hushed, and refused for a frequency that is not
 * in the band the radio is on. Safe from any task except the radio task.
 */
RadioProbeResult radioSettleProbe(uint32_t khz, uint16_t settleMs,
                                  uint8_t reads, uint16_t gapMs,
                                  uint32_t expectKHz, Tef668xQuality *out,
                                  bool *moved);

/* What a sweep reads, and through which FM width: 0 for the radio's own,
 * which AM always reads through. */
typedef struct {
  DxSweepRange range;
  uint16_t widthKHz;
} RadioSweepPlan;

/*
 * Sweep the band the radio is on for its level: with a NULL `plan`, every
 * channel from the band's bottom edge in its default step at the width the
 * tuner has, as DX mode does; with a plan, the channels and the width it
 * names. Each channel is read DX_SWEEP_READS times from
 * DX_SWEEP_SETTLE_MS after its tune, DX_SWEEP_SETTLE_AM_MS on AM, and the
 * readings averaged into `out`.
 * Muted, at the width the tuner has or the plan's, which `out` records with
 * how long it took, and the dial and its width put back at the end the way
 * any retune goes.
 *
 * Returns at once. The radio task runs it in its next round that took no
 * command, the whole band in one go, about 4 s on FM and 7.5 s on MW. A
 * command arriving meanwhile, a key or a tune, or radioSweepCancel, ends it
 * between two channels and leaves `out` with no channels, so the radio
 * answers within a channel's time.
 * `out` is the radio task's until radioSweepBusy says false, and the caller
 * leaves it alone until then. Its time is the caller's to fill in.
 *
 * Refused while a sweep or a check is waiting or running, while a band scan
 * or the update check runs, while a seek runs, while the radio is hushed,
 * with no plan off FM, and for a plan dxSweepRangeFits refuses, with a width
 * FM does not have, or with any width but 0 on AM. From the loop task, where every
 * caller is: the plan is kept until the radio task takes the sweep.
 */
bool radioSweepStart(DxSweep *out, const RadioSweepPlan *plan);

/* A sweep is waiting or running. */
bool radioSweepBusy(void);

/* End the sweep under way, or the one waiting, as a command arriving
 * would. Nothing when there is none. */
void radioSweepCancel(void);

/* ---------------------------------------------------- AF_Update checks -- */

/* The most checks one series may ask for. */
#define RADIO_AF_MAX 200

/* One AF_Update check of another channel. */
typedef struct {
  uint32_t atMs;   /* millis() when it was made. */
  int16_t level;   /* Tenths of a dBuV. */
  uint16_t usn;    /* Tenths of a per cent. */
  uint16_t wam;    /* Tenths of a per cent. */
  int16_t offset;  /* Tenths of a kHz. */
  uint16_t status; /* The quality status word, bit 15 the AF flag. */
  uint16_t us;     /* How long the check held the radio task, microseconds. */
  uint8_t err;     /* A Tef668xError; not TEF668X_OK means no reading. */
} RadioAfCheck;

/*
 * A series of AF_Update checks of one channel while the radio stays on its
 * station: `count` of them, `everyMs` apart, each read through `widthKHz`, into
 * the caller's `check`, `count` long. The caller fills those in; the radio task
 * fills `done`, the checks and `ended`.
 */
typedef struct {
  uint32_t khz;
  uint16_t widthKHz; /* One of the tuner's fixed FM widths. */
  uint16_t count;    /* 1 to RADIO_AF_MAX. */
  uint16_t everyMs;  /* 10 to 10000. */
  RadioAfCheck *check;
  uint16_t done;
  bool ended;   /* Finished, or stopped by a tune, a seek, a band change. */
  bool stopped; /* Ended before `count`. */
} RadioAfSeries;

/*
 * Start a series. The radio task runs each check when it is due, between
 * its own rounds, and never touches `out` again once `ended` is set, which
 * radioAfBusy going false says. Until then `out` is the radio task's and
 * the caller reads only radioAfProgress.
 *
 * Refused while one runs, while a sweep waits or runs, during a seek or a
 * hush, off FM, and for a channel outside the band or off the tuner's 10
 * kHz grid, a count, a gap or a width outside the ranges above. Safe from
 * any task but the radio task.
 */
bool radioAfStart(RadioAfSeries *out);

/* A series is running. */
bool radioAfBusy(void);

/* How many checks the running series has made. */
uint16_t radioAfProgress(void);

/* End the running series after the check under way. */
void radioAfCancel(void);

/*
 * The web server is in a call that may be sending a reply. A level sweep does
 * not read its first channel while this is true, up to 200 ms, since the Wi-Fi
 * transmitting raises the level read at that moment. Set by webLoop around the
 * web server's own call; safe from any task.
 */
void radioSetNetServing(bool serving);

/*
 * How fussy seek is about what counts as a station.
 *
 * Safe from any task. Takes effect on the next seek, not on one already
 * running.
 */
void radioSetSeekConfig(const SeekConfig *cfg);

/* What seek is set to now, for a caller that judges channels the same way,
 * such as the band scan. Safe from any task. */
void radioSeekConfig(SeekConfig *out);

void radioSetSquelchThreshold(int16_t tenths);

/*
 * How loud the AGC should bring every station, and how much it may add.
 *
 * A target of 0 switches it off, which is what the radio ships with. Safe
 * from any task; it takes effect on the next reading.
 */
void radioSetAgc(uint8_t targetPercent, uint8_t boostDb);

/*
 * Whether the RDS decoder runs at all.
 *
 * Turning it off stops the 43 ms read, so the radio task goes back to coming
 * round ten times a second on FM instead of about thirty, and everything the
 * decoder held is thrown away rather than left to go stale. Turning it back
 * on starts from nothing on whatever station the dial is on.
 *
 * Safe from any task.
 */
void radioSetRdsEnabled(bool on);

/* Whether the RDS decoder is running. */
bool radioRdsEnabled(void);

/*
 * What the squelch is set to now.
 *
 * Read from where it is kept, not from the snapshot. The snapshot is only
 * republished when the radio task comes round, which is ten times a second on
 * AM and about thirty on FM, so a caller that sets the mode and then reads it
 * back from there gets the value from before it was set.
 */
SquelchMode radioSquelchMode(int16_t *thresholdTenths);

/*
 * Copy out the raw groups the tuner has handed over, oldest first.
 *
 * For capturing real RDS off the radio. The decoded answer is in the snapshot;
 * this is the data it was decoded from.
 *
 * Returns how many groups were written, at most `max`. `firstSequence` is the
 * number of the first one written and `total` is how many have arrived on
 * this station, so a caller polling this can tell whether it missed any
 * between two calls rather than quietly joining two pieces of a broadcast.
 * `dropped` counts groups the ring could not be given because the lock was
 * busy, which is a hole in the capture and not a hole in the broadcast.
 *
 * The ring is emptied on every retune, so it never holds two stations. Until
 * that has happened it serves nothing rather than what it still holds.
 *
 * Safe from any task.
 */
uint16_t radioRdsRaw(RadioRdsRaw *out, uint16_t max, uint32_t *firstSequence,
                     uint32_t *total, uint32_t *dropped);

/*
 * The status word from the last RDS read, exactly as the chip sent it, and
 * whether that read worked at all.
 *
 * A station with no RDS and a bus that is not answering both show no groups.
 * This is what tells them apart without a serial cable.
 *
 * Returns false when the lock was busy and it could not find out, which is a
 * third answer and not the same as a read that has not happened. Nothing is
 * written to `status` or `read` then. A caller that reports false as "not
 * read" is saying something it does not know, and on the AM side "not read"
 * is the true answer, so the two would be indistinguishable.
 *
 * Safe from any task.
 */
bool radioRdsStatus(uint16_t *status, bool *read);

bool radioGetSnapshot(RadioSnapshot *out);

/* Only what the radio is set to, the snapshot's `settings`, for a caller
 * that needs nothing else and should not keep a whole snapshot. The same
 * lock and the same wait as radioGetSnapshot. */
bool radioGetSettings(RadioSettings *out);

/* What the volume AGC is doing to the sound now, `agcGainDb`, for a caller
 * that shows it. False while the AGC is off or the radio could not be read.
 * The same lock and wait as radioGetSettings. */
bool radioAgcGain(int8_t *db);

/* The bytes of the radio task's stack it has never reached since it started,
 * FreeRTOS's high water mark, or 0 before it starts. It reads the task's own
 * record and takes no lock, so any task can ask. */
uint32_t radioTaskStackFree(void);

/*
 * A quality reading in the form the seek's and the DX page's rules read.
 * All zero, and not valid, when `valid` is false. One copy, so a field one
 * of those rules comes to read is filled for all of them.
 */
static inline SeekReading radioSeekReading(const Tef668xQuality *q,
                                           bool valid) {
  SeekReading r = {};
  if (q == NULL || !valid) {
    return r;
  }
  r.valid = true;
  r.levelTenths = q->levelDbuVTenths;
  r.noiseTenths = q->usnTenths;
  r.multipathTenths = q->multipathTenths;
  r.offsetTenths = q->offsetKHzTenths;
  return r;
}

#endif /* RADIO_TASK_H */
