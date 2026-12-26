#include "cue_task.h"

#include <Arduino.h>

#include "band_scan_task.h"
#include "core/cue_watch.h"
#include "input_task.h"
#include "menu_task.h"
#include "radio_task.h"

/* How often the radio is looked at. Fast enough that a tick follows the knob,
 * slow enough that copying the snapshot costs the loop nothing to notice. */
#define CUE_LOOK_MS 30U

static CueMode sMode = CUES_OFF;
static CueWatch sWatch;

void cueTaskSetMode(uint8_t mode) {
  sMode = mode < CUES_MODE_COUNT ? (CueMode)mode : CUES_OFF;
}

void cueTaskPoll(void) {
  static uint32_t sLookedMs = 0;
  static Cue cue;
  static bool sOn = false;
  static bool sUnsent = false; /* The radio's queue was full. */
  if (sMode == CUES_OFF) {
    if (sOn) {
      /* Switched off while something was still being sent. */
      cue.count = 0;
      sOn = !radioPlayCue(&cue);
    }
    /* Switched on again it starts afresh, with nothing to compare with. */
    sWatch.seen = false;
    sUnsent = false;
    return;
  }
  sOn = true;
  const uint32_t now = millis();
  if (now - sLookedMs < CUE_LOOK_MS) {
    return;
  }
  sLookedMs = now;
  /* Kept off the stack, which the snapshot would take a good part of. */
  static RadioSnapshot snap;
  if (!radioGetSnapshot(&snap)) {
    return;
  }
  InputStatus input;
  inputStatusGet(&input);

  CueView view = {};
  view.band = (uint8_t)snap.settings.band;
  view.bandCount = BAND_COUNT;
  view.freqKHz = snap.settings.freqKHz;
  view.fm = bandModulation(snap.settings.band) == MODULATION_FM;
  view.tuneMode = (uint8_t)snap.settings.tuneMode;
  view.preset = snap.settings.tuneMode == TUNE_MODE_MEMORY &&
                        snap.memorySlot != MEMORY_NO_SLOT
                    ? (uint8_t)(snap.memorySlot + 1)
                    : 0;
  view.tuneModeCount = TUNE_MODE_COUNT;
  /* A command in the queue ends a level sweep early, and the radio is muted
   * through one, so nothing is sent while one runs. */
  const bool sweeping = radioSweepBusy();
  view.quiet = sweeping || snap.seeking || bandScanActive() ||
               snap.settings.dxBandwidthKHz != 0;
  menuTaskCueView(&view);
  view.typedLen = (uint8_t)strlen(input.typed);
  view.typedLast = view.typedLen != 0 ? input.typed[view.typedLen - 1] : '0';

  if (cueWatch(&sWatch, sMode, &view, now, &cue)) {
    sUnsent = true;
  }
  if (sweeping) {
    sUnsent = false;
  } else if (sUnsent) {
    sUnsent = !radioPlayCue(&cue);
  }
}

void cueTaskBatteryLow(void) {
  /* Nothing is posted during a sweep, which a waiting command would cut. */
  if (sMode != CUES_OFF && !radioSweepBusy()) {
    static Cue cue;
    cueTone(&cue, 400, 300);
    (void)radioPlayCue(&cue);
  }
}
