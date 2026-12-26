/*
 * The key lock: a radio carried in a bag ignores its keys, its knob and its
 * glass until the tuning knob is held.
 *
 * Only the lock and the hold that opens it are here. What is ignored while it
 * is on is up to the caller. No pins and no clock of its own, so the hold can
 * be tested on a PC.
 */
#ifndef CORE_KEY_LOCK_H
#define CORE_KEY_LOCK_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How long the tuning knob is held to open the lock. Well past the 600 ms
 * long press, so a bump that would log a station does not open it. */
#define KEY_LOCK_HOLD_MS 2000

/* Zero it before first use, which is open. */
typedef struct {
  bool on;
  bool holding;   /* The knob was down at the last feed. */
  uint32_t since; /* When this hold began, ms. */
} KeyLock;

/* Lock or open. Either forgets a hold under way. */
void keyLockSet(KeyLock *k, bool on);

bool keyLockOn(const KeyLock *k);

/*
 * Feed the knob's level. True once, on the call where a long enough hold
 * opens the lock. Safe across the wrap of the millisecond count.
 */
bool keyLockFeed(KeyLock *k, bool knobDown, uint32_t nowMs);

#ifdef __cplusplus
}
#endif

#endif /* CORE_KEY_LOCK_H */
