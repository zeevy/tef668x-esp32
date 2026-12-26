#include <unity.h>

#include "core/cue.h"

void setUp(void) {}
void tearDown(void) {}

static void one_tone_sounds_for_its_time(void) {
  Cue c;
  uint16_t hz = 0;
  cueTone(&c, 50, 2000);
  TEST_ASSERT_EQUAL(CUE_TONE, cueAt(&c, 49, &hz));
  TEST_ASSERT_EQUAL_UINT16(2000, hz);
  TEST_ASSERT_EQUAL(CUE_DONE, cueAt(&c, 50, &hz));
  TEST_ASSERT_EQUAL(CUE_DONE, cueAt(NULL, 0, &hz));
}

static void a_length_ends_with_the_last_tone(void) {
  Cue c;
  cueTwo(&c, 800, 1200);
  TEST_ASSERT_EQUAL_UINT32(90, cueLengthMs(&c));
  TEST_ASSERT_EQUAL_UINT32(0, cueLengthMs(NULL));
}

static void a_position_rises_from_600_to_1800(void) {
  Cue c;
  cuePosition(&c, 0, 5);
  TEST_ASSERT_EQUAL_UINT16(600, c.tone[0].hz);
  cuePosition(&c, 4, 5);
  TEST_ASSERT_EQUAL_UINT16(1800, c.tone[0].hz);
  cuePosition(&c, 9, 5);
  TEST_ASSERT_EQUAL_UINT16(1800, c.tone[0].hz);
  cuePosition(&c, 0, 1);
  TEST_ASSERT_EQUAL_UINT16(1200, c.tone[0].hz);
  cuePosition(&c, 0, 0);
  TEST_ASSERT_EQUAL_UINT16(1200, c.tone[0].hz);
}

static void two_tones_have_a_gap_between(void) {
  Cue c;
  uint16_t hz = 0;
  cueTwo(&c, 800, 1200);
  TEST_ASSERT_EQUAL(CUE_GAP, cueAt(&c, 40, &hz));
  TEST_ASSERT_EQUAL(CUE_TONE, cueAt(&c, 45, &hz));
  TEST_ASSERT_EQUAL_UINT16(1200, hz);
  TEST_ASSERT_EQUAL(CUE_DONE, cueAt(&c, 90, &hz));
}

static void morse_of_a_one_is_a_dot_and_four_dashes(void) {
  Cue c;
  cueMorse(&c, "1 x.5");
  TEST_ASSERT_EQUAL_UINT8(10, c.count);
  TEST_ASSERT_EQUAL_UINT16(CUE_MORSE_UNIT_MS, c.tone[0].onMs);
  TEST_ASSERT_EQUAL_UINT16(3 * CUE_MORSE_UNIT_MS, c.tone[1].onMs);
  TEST_ASSERT_EQUAL_UINT16(7 * CUE_MORSE_UNIT_MS, c.tone[4].offMs);
  TEST_ASSERT_EQUAL_UINT16(CUE_MORSE_UNIT_MS, c.tone[5].onMs);
}

static void morse_that_does_not_fit_is_cut(void) {
  Cue c;
  cueMorse(&c, "000000000");
  TEST_ASSERT_EQUAL_UINT8(CUE_TONES_MAX, c.count);
  cueMorse(&c, NULL);
  TEST_ASSERT_EQUAL_UINT8(0, c.count);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(one_tone_sounds_for_its_time);
  RUN_TEST(a_length_ends_with_the_last_tone);
  RUN_TEST(a_position_rises_from_600_to_1800);
  RUN_TEST(two_tones_have_a_gap_between);
  RUN_TEST(morse_of_a_one_is_a_dot_and_four_dashes);
  RUN_TEST(morse_that_does_not_fit_is_cut);
  return UNITY_END();
}
