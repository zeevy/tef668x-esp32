/* Implementation of the key lock. */
#include "key_lock.h"

#include <stddef.h>

void keyLockSet(KeyLock *k, bool on) {
  if (k == NULL) {
    return;
  }
  k->on = on;
  k->holding = false;
}

bool keyLockOn(const KeyLock *k) {
  return k != NULL && k->on;
}

bool keyLockFeed(KeyLock *k, bool knobDown, uint32_t nowMs) {
  if (!keyLockOn(k)) {
    return false;
  }
  if (!knobDown) {
    k->holding = false;
    return false;
  }
  if (!k->holding) {
    k->holding = true;
    k->since = nowMs;
    return false;
  }
  if ((uint32_t)(nowMs - k->since) < KEY_LOCK_HOLD_MS) {
    return false;
  }
  keyLockSet(k, false);
  return true;
}
