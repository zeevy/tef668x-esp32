/*
 * Tests for the schedule lookup. Runs on a PC.
 *
 * A wrong name is worse than none, so most of these are about a line that
 * must not match.
 */
#include <unity.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "core/eibi.h"

void setUp(void) {}
void tearDown(void) {}

static const EibiTime MON_NOON = {12 * 60, 1, 1228};

static bool onAir(const char *line, uint32_t khz, uint16_t minute,
                  uint8_t weekday) {
  const EibiTime t = {minute, weekday, 1228};
  char name[EIBI_NAME_LEN + 1];
  return eibiLineOnAir(line, khz, &t, name);
}

static void the_header_is_known(void) {
  TEST_ASSERT_TRUE(eibiIsHeader("kHz:75;Time(UTC):93;Days:59;ITU:49;"));
  TEST_ASSERT_FALSE(eibiIsHeader("Ch,Frequency,Name"));
  TEST_ASSERT_FALSE(eibiIsHeader(NULL));
}

static void the_name_is_the_fifth_field(void) {
  char name[EIBI_NAME_LEN + 1];
  TEST_ASSERT_TRUE(
      eibiLineOnAir("9500;1100-1300;;CHN;China Radio Int.;E;SAs;;1;;", 9500,
                    &MON_NOON, name));
  TEST_ASSERT_EQUAL_STRING("China Radio Int.", name);
  TEST_ASSERT_FALSE(eibiLineOnAir("9505;1100-1300;;CHN;China;E;SAs;;1;;", 9500,
                                  &MON_NOON, name));
}

static void a_letter_outside_ascii_is_a_question_mark(void) {
  char name[EIBI_NAME_LEN + 1];
  TEST_ASSERT_TRUE(
      eibiLineOnAir("9500;0000-2400;;X;R\xe1"
                    "dio;E;;;1;;",
                    9500, &MON_NOON, name));
  TEST_ASSERT_EQUAL_STRING("R?dio", name);
}

static void half_a_kilohertz_either_way_is_the_same_channel(void) {
  const char *l = "5940.1;0000-2400;;X;A;E;;;1;;";
  TEST_ASSERT_TRUE(onAir(l, 5940, 0, 1));
  TEST_ASSERT_FALSE(onAir(l, 5941, 0, 1));
}

static void the_window_starts_on_its_minute_and_ends_before_it(void) {
  const char *l = "9500;1100-1300;;X;A;E;;;1;;";
  TEST_ASSERT_FALSE(onAir(l, 9500, 11 * 60 - 1, 1));
  TEST_ASSERT_TRUE(onAir(l, 9500, 11 * 60, 1));
  TEST_ASSERT_TRUE(onAir(l, 9500, 13 * 60 - 1, 1));
  TEST_ASSERT_FALSE(onAir(l, 9500, 13 * 60, 1));
}

/* A window over midnight belongs to the day it began on. */
static void a_window_over_midnight(void) {
  const char *l = "9500;2300-0100;Mo;X;A;E;;;1;;";
  TEST_ASSERT_TRUE(onAir(l, 9500, 23 * 60 + 30, 1));
  TEST_ASSERT_TRUE(onAir(l, 9500, 30, 2));
  TEST_ASSERT_FALSE(onAir(l, 9500, 30, 1));
  TEST_ASSERT_FALSE(onAir(l, 9500, 23 * 60 + 30, 2));
  TEST_ASSERT_TRUE(onAir("9500;2300-0100;Su;X;A;E;;;1;;", 9500, 30, 1));
}

static bool days(const char *d, uint8_t weekday) {
  char line[80];
  snprintf(line, sizeof(line), "9500;0000-2400;%s;X;A;E;;;1;;", d);
  return onAir(line, 9500, 720, weekday);
}

static void the_day_forms_of_the_file(void) {
  TEST_ASSERT_TRUE(days("", 3));
  TEST_ASSERT_TRUE(days("irr", 3));
  TEST_ASSERT_TRUE(days("Mo-Fr", 1));
  TEST_ASSERT_TRUE(days("Mo-Fr", 5));
  TEST_ASSERT_FALSE(days("Mo-Fr", 6));
  TEST_ASSERT_TRUE(days("We-Mo", 7));
  TEST_ASSERT_TRUE(days("We-Mo", 1));
  TEST_ASSERT_FALSE(days("We-Mo", 2));
  TEST_ASSERT_TRUE(days("Tu,Th", 4));
  TEST_ASSERT_FALSE(days("Tu,Th", 3));
  TEST_ASSERT_TRUE(days("SaSu", 7));
  TEST_ASSERT_FALSE(days("SaSu", 5));
  TEST_ASSERT_TRUE(days("156", 6));
  TEST_ASSERT_FALSE(days("156", 2));
}

static void a_special_day_or_an_inactive_line_is_left_out(void) {
  TEST_ASSERT_FALSE(days("24Dec", 4));
  TEST_ASSERT_FALSE(days("1.Sa", 6));
  TEST_ASSERT_FALSE(days("Last7", 7));
  TEST_ASSERT_FALSE(days("alt", 1));
  TEST_ASSERT_FALSE(days("altFr", 5));
  TEST_ASSERT_FALSE(onAir("9500;0000-2400;;X;A;E;;;8;;", 9500, 0, 1));
}

static bool between(const char *start, const char *stop, uint16_t date) {
  char line[80];
  snprintf(line, sizeof(line), "9500;0000-2400;;X;A;E;;;6;%s;%s", start, stop);
  const EibiTime t = {720, 1, date};
  char name[EIBI_NAME_LEN + 1];
  return eibiLineOnAir(line, 9500, &t, name);
}

/* The dates are day then month, and a span may run over the new year. */
static void a_line_for_part_of_the_season_keeps_to_its_dates(void) {
  TEST_ASSERT_TRUE(between("0111", "1511", 1101));
  TEST_ASSERT_TRUE(between("0111", "1511", 1115));
  TEST_ASSERT_FALSE(between("0111", "1511", 1116));
  TEST_ASSERT_FALSE(between("0111", "1511", 1228));
  TEST_ASSERT_TRUE(between("1512", "0501", 1228));
  TEST_ASSERT_TRUE(between("1512", "0501", 103));
  TEST_ASSERT_FALSE(between("1512", "0501", 201));
  TEST_ASSERT_TRUE(between("0111", "", 1228));
  TEST_ASSERT_TRUE(between("0111", "", 103));
  TEST_ASSERT_FALSE(between("0111", "", 1031));
  TEST_ASSERT_FALSE(between("", "1511", 1228));
  TEST_ASSERT_FALSE(between("", "", 1228));
}

static void a_damaged_line_matches_nothing(void) {
  TEST_ASSERT_FALSE(onAir("", 9500, 0, 1));
  TEST_ASSERT_FALSE(onAir("9500", 9500, 0, 1));
  TEST_ASSERT_FALSE(onAir("9500;0000-24;;X;A;E;;;1;;", 9500, 0, 1));
  TEST_ASSERT_FALSE(onAir("9500;0000-2400;;X;;E;;;1;;", 9500, 0, 1));
  TEST_ASSERT_FALSE(onAir("kHz:75;Time(UTC):93;Days:59;", 75, 0, 1));
}

static const char *sFile;

static size_t readFile(void *ctx, uint32_t offset, char *out, size_t len) {
  (void)ctx;
  const size_t size = strlen(sFile);
  if (offset >= size) {
    return 0;
  }
  const size_t n = size - offset < len ? size - offset : len;
  memcpy(out, sFile + offset, n);
  return n;
}

static EibiHit find(uint32_t khz) {
  EibiHit h;
  eibiFind(readFile, NULL, (uint32_t)strlen(sFile), khz, &MON_NOON, &h);
  return h;
}

static const char *const FILE_TEXT =
    "kHz:75;Time(UTC):93;Days:59;ITU:49;Station:201;\r\n"
    "153;0000-2400;;ROU;Antena Satelor;R;;;1;;\r\n"
    "5940;0000-2400;;A;First;E;;;1;;\r\n"
    "5940.1;0000-2400;;B;Second;E;;;1;;\r\n"
    "5940;0100-0200;;C;Night only;E;;;1;;\r\n"
    "7220;0000-2400;;D;Low;E;;;1;;\r\n"
    "7220.7;0000-2400;;E;Off by a bit;E;;;1;;\r\n"
    "7220;0000-2400;;F;Out of order;E;;;1;;\r\n"
    "9500;0000-2400;;G;Last one;E;;;1;;\r\n";

static void it_finds_a_frequency_anywhere_in_the_file(void) {
  sFile = FILE_TEXT;
  TEST_ASSERT_EQUAL_STRING("Antena Satelor", find(153).name);
  TEST_ASSERT_EQUAL_STRING("Last one", find(9500).name);
  TEST_ASSERT_EQUAL_STRING("", find(100).name);
  TEST_ASSERT_EQUAL_STRING("", find(6000).name);
  TEST_ASSERT_EQUAL_STRING("", find(20000).name);
}

static void the_others_on_air_are_counted(void) {
  sFile = FILE_TEXT;
  TEST_ASSERT_EQUAL_STRING("First", find(5940).name);
  TEST_ASSERT_EQUAL_UINT8(1, find(5940).others);
  TEST_ASSERT_EQUAL_STRING("Low", find(7220).name);
  TEST_ASSERT_EQUAL_UINT8(1, find(7220).others);
}

/* A large file, so the search has to halve its way down. */
static void it_finds_every_frequency_of_a_large_file(void) {
  static char big[40000];
  size_t at = (size_t)snprintf(big, sizeof(big), "kHz:75;Time(UTC):93;\n");
  for (int i = 0; i < 600; i++) {
    at += (size_t)snprintf(big + at, sizeof(big) - at,
                           "%d;0000-2400;;X;S%d;E;;;1;;\n", 1000 + i * 5, i);
  }
  sFile = big;
  char want[8];
  for (int i = 0; i < 600; i++) {
    snprintf(want, sizeof(want), "S%d", i);
    TEST_ASSERT_EQUAL_STRING(want, find((uint32_t)(1000 + i * 5)).name);
  }
}

static void a_station_listed_twice_is_counted_once(void) {
  sFile =
      "kHz:75;Time(UTC):93;\n"
      "9500;0000-2400;;X;BBC;E;ME;;1;;\n"
      "9500;0000-2400;;X;BBC;E;Eu;;1;;\n"
      "9500;0000-2400;;X;RFI;E;Eu;;1;;\n";
  TEST_ASSERT_EQUAL_UINT8(1, find(9500).others);
}

static void lines_with_no_number_do_not_mislead_the_search(void) {
  static char big[20000];
  size_t at = (size_t)snprintf(big, sizeof(big), "kHz:75;Time(UTC):93;\n");
  for (int i = 0; i < 300; i++) {
    at +=
        (size_t)snprintf(big + at, sizeof(big) - at,
                         "%d;0000-2400;;X;S%d;E;;;1;;\n\n\n", 1000 + i * 5, i);
  }
  sFile = big;
  for (int i = 0; i < 300; i += 7) {
    char want[8];
    snprintf(want, sizeof(want), "S%d", i);
    TEST_ASSERT_EQUAL_STRING(want, find((uint32_t)(1000 + i * 5)).name);
  }
}

/* A broken file must cost a bounded number of reads, since the lookup runs
 * on the loop that draws the screen. */
static unsigned sReads;
static int sShape;

static size_t readBroken(void *ctx, uint32_t offset, char *out, size_t len) {
  (void)ctx;
  sReads++;
  if (offset >= 900000u) {
    return 0;
  }
  for (size_t i = 0; i < len; i++) {
    const uint32_t at = offset + (uint32_t)i;
    if (sShape == 0) {
      out[i] = 'x'; /* No line end anywhere. */
    } else {
      out[i] = "9500;0000-2400;;X;A;E;;;1;;\n"[at % 28];
    }
  }
  return len;
}

static void a_broken_file_costs_a_bounded_number_of_reads(void) {
  EibiHit h;
  for (sShape = 0; sShape < 2; sShape++) {
    sReads = 0;
    eibiFind(readBroken, NULL, 900000u, 9500, &MON_NOON, &h);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(EIBI_READS_MAX, sReads);
    TEST_ASSERT_EQUAL_STRING("", h.name);
  }
}

static void an_empty_or_missing_file_finds_nothing(void) {
  sFile = "";
  TEST_ASSERT_EQUAL_STRING("", find(9500).name);
  EibiHit h;
  eibiFind(NULL, NULL, 100, 9500, &MON_NOON, &h);
  TEST_ASSERT_EQUAL_STRING("", h.name);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(the_header_is_known);
  RUN_TEST(the_name_is_the_fifth_field);
  RUN_TEST(a_letter_outside_ascii_is_a_question_mark);
  RUN_TEST(half_a_kilohertz_either_way_is_the_same_channel);
  RUN_TEST(the_window_starts_on_its_minute_and_ends_before_it);
  RUN_TEST(a_window_over_midnight);
  RUN_TEST(the_day_forms_of_the_file);
  RUN_TEST(a_special_day_or_an_inactive_line_is_left_out);
  RUN_TEST(a_damaged_line_matches_nothing);
  RUN_TEST(it_finds_a_frequency_anywhere_in_the_file);
  RUN_TEST(the_others_on_air_are_counted);
  RUN_TEST(it_finds_every_frequency_of_a_large_file);
  RUN_TEST(an_empty_or_missing_file_finds_nothing);
  RUN_TEST(a_line_for_part_of_the_season_keeps_to_its_dates);
  RUN_TEST(a_station_listed_twice_is_counted_once);
  RUN_TEST(lines_with_no_number_do_not_mislead_the_search);
  RUN_TEST(a_broken_file_costs_a_bounded_number_of_reads);
  return UNITY_END();
}
