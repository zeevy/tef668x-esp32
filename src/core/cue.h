/*
 * The short tone sequences the radio plays, and where each stands in time.
 *
 * A cue is what a beep or an audio cue sounds like: up to CUE_TONES_MAX tones,
 * each followed by a gap. Plain data, so it can be built on one task and
 * played on another.
 */

#ifndef CORE_CUE_H
#define CORE_CUE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Room for a two digit preset number and a five digit frequency in Morse, at
 * most five tones each. */
#define CUE_TONES_MAX 35
/* One Morse unit, which is 20 words a minute. */
#define CUE_MORSE_UNIT_MS 60U
#define CUE_MORSE_HZ 700U

typedef struct {
  uint16_t hz;
  uint16_t onMs;
  uint16_t offMs;
} CueTone;

typedef struct {
  uint8_t count;
  CueTone tone[CUE_TONES_MAX];
} Cue;

typedef enum {
  CUE_TONE, /* A tone sounds. */
  CUE_GAP,  /* Between two tones. */
  CUE_DONE, /* Over. */
} CuePart;

/* A cue of one tone. */
void cueTone(Cue *c, uint16_t ms, uint16_t hz);

/* A tick whose pitch rises with `index` among `count`, 600 to 1800 Hz. */
void cuePosition(Cue *c, uint32_t index, uint32_t count);

/* Two tones, for something that opens (low, high) or shuts (high, low). */
void cueTwo(Cue *c, uint16_t firstHz, uint16_t secondHz);

/* Digits in Morse. A space makes the longer gap between two numbers. Anything
 * else in `text` is left out, and what does not fit is cut off. */
void cueMorse(Cue *c, const char *text);

/* How long `c` takes from its start to the end of its last tone. */
uint32_t cueLengthMs(const Cue *c);

/* Where `c` stands `ms` after it began. `hz` is the tone's pitch while one
 * sounds. */
CuePart cueAt(const Cue *c, uint32_t ms, uint16_t *hz);

#ifdef __cplusplus
}
#endif

#endif
