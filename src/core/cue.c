#include "cue.h"

#include <stddef.h>

#define TICK_MS 30U

static void add(Cue *c, uint16_t hz, uint16_t onMs, uint16_t offMs) {
  if (c->count < CUE_TONES_MAX) {
    CueTone t = {hz, onMs, offMs};
    c->tone[c->count++] = t;
  }
}

void cueTone(Cue *c, uint16_t ms, uint16_t hz) {
  c->count = 0;
  add(c, hz, ms, 0);
}

void cuePosition(Cue *c, uint32_t index, uint32_t count) {
  if (count != 0 && index >= count) {
    index = count - 1;
  }
  const uint32_t hz =
      count > 1 ? 600U + (uint32_t)(1200ULL * index / (count - 1)) : 1200U;
  cueTone(c, TICK_MS, (uint16_t)hz);
}

void cueTwo(Cue *c, uint16_t firstHz, uint16_t secondHz) {
  c->count = 0;
  add(c, firstHz, 35, 10);
  add(c, secondHz, 45, 0);
}

/* Morse for '0' to '9', a dot as '.' and a dash as '-'. */
static const char *morseOf(char ch) {
  static const char *const DIGIT[10] = {"-----", ".----", "..---", "...--",
                                        "....-", ".....", "-....", "--...",
                                        "---..", "----."};
  if (ch >= '0' && ch <= '9') {
    return DIGIT[ch - '0'];
  }
  return NULL;
}

void cueMorse(Cue *c, const char *text) {
  c->count = 0;
  if (text == NULL) {
    return;
  }
  for (; *text != '\0'; text++) {
    if (*text == ' ' && c->count != 0) {
      c->tone[c->count - 1].offMs = 7 * CUE_MORSE_UNIT_MS;
    }
    const char *m = morseOf(*text);
    if (m == NULL) {
      continue;
    }
    for (; *m != '\0'; m++) {
      /* One unit between the parts of a character, three after it. */
      add(c, CUE_MORSE_HZ,
          (uint16_t)(*m == '-' ? 3 * CUE_MORSE_UNIT_MS : CUE_MORSE_UNIT_MS),
          (uint16_t)(m[1] == '\0' ? 3 * CUE_MORSE_UNIT_MS : CUE_MORSE_UNIT_MS));
    }
  }
}

CuePart cueAt(const Cue *c, uint32_t ms, uint16_t *hz) {
  if (c == NULL) {
    return CUE_DONE;
  }
  for (uint8_t i = 0; i < c->count; i++) {
    const CueTone *t = &c->tone[i];
    if (ms < t->onMs) {
      if (hz != NULL) {
        *hz = t->hz;
      }
      return CUE_TONE;
    }
    ms -= t->onMs;
    /* The gap after the last tone is nothing anybody can hear. */
    if (i + 1 < c->count) {
      if (ms < t->offMs) {
        return CUE_GAP;
      }
      ms -= t->offMs;
    }
  }
  return CUE_DONE;
}

uint32_t cueLengthMs(const Cue *c) {
  uint32_t ms = 0;
  for (uint8_t i = 0; c != NULL && i < c->count; i++) {
    ms += c->tone[i].onMs + (i + 1 < c->count ? c->tone[i].offMs : 0U);
  }
  return ms;
}
