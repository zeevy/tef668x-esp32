/*
 * Sound only for a preset's own station.
 *
 * A preset holds the PI its station sends. While this squelch is in use the
 * audio is shut until that PI has been heard on the dial, so another station
 * on the same frequency, or no station at all, stays silent.
 */

#ifndef CORE_PI_SQUELCH_H
#define CORE_PI_SQUELCH_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How long the audio stays open after the RDS lock is lost. A fade or a
 * passing bridge costs the lock for a second or two, and cutting the sound
 * for that would be worse than what this squelch is there to stop. */
#define PI_SQUELCH_HOLD_MS 3000U

typedef struct {
  uint32_t freqKHz; /* The dial the rest is about. */
  uint32_t heardMs; /* When the wanted PI was last heard with a lock. */
  bool heard;       /* The wanted PI has been heard on this dial. */
} PiSquelch;

/*
 * Whether the audio is to be shut.
 *
 * `active` is false whenever the squelch has no say: it is switched off, the
 * radio is not stepping through presets, or RDS is not read. `want` is the
 * preset's PI, 0 when it holds none, and then it has no say either. `hasPi`,
 * `pi` and `synced` are the RDS decoder's. The first call for a new dial
 * always shuts, since the decoder may still hold what the last station sent.
 */
bool piSquelchShut(PiSquelch *s, bool active, uint16_t want, uint32_t freqKHz,
                   bool hasPi, uint16_t pi, bool synced, uint32_t nowMs);

#ifdef __cplusplus
}
#endif

#endif
