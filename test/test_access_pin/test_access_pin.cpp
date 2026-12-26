/* Tests for the access PIN and its attempt gate. Runs on a PC. */
#include <unity.h>

#include "core/access_pin.h"

#include <string.h>

void setUp(void) {}
void tearDown(void) {}

static void the_default_pin_is_all_zeros(void) {
  TEST_ASSERT_EQUAL_UINT32(0, ACCESS_PIN_DEFAULT);
  TEST_ASSERT_TRUE(accessPinIsDefault(ACCESS_PIN_DEFAULT));
  TEST_ASSERT_TRUE(accessPinIsDefault(0));
  TEST_ASSERT_FALSE(accessPinIsDefault(1));
  TEST_ASSERT_FALSE(accessPinIsDefault(999999));
}

static void the_default_pin_still_has_to_be_typed_in_full(void) {
  /* The default is public, but it is not a way past the gate without being
   * given. An empty or short entry is still refused. */
  uint32_t value = 0;
  TEST_ASSERT_FALSE(accessPinParse("", &value));
  TEST_ASSERT_FALSE(accessPinParse("0", &value));
  TEST_ASSERT_TRUE(accessPinParse("000000", &value));
  TEST_ASSERT_EQUAL_UINT32(ACCESS_PIN_DEFAULT, value);
}

static void formatting_keeps_the_leading_zeros(void) {
  char out[ACCESS_PIN_DIGITS + 1];
  accessPinFormat(42, out);
  TEST_ASSERT_EQUAL_STRING("000042", out);
  accessPinFormat(999999, out);
  TEST_ASSERT_EQUAL_STRING("999999", out);
  accessPinFormat(0, out);
  TEST_ASSERT_EQUAL_STRING("000000", out);
}

static void formatting_wraps_a_value_that_is_too_big(void) {
  char out[ACCESS_PIN_DIGITS + 1];
  accessPinFormat(1000007, out);
  TEST_ASSERT_EQUAL_STRING("000007", out);
}

static void parsing_takes_six_digits_and_nothing_else(void) {
  uint32_t value = 0;
  TEST_ASSERT_TRUE(accessPinParse("000042", &value));
  TEST_ASSERT_EQUAL_UINT32(42, value);
  TEST_ASSERT_FALSE(accessPinParse("42", &value));
  TEST_ASSERT_FALSE(accessPinParse("0000420", &value));
  TEST_ASSERT_FALSE(accessPinParse("00 042", &value));
  TEST_ASSERT_FALSE(accessPinParse("12345a", &value));
  TEST_ASSERT_FALSE(accessPinParse(NULL, &value));
}

static void a_right_pin_opens_the_gate(void) {
  AccessPinGate gate;
  accessPinGateReset(&gate);
  TEST_ASSERT_TRUE(accessPinGateCheck(&gate, 123456, 123456, 1000));
  TEST_ASSERT_FALSE(accessPinGateLocked(&gate, 1000));
}

static void four_wrong_attempts_do_not_lock_the_gate(void) {
  AccessPinGate gate;
  accessPinGateReset(&gate);
  for (int i = 0; i < ACCESS_PIN_MAX_ATTEMPTS - 1; i++) {
    TEST_ASSERT_FALSE(accessPinGateCheck(&gate, 123456, 111111, 1000));
  }
  TEST_ASSERT_FALSE(accessPinGateLocked(&gate, 1000));
  TEST_ASSERT_TRUE(accessPinGateCheck(&gate, 123456, 123456, 1000));
}

static void the_fifth_wrong_attempt_locks_the_gate(void) {
  AccessPinGate gate;
  accessPinGateReset(&gate);
  for (int i = 0; i < ACCESS_PIN_MAX_ATTEMPTS; i++) {
    TEST_ASSERT_FALSE(accessPinGateCheck(&gate, 123456, 111111, 1000));
  }
  TEST_ASSERT_TRUE(accessPinGateLocked(&gate, 1000));
  /* Even the right PIN is refused while the lock holds. */
  TEST_ASSERT_FALSE(accessPinGateCheck(&gate, 123456, 123456, 1000));
}

static void a_right_attempt_clears_the_wrong_count(void) {
  AccessPinGate gate;
  accessPinGateReset(&gate);
  for (int i = 0; i < ACCESS_PIN_MAX_ATTEMPTS - 1; i++) {
    accessPinGateCheck(&gate, 123456, 111111, 1000);
  }
  TEST_ASSERT_TRUE(accessPinGateCheck(&gate, 123456, 123456, 1000));
  /* Four more wrong attempts must still not lock, because the count reset. */
  for (int i = 0; i < ACCESS_PIN_MAX_ATTEMPTS - 1; i++) {
    accessPinGateCheck(&gate, 123456, 111111, 1000);
  }
  TEST_ASSERT_FALSE(accessPinGateLocked(&gate, 1000));
}

static void the_lock_is_exactly_one_minute(void) {
  AccessPinGate gate;
  accessPinGateReset(&gate);
  const uint32_t now = 1000;
  for (int i = 0; i < ACCESS_PIN_MAX_ATTEMPTS; i++) {
    accessPinGateCheck(&gate, 123456, 111111, now);
  }
  /* One millisecond before the minute is up, still locked. */
  TEST_ASSERT_TRUE(accessPinGateLocked(&gate, now + ACCESS_PIN_LOCKOUT_MS - 1));
  /* On the boundary, open. */
  TEST_ASSERT_FALSE(accessPinGateLocked(&gate, now + ACCESS_PIN_LOCKOUT_MS));
  TEST_ASSERT_FALSE(
      accessPinGateLocked(&gate, now + ACCESS_PIN_LOCKOUT_MS + 1));
}

/* Nobody may try for weeks, and the finished lock must not come back when
 * the clock is more than half way round. */
static void a_finished_lock_stays_finished(void) {
  AccessPinGate gate;
  accessPinGateReset(&gate);
  for (int i = 0; i < ACCESS_PIN_MAX_ATTEMPTS; i++) {
    accessPinGateCheck(&gate, 123456, 1, 1000);
  }
  const uint32_t later = 1000 + 25UL * 86400000UL;
  TEST_ASSERT_FALSE(accessPinGateLocked(&gate, later));
  TEST_ASSERT_EQUAL_UINT32(0, accessPinGateRetryAfterMs(&gate, later));
  TEST_ASSERT_TRUE(accessPinGateCheck(&gate, 123456, 123456, later));
}

static void hammering_a_locked_gate_does_not_extend_the_lock(void) {
  AccessPinGate gate;
  accessPinGateReset(&gate);
  const uint32_t now = 1000;
  for (int i = 0; i < ACCESS_PIN_MAX_ATTEMPTS; i++) {
    accessPinGateCheck(&gate, 123456, 111111, now);
  }
  uint32_t lockedUntil = now + ACCESS_PIN_LOCKOUT_MS;
  for (int i = 0; i < 50; i++) {
    accessPinGateCheck(&gate, 123456, 111111, now + 100);
  }
  TEST_ASSERT_FALSE(accessPinGateLocked(&gate, lockedUntil));
}

static void the_gate_opens_again_after_the_lock_runs_out(void) {
  AccessPinGate gate;
  accessPinGateReset(&gate);
  const uint32_t now = 1000;
  for (int i = 0; i < ACCESS_PIN_MAX_ATTEMPTS; i++) {
    accessPinGateCheck(&gate, 123456, 111111, now);
  }
  TEST_ASSERT_TRUE(
      accessPinGateCheck(&gate, 123456, 123456, now + ACCESS_PIN_LOCKOUT_MS));
}

static void the_gate_still_works_across_the_millisecond_wrap(void) {
  AccessPinGate gate;
  accessPinGateReset(&gate);
  /* Thirty seconds before the counter wraps, so the lock expires after it. */
  const uint32_t now = 0xFFFFFFFFUL - 30000UL;
  for (int i = 0; i < ACCESS_PIN_MAX_ATTEMPTS; i++) {
    accessPinGateCheck(&gate, 123456, 111111, now);
  }
  /* Ten seconds later the counter has not wrapped and the lock holds. */
  TEST_ASSERT_TRUE(accessPinGateLocked(&gate, now + 10000UL));
  /* Forty seconds later the counter has wrapped but the minute is not up, so
   * the lock still holds. This is the case a naive comparison gets wrong. */
  TEST_ASSERT_TRUE(accessPinGateLocked(&gate, now + 40000UL));
  /* Seventy seconds later the minute is up and the lock is over. */
  TEST_ASSERT_FALSE(accessPinGateLocked(&gate, now + 70000UL));
}

static void the_retry_wait_counts_down(void) {
  AccessPinGate gate;
  accessPinGateReset(&gate);
  const uint32_t now = 1000;
  TEST_ASSERT_EQUAL_UINT32(0, accessPinGateRetryAfterMs(&gate, now));
  for (int i = 0; i < ACCESS_PIN_MAX_ATTEMPTS; i++) {
    accessPinGateCheck(&gate, 123456, 111111, now);
  }
  TEST_ASSERT_EQUAL_UINT32(ACCESS_PIN_LOCKOUT_MS,
                           accessPinGateRetryAfterMs(&gate, now));
  TEST_ASSERT_EQUAL_UINT32(ACCESS_PIN_LOCKOUT_MS - 5000,
                           accessPinGateRetryAfterMs(&gate, now + 5000));
  TEST_ASSERT_EQUAL_UINT32(
      0, accessPinGateRetryAfterMs(&gate, now + ACCESS_PIN_LOCKOUT_MS));
}

/* The editor starts from the PIN it was given, on the first digit. */
static void the_editor_starts_from_the_pin_on_the_first_digit(void) {
  AccessPinEdit e;
  accessPinEditBegin(&e, 482917);
  const uint8_t want[ACCESS_PIN_DIGITS] = {4, 8, 2, 9, 1, 7};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(want, e.digit, ACCESS_PIN_DIGITS);
  TEST_ASSERT_EQUAL_UINT8(0, e.at);
  TEST_ASSERT_EQUAL_UINT32(482917, accessPinEditValue(&e));
  accessPinEditBegin(&e, 7);
  TEST_ASSERT_EQUAL_UINT32(7, accessPinEditValue(&e));
  TEST_ASSERT_EQUAL_UINT8(0, e.digit[0]);
}

/* A turn changes only the digit being set, and goes round past 9 and 0,
 * however many clicks it is. */
static void a_turn_changes_one_digit_and_goes_round(void) {
  AccessPinEdit e;
  accessPinEditBegin(&e, 0);
  accessPinEditTurn(&e, 1);
  TEST_ASSERT_EQUAL_UINT32(100000, accessPinEditValue(&e));
  accessPinEditTurn(&e, -2);
  TEST_ASSERT_EQUAL_UINT8(9, e.digit[0]);
  accessPinEditTurn(&e, 1);
  TEST_ASSERT_EQUAL_UINT8(0, e.digit[0]);
  accessPinEditTurn(&e, 23);
  TEST_ASSERT_EQUAL_UINT8(3, e.digit[0]);
  accessPinEditTurn(&e, -37);
  TEST_ASSERT_EQUAL_UINT8(6, e.digit[0]);
  TEST_ASSERT_EQUAL_UINT32(600000, accessPinEditValue(&e));
}

/* A press moves on, and the sixth finishes the PIN without going past it. */
static void the_sixth_press_finishes_the_pin(void) {
  AccessPinEdit e;
  accessPinEditBegin(&e, 123456);
  for (int i = 0; i < ACCESS_PIN_DIGITS - 1; i++) {
    TEST_ASSERT_FALSE(accessPinEditNext(&e));
    TEST_ASSERT_EQUAL_UINT8(i + 1, e.at);
  }
  TEST_ASSERT_TRUE(accessPinEditNext(&e));
  TEST_ASSERT_EQUAL_UINT8(ACCESS_PIN_DIGITS - 1, e.at);
  TEST_ASSERT_TRUE(accessPinEditNext(&e));
  TEST_ASSERT_EQUAL_UINT32(123456, accessPinEditValue(&e));
}

/* Typed digits fill in from the left and the sixth finishes it; a digit
 * past 9 is refused and changes nothing. */
static void typed_digits_fill_in_and_the_sixth_finishes(void) {
  AccessPinEdit e;
  accessPinEditBegin(&e, 999999);
  const uint8_t keys[] = {4, 8, 2, 9, 1};
  for (size_t i = 0; i < sizeof(keys); i++) {
    TEST_ASSERT_FALSE(accessPinEditType(&e, keys[i]));
  }
  TEST_ASSERT_FALSE(accessPinEditType(&e, 10));
  TEST_ASSERT_EQUAL_UINT8(5, e.at);
  TEST_ASSERT_EQUAL_UINT32(482919, accessPinEditValue(&e));
  TEST_ASSERT_TRUE(accessPinEditType(&e, 7));
  TEST_ASSERT_EQUAL_UINT32(482917, accessPinEditValue(&e));
}

/* Back steps to the digit before and keeps it until it is set again; on the
 * first digit there is nothing to go back to. */
static void back_steps_to_the_digit_before(void) {
  AccessPinEdit e;
  accessPinEditBegin(&e, 0);
  TEST_ASSERT_FALSE(accessPinEditBack(&e));
  TEST_ASSERT_EQUAL_UINT8(0, e.at);
  TEST_ASSERT_FALSE(accessPinEditType(&e, 4));
  TEST_ASSERT_FALSE(accessPinEditType(&e, 9));
  TEST_ASSERT_TRUE(accessPinEditBack(&e));
  TEST_ASSERT_EQUAL_UINT8(1, e.at);
  TEST_ASSERT_EQUAL_UINT32(490000, accessPinEditValue(&e));
  TEST_ASSERT_FALSE(accessPinEditType(&e, 8));
  TEST_ASSERT_EQUAL_UINT8(2, e.at);
  TEST_ASSERT_EQUAL_UINT32(480000, accessPinEditValue(&e));
  /* From the last digit, back to the fifth. */
  e.at = 5;
  TEST_ASSERT_TRUE(accessPinEditBack(&e));
  TEST_ASSERT_EQUAL_UINT8(4, e.at);
}

static void the_editor_does_nothing_with_a_null(void) {
  accessPinEditBegin(NULL, 1);
  accessPinEditTurn(NULL, 1);
  TEST_ASSERT_FALSE(accessPinEditNext(NULL));
  TEST_ASSERT_FALSE(accessPinEditType(NULL, 1));
  TEST_ASSERT_EQUAL_UINT32(0, accessPinEditValue(NULL));
  TEST_ASSERT_FALSE(accessPinEditBack(NULL));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(the_default_pin_is_all_zeros);
  RUN_TEST(the_default_pin_still_has_to_be_typed_in_full);
  RUN_TEST(formatting_keeps_the_leading_zeros);
  RUN_TEST(formatting_wraps_a_value_that_is_too_big);
  RUN_TEST(parsing_takes_six_digits_and_nothing_else);
  RUN_TEST(a_right_pin_opens_the_gate);
  RUN_TEST(four_wrong_attempts_do_not_lock_the_gate);
  RUN_TEST(the_fifth_wrong_attempt_locks_the_gate);
  RUN_TEST(a_right_attempt_clears_the_wrong_count);
  RUN_TEST(the_lock_is_exactly_one_minute);
  RUN_TEST(a_finished_lock_stays_finished);
  RUN_TEST(hammering_a_locked_gate_does_not_extend_the_lock);
  RUN_TEST(the_gate_opens_again_after_the_lock_runs_out);
  RUN_TEST(the_gate_still_works_across_the_millisecond_wrap);
  RUN_TEST(the_retry_wait_counts_down);
  RUN_TEST(the_editor_starts_from_the_pin_on_the_first_digit);
  RUN_TEST(a_turn_changes_one_digit_and_goes_round);
  RUN_TEST(the_sixth_press_finishes_the_pin);
  RUN_TEST(typed_digits_fill_in_and_the_sixth_finishes);
  RUN_TEST(back_steps_to_the_digit_before);
  RUN_TEST(the_editor_does_nothing_with_a_null);
  return UNITY_END();
}
