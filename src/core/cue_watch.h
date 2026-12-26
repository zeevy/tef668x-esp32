/*
 * Which audio cue a change on the radio calls for.
 *
 * For using the radio without looking at it. The caller fills a CueView from
 * what the radio and the menu show on each pass, and this compares it with the
 * pass before. So a knob, a key, a touch and a browser all sound the same, and
 * no handler has to know.
 */

#ifndef CORE_CUE_WATCH_H
#define CORE_CUE_WATCH_H

#include <stdbool.h>
#include <stdint.h>

#include "cue.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  CUES_OFF = 0,
  CUES_TONES, /* Ticks and tones. */
  CUES_MORSE, /* The same, with digits and the frequency in Morse. */
  CUES_MODE_COUNT
} CueMode;

/* How long the dial has to rest before the new station is told: the frequency
 * in Morse, or one beep in tones. */
#define CUE_DIAL_REST_MS 800U

typedef struct {
  uint8_t band, bandCount;
  uint32_t freqKHz;
  bool fm; /* The frequency is sent in the dial's figures, without the point. */
  uint8_t
      preset; /* The preset's number while the knob steps presets, else 0. */
  uint8_t tuneMode, tuneModeCount;
  bool quiet; /* Seeking, scanning or DX mode: no frequency is sent. */
  bool menuOpen;
  uint8_t menuDepth;  /* Goes up on entering a group or a row. */
  uint16_t menuAt;    /* The row under the cursor. */
  uint16_t menuCount; /* Rows in that list. */
  int32_t menuValue;  /* The value being changed, 0 when none is. */
  uint8_t typedLen;   /* Digits keyed and not yet entered. */
  char typedLast;     /* The last of them. */
} CueView;

typedef struct {
  CueView last;
  bool seen;
  bool toSend; /* The frequency moved and has not been sent. */
  uint32_t movedMs;
  bool sent; /* A frequency was handed out, and until when it sounds. */
  uint32_t sentUntilMs;
} CueWatch;

/* Whether `view` calls for a cue, which is then put in `out`. A cue with no
 * tones means silence: the dial moved on while a frequency was being sent. */
bool cueWatch(CueWatch *w, CueMode mode, const CueView *view, uint32_t nowMs,
              Cue *out);

#ifdef __cplusplus
}
#endif

#endif
