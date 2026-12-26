#include <unity.h>

#include "core/pi_squelch.h"

static PiSquelch s;

void setUp(void) {
  PiSquelch empty = {0, 0, false};
  s = empty;
}
void tearDown(void) {}

static bool at(uint32_t ms, bool hasPi, uint16_t pi, bool synced) {
  return piSquelchShut(&s, true, 0x5201, 106400, hasPi, pi, synced, ms);
}

static void it_has_no_say_when_off_or_with_no_pi_stored(void) {
  TEST_ASSERT_FALSE(
      piSquelchShut(&s, false, 0x5201, 106400, false, 0, false, 0));
  TEST_ASSERT_FALSE(piSquelchShut(&s, true, 0, 106400, false, 0, false, 0));
  TEST_ASSERT_FALSE(piSquelchShut(NULL, true, 1, 106400, false, 0, false, 0));
}

static void it_opens_only_once_the_wanted_pi_is_heard(void) {
  TEST_ASSERT_TRUE(at(0, false, 0, false));
  TEST_ASSERT_TRUE(at(100, false, 0, true));
  TEST_ASSERT_FALSE(at(200, true, 0x5201, true));
}

static void the_first_look_at_a_new_dial_shuts(void) {
  TEST_ASSERT_TRUE(at(0, true, 0x5201, true));
  TEST_ASSERT_FALSE(at(100, true, 0x5201, true));
  TEST_ASSERT_TRUE(
      piSquelchShut(&s, true, 0x5201, 104000, true, 0x5201, true, 200));
}

static void another_pi_shuts_at_once(void) {
  at(0, false, 0, false);
  TEST_ASSERT_FALSE(at(100, true, 0x5201, true));
  TEST_ASSERT_TRUE(at(200, true, 0x5202, true));
}

static void a_lost_lock_is_held_for_a_while(void) {
  at(0, false, 0, false);
  at(1000, true, 0x5201, true);
  TEST_ASSERT_FALSE(at(1000 + PI_SQUELCH_HOLD_MS, true, 0x5201, false));
  TEST_ASSERT_TRUE(at(1001 + PI_SQUELCH_HOLD_MS, true, 0x5201, false));
  TEST_ASSERT_FALSE(at(9000, true, 0x5201, true));
}

static void the_clock_may_wrap(void) {
  at(0xFFFFFF00U, false, 0, false);
  at(0xFFFFFFF0U, true, 0x5201, true);
  TEST_ASSERT_FALSE(at(100, true, 0x5201, false));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(it_has_no_say_when_off_or_with_no_pi_stored);
  RUN_TEST(it_opens_only_once_the_wanted_pi_is_heard);
  RUN_TEST(the_first_look_at_a_new_dial_shuts);
  RUN_TEST(another_pi_shuts_at_once);
  RUN_TEST(a_lost_lock_is_held_for_a_while);
  RUN_TEST(the_clock_may_wrap);
  return UNITY_END();
}
