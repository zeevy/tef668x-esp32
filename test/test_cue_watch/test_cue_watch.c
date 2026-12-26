#include <unity.h>

#include "core/cue_watch.h"

static CueWatch w;
static CueView v;
static Cue c;

void setUp(void) {
  CueWatch ew = {0};
  CueView ev = {0};
  w = ew;
  v = ev;
  v.bandCount = 5;
  v.tuneModeCount = 4;
  v.freqKHz = 106400;
  v.fm = true;
}
void tearDown(void) {}

static bool look(CueMode mode, uint32_t ms) {
  return cueWatch(&w, mode, &v, ms, &c);
}

static void nothing_on_the_first_pass_or_when_off(void) {
  TEST_ASSERT_FALSE(look(CUES_MORSE, 0));
  v.band = 1;
  TEST_ASSERT_FALSE(look(CUES_OFF, 10));
  TEST_ASSERT_FALSE(cueWatch(NULL, CUES_TONES, &v, 0, &c));
  TEST_ASSERT_FALSE(cueWatch(&w, CUES_TONES, NULL, 0, &c));
  TEST_ASSERT_FALSE(cueWatch(&w, CUES_TONES, &v, 0, NULL));
}

static void the_menu_sounds_on_open_move_change_and_back(void) {
  look(CUES_TONES, 0);
  v.menuOpen = true;
  v.menuCount = 3;
  TEST_ASSERT_TRUE(look(CUES_TONES, 1));
  TEST_ASSERT_EQUAL_UINT16(800, c.tone[0].hz);
  v.menuAt = 2;
  TEST_ASSERT_TRUE(look(CUES_TONES, 2));
  TEST_ASSERT_EQUAL_UINT16(1800, c.tone[0].hz);
  v.menuDepth = 1;
  TEST_ASSERT_TRUE(look(CUES_TONES, 3));
  TEST_ASSERT_EQUAL_UINT16(800, c.tone[0].hz);
  v.menuValue = 5;
  TEST_ASSERT_TRUE(look(CUES_TONES, 4));
  TEST_ASSERT_EQUAL_UINT16(1500, c.tone[0].hz);
  v.menuValue = 4;
  TEST_ASSERT_TRUE(look(CUES_TONES, 5));
  TEST_ASSERT_EQUAL_UINT16(900, c.tone[0].hz);
  v.menuDepth = 0;
  TEST_ASSERT_TRUE(look(CUES_TONES, 6));
  TEST_ASSERT_EQUAL_UINT16(1200, c.tone[0].hz);
  v.menuOpen = false;
  TEST_ASSERT_TRUE(look(CUES_TONES, 7));
  TEST_ASSERT_FALSE(look(CUES_TONES, 8));
}

static void keyed_digits_sound_and_entering_them_does_not(void) {
  look(CUES_TONES, 0);
  v.typedLen = 1;
  v.typedLast = '1';
  TEST_ASSERT_TRUE(look(CUES_TONES, 1));
  TEST_ASSERT_EQUAL_UINT16(740, c.tone[0].hz);
  v.typedLen = 2;
  TEST_ASSERT_TRUE(look(CUES_MORSE, 2));
  TEST_ASSERT_EQUAL_UINT8(5, c.count);
  v.typedLen = 1;
  TEST_ASSERT_TRUE(look(CUES_TONES, 3));
  TEST_ASSERT_EQUAL_UINT16(450, c.tone[0].hz);
  v.typedLen = 0;
  TEST_ASSERT_FALSE(look(CUES_TONES, 4));
}

static void band_and_mode_tick_by_position(void) {
  look(CUES_TONES, 0);
  v.band = 4;
  TEST_ASSERT_TRUE(look(CUES_TONES, 1));
  TEST_ASSERT_EQUAL_UINT16(1800, c.tone[0].hz);
  v.tuneMode = 1;
  TEST_ASSERT_TRUE(look(CUES_TONES, 2));
  TEST_ASSERT_EQUAL_UINT16(1000, c.tone[0].hz);
}

static void the_frequency_is_sent_once_the_dial_rests(void) {
  look(CUES_MORSE, 0);
  v.freqKHz = 100000;
  TEST_ASSERT_FALSE(look(CUES_MORSE, 100));
  TEST_ASSERT_FALSE(look(CUES_MORSE, 100 + CUE_DIAL_REST_MS - 1));
  TEST_ASSERT_TRUE(look(CUES_MORSE, 100 + CUE_DIAL_REST_MS));
  /* 100.0 is sent as 1000: four digits of five tones. */
  TEST_ASSERT_EQUAL_UINT8(20, c.count);
  TEST_ASSERT_FALSE(look(CUES_MORSE, 5000));
}

static void in_tones_a_new_station_gives_one_beep_once_the_dial_rests(void) {
  look(CUES_TONES, 0);
  v.preset = 3;
  v.freqKHz = 98300;
  TEST_ASSERT_FALSE(look(CUES_TONES, 100));
  TEST_ASSERT_FALSE(look(CUES_TONES, 100 + CUE_DIAL_REST_MS - 1));
  TEST_ASSERT_TRUE(look(CUES_TONES, 100 + CUE_DIAL_REST_MS));
  TEST_ASSERT_EQUAL_UINT8(1, c.count);
  TEST_ASSERT_EQUAL_UINT16(1000, c.tone[0].hz);
  TEST_ASSERT_FALSE(look(CUES_TONES, 5000));
  /* A band change has its own tick, and no second beep after it. */
  v.band = 1;
  v.freqKHz = 999;
  TEST_ASSERT_TRUE(look(CUES_TONES, 6000));
  TEST_ASSERT_FALSE(look(CUES_TONES, 9000));
}

static void am_and_two_decimals_read_as_the_dial_does(void) {
  look(CUES_MORSE, 0);
  v.fm = false;
  v.freqKHz = 7390;
  look(CUES_MORSE, 1);
  TEST_ASSERT_TRUE(look(CUES_MORSE, 2000));
  TEST_ASSERT_EQUAL_UINT8(20, c.count);
  v.fm = true;
  v.freqKHz = 87550;
  look(CUES_MORSE, 3000);
  TEST_ASSERT_TRUE(look(CUES_MORSE, 5000));
  TEST_ASSERT_EQUAL_UINT8(20, c.count);
}

static void a_preset_gives_its_number_first(void) {
  look(CUES_MORSE, 0);
  v.preset = 12;
  v.freqKHz = 98500;
  look(CUES_MORSE, 1);
  TEST_ASSERT_TRUE(look(CUES_MORSE, 2000));
  /* 12, a longer gap, then 985. */
  TEST_ASSERT_EQUAL_UINT8(25, c.count);
  TEST_ASSERT_EQUAL_UINT16(7 * CUE_MORSE_UNIT_MS, c.tone[9].offMs);
}

static void moving_on_stops_a_frequency_and_sends_the_new_one(void) {
  look(CUES_MORSE, 0);
  v.freqKHz = 100000;
  look(CUES_MORSE, 1);
  TEST_ASSERT_TRUE(look(CUES_MORSE, 1000));
  v.freqKHz = 100100;
  TEST_ASSERT_TRUE(look(CUES_MORSE, 2000));
  TEST_ASSERT_EQUAL_UINT8(0, c.count);
  TEST_ASSERT_FALSE(look(CUES_MORSE, 2000 + CUE_DIAL_REST_MS - 1));
  TEST_ASSERT_TRUE(look(CUES_MORSE, 2000 + CUE_DIAL_REST_MS));
  TEST_ASSERT_EQUAL_UINT8(20, c.count);
  /* Once it has finished sounding there is nothing to stop. */
  v.freqKHz = 100200;
  TEST_ASSERT_FALSE(look(CUES_MORSE, 60000));
}

static void two_presets_on_one_frequency_are_both_sent(void) {
  look(CUES_MORSE, 0);
  v.preset = 1;
  look(CUES_MORSE, 1);
  v.preset = 2;
  look(CUES_MORSE, 2);
  TEST_ASSERT_TRUE(look(CUES_MORSE, 2000));
}

static void seeking_and_the_menu_send_no_frequency(void) {
  look(CUES_MORSE, 0);
  v.quiet = true;
  v.freqKHz = 100000;
  look(CUES_MORSE, 1);
  TEST_ASSERT_FALSE(look(CUES_MORSE, 5000));
  /* A seek stopped where it stands is sent after the rest. */
  v.quiet = false;
  TEST_ASSERT_FALSE(look(CUES_MORSE, 5001));
  TEST_ASSERT_TRUE(look(CUES_MORSE, 5000 + CUE_DIAL_REST_MS));
  v.freqKHz = 101000;
  look(CUES_MORSE, 20000);
  v.menuOpen = true;
  look(CUES_MORSE, 20001);
  TEST_ASSERT_FALSE(look(CUES_MORSE, 29000));
  /* Closing sounds its tones first and the frequency after them. */
  v.menuOpen = false;
  TEST_ASSERT_TRUE(look(CUES_MORSE, 29001));
  TEST_ASSERT_EQUAL_UINT8(2, c.count);
  TEST_ASSERT_FALSE(look(CUES_MORSE, 29002));
  TEST_ASSERT_TRUE(look(CUES_MORSE, 29000 + CUE_DIAL_REST_MS));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(nothing_on_the_first_pass_or_when_off);
  RUN_TEST(the_menu_sounds_on_open_move_change_and_back);
  RUN_TEST(keyed_digits_sound_and_entering_them_does_not);
  RUN_TEST(band_and_mode_tick_by_position);
  RUN_TEST(the_frequency_is_sent_once_the_dial_rests);
  RUN_TEST(am_and_two_decimals_read_as_the_dial_does);
  RUN_TEST(in_tones_a_new_station_gives_one_beep_once_the_dial_rests);
  RUN_TEST(a_preset_gives_its_number_first);
  RUN_TEST(moving_on_stops_a_frequency_and_sends_the_new_one);
  RUN_TEST(two_presets_on_one_frequency_are_both_sent);
  RUN_TEST(seeking_and_the_menu_send_no_frequency);
  return UNITY_END();
}
