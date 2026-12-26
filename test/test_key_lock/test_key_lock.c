/*
 * Tests for the key lock. Runs on a PC.
 *
 * A lock that lets go too early is no lock in a bag, and one that never lets
 * go leaves a radio that looks dead.
 */
#include <unity.h>

#include <stdint.h>
#include <string.h>

#include "core/key_lock.h"

void setUp(void) {}
void tearDown(void) {}

static KeyLock locked(void) {
  KeyLock k;
  memset(&k, 0, sizeof(k));
  keyLockSet(&k, true);
  return k;
}

static void a_zeroed_lock_is_open(void) {
  KeyLock k;
  memset(&k, 0, sizeof(k));
  TEST_ASSERT_FALSE(keyLockOn(&k));
}

static void a_hold_opens_it_at_two_seconds_and_not_before(void) {
  KeyLock k = locked();
  TEST_ASSERT_FALSE(keyLockFeed(&k, true, 1000));
  TEST_ASSERT_FALSE(keyLockFeed(&k, true, 2999));
  TEST_ASSERT_TRUE(keyLockOn(&k));
  TEST_ASSERT_TRUE(keyLockFeed(&k, true, 3000));
  TEST_ASSERT_FALSE(keyLockOn(&k));
  TEST_ASSERT_FALSE(keyLockFeed(&k, true, 3001));
}

static void letting_go_starts_the_hold_again(void) {
  KeyLock k = locked();
  keyLockFeed(&k, true, 1000);
  keyLockFeed(&k, false, 2500);
  keyLockFeed(&k, true, 2600);
  TEST_ASSERT_FALSE(keyLockFeed(&k, true, 4599));
  TEST_ASSERT_TRUE(keyLockFeed(&k, true, 4600));
}

static void locking_a_locked_radio_keeps_it_locked(void) {
  KeyLock k = locked();
  keyLockSet(&k, true);
  TEST_ASSERT_FALSE(keyLockFeed(&k, true, 0));
  TEST_ASSERT_TRUE(keyLockFeed(&k, true, 2000));
}

static void the_hold_counts_across_the_millis_wrap(void) {
  KeyLock k = locked();
  keyLockFeed(&k, true, UINT32_MAX - 999);
  TEST_ASSERT_FALSE(keyLockFeed(&k, true, 999));
  TEST_ASSERT_TRUE(keyLockFeed(&k, true, 1000));
}

static void an_open_lock_takes_no_notice_of_a_hold(void) {
  KeyLock k;
  memset(&k, 0, sizeof(k));
  TEST_ASSERT_FALSE(keyLockFeed(&k, true, 0));
  TEST_ASSERT_FALSE(keyLockFeed(&k, true, 10000));
}

static void locking_again_forgets_a_hold_under_way(void) {
  KeyLock k = locked();
  keyLockFeed(&k, true, 0);
  keyLockSet(&k, false);
  keyLockSet(&k, true);
  TEST_ASSERT_FALSE(keyLockFeed(&k, true, 2000));
  TEST_ASSERT_TRUE(keyLockOn(&k));
}

static void a_null_lock_is_open(void) {
  keyLockSet(NULL, true);
  TEST_ASSERT_FALSE(keyLockOn(NULL));
  TEST_ASSERT_FALSE(keyLockFeed(NULL, true, 0));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(a_zeroed_lock_is_open);
  RUN_TEST(a_hold_opens_it_at_two_seconds_and_not_before);
  RUN_TEST(letting_go_starts_the_hold_again);
  RUN_TEST(locking_a_locked_radio_keeps_it_locked);
  RUN_TEST(the_hold_counts_across_the_millis_wrap);
  RUN_TEST(an_open_lock_takes_no_notice_of_a_hold);
  RUN_TEST(locking_again_forgets_a_hold_under_way);
  RUN_TEST(a_null_lock_is_open);
  return UNITY_END();
}
