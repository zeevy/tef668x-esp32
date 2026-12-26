#include "pi_squelch.h"

#include <stddef.h>

bool piSquelchShut(PiSquelch *s, bool active, uint16_t want, uint32_t freqKHz,
                   bool hasPi, uint16_t pi, bool synced, uint32_t nowMs) {
  if (s == NULL) {
    return false;
  }
  if (!active || want == 0) {
    s->freqKHz = 0;
    s->heard = false;
    return false;
  }
  if (s->freqKHz != freqKHz) {
    s->freqKHz = freqKHz;
    s->heard = false;
    return true;
  }
  if (!hasPi || pi != want) {
    s->heard = false;
  } else if (synced) {
    s->heard = true;
    s->heardMs = nowMs;
  }
  return !s->heard || (uint32_t)(nowMs - s->heardMs) > PI_SQUELCH_HOLD_MS;
}
