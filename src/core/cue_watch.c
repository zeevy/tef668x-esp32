#include "cue_watch.h"

#include <stddef.h>
#include <stdio.h>

#define LOW_HZ 800U
#define HIGH_HZ 1200U

static bool menuCue(const CueView *was, const CueView *is, Cue *out) {
  if (was->menuOpen != is->menuOpen || was->menuDepth != is->menuDepth) {
    const bool deeper =
        !was->menuOpen || (is->menuOpen && is->menuDepth > was->menuDepth);
    cueTwo(out, deeper ? LOW_HZ : HIGH_HZ, deeper ? HIGH_HZ : LOW_HZ);
    return true;
  }
  if (!is->menuOpen) {
    return false;
  }
  if (was->menuAt != is->menuAt) {
    cuePosition(out, is->menuAt, is->menuCount);
    return true;
  }
  if (was->menuValue != is->menuValue) {
    cueTone(out, 30, is->menuValue > was->menuValue ? 1500 : 900);
    return true;
  }
  return false;
}

static bool typedCue(CueMode mode, const CueView *was, const CueView *is,
                     Cue *out) {
  if (is->typedLen > was->typedLen) {
    if (mode == CUES_MORSE) {
      const char text[2] = {is->typedLast, '\0'};
      cueMorse(out, text);
    } else {
      cueTone(out, 30, (uint16_t)(600 + 140 * (is->typedLast - '0')));
    }
    return true;
  }
  /* Entered or dropped whole says nothing: what follows says it. */
  if (is->typedLen != 0 && is->typedLen < was->typedLen) {
    cueTone(out, 30, 450);
    return true;
  }
  return false;
}

bool cueWatch(CueWatch *w, CueMode mode, const CueView *view, uint32_t nowMs,
              Cue *out) {
  if (w == NULL || view == NULL || out == NULL) {
    return false;
  }
  const CueView was = w->last;
  const bool seen = w->seen;
  w->last = *view;
  w->seen = true;
  /* The first pass has nothing to compare with, and switched off there is
   * nothing to say now or later. */
  if (!seen || mode == CUES_OFF) {
    w->toSend = false;
    return false;
  }
  bool cut = false;
  /* Two presets may hold one frequency, and stepping between them is a move
   * too. */
  if (view->band != was.band || view->freqKHz != was.freqKHz ||
      (view->preset != was.preset && view->preset != 0 && was.preset != 0)) {
    w->toSend = true;
    w->movedMs = nowMs;
    /* The frequency still sounding is the one just left. */
    cut = w->sent && (int32_t)(w->sentUntilMs - nowMs) > 0;
    w->sent = false;
  }
  /* The rest is counted from when the frequency could first be sent, so it
   * follows a seek that was stopped, and leaves a closing menu its tones. */
  if (view->quiet || view->menuOpen || view->typedLen != 0) {
    w->movedMs = nowMs;
  }
  if (menuCue(&was, view, out) || typedCue(mode, &was, view, out)) {
    return true;
  }
  if (view->band != was.band) {
    /* In tones the band's tick is the one sound for the move. */
    if (mode == CUES_TONES) {
      w->toSend = false;
    }
    cuePosition(out, view->band, view->bandCount);
    return true;
  }
  if (view->tuneMode != was.tuneMode) {
    cuePosition(out, view->tuneMode, view->tuneModeCount);
    return true;
  }
  if (cut) {
    out->count = 0;
    return true;
  }
  if (!w->toSend || (uint32_t)(nowMs - w->movedMs) < CUE_DIAL_REST_MS) {
    return false;
  }
  w->toSend = false;
  if (mode == CUES_TONES) {
    cueTone(out, 80, 1000);
    return true;
  }
  /* The dial's figures without the point, as they are spoken: 98.5 is 985,
   * 87.55 is 8755. The other bands are in kHz. A preset gives its number
   * first. */
  uint32_t figures = view->freqKHz;
  if (view->fm) {
    figures =
        view->freqKHz % 100 == 0 ? view->freqKHz / 100 : view->freqKHz / 10;
  }
  char text[16];
  if (view->preset != 0) {
    snprintf(text, sizeof(text), "%u %lu", (unsigned)view->preset,
             (unsigned long)figures);
  } else {
    snprintf(text, sizeof(text), "%lu", (unsigned long)figures);
  }
  cueMorse(out, text);
  w->sent = true;
  w->sentUntilMs = nowMs + cueLengthMs(out);
  return true;
}
