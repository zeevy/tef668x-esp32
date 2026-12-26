/*
 * Tests for picking a frequency off the RDS networks page. Runs on a PC.
 *
 * The lists grow while a person is looking at them, and a cursor that stays
 * on a place rather than on a frequency tunes somewhere nobody chose.
 */
#include <unity.h>

#include <stdint.h>
#include <string.h>

#include "core/rds_pick.h"

void setUp(void) {}
void tearDown(void) {}

static const uint32_t LIST[] = {91100, 93500, 98300};

static RdsPick opened(void) {
  RdsPick p;
  memset(&p, 0, sizeof(p));
  TEST_ASSERT_TRUE(rdsPickOpen(&p, LIST, 3));
  return p;
}

static void it_opens_on_the_first_frequency(void) {
  RdsPick p = opened();
  TEST_ASSERT_EQUAL_INT(0, rdsPickIndex(&p, LIST, 3));
  TEST_ASSERT_EQUAL_UINT32(91100, p.khz);
}

static void an_empty_list_does_not_open(void) {
  RdsPick p;
  memset(&p, 0, sizeof(p));
  TEST_ASSERT_FALSE(rdsPickOpen(&p, LIST, 0));
  TEST_ASSERT_FALSE(rdsPickOpen(&p, NULL, 3));
  TEST_ASSERT_EQUAL_INT(-1, rdsPickIndex(&p, LIST, 3));
}

static void a_turn_moves_and_goes_round(void) {
  RdsPick p = opened();
  rdsPickTurn(&p, LIST, 3, 1);
  TEST_ASSERT_EQUAL_UINT32(93500, p.khz);
  rdsPickTurn(&p, LIST, 3, -2);
  TEST_ASSERT_EQUAL_UINT32(98300, p.khz);
  rdsPickTurn(&p, LIST, 3, 1);
  TEST_ASSERT_EQUAL_UINT32(91100, p.khz);
  rdsPickTurn(&p, LIST, 3, -7);
  TEST_ASSERT_EQUAL_UINT32(98300, p.khz);
}

static void it_follows_its_frequency_when_the_list_moves(void) {
  RdsPick p = opened();
  rdsPickTurn(&p, LIST, 3, 1);
  const uint32_t grown[] = {88000, 91100, 93500, 98300};
  TEST_ASSERT_EQUAL_INT(2, rdsPickIndex(&p, grown, 4));
  TEST_ASSERT_EQUAL_UINT32(93500, p.khz);
}

/* A frequency that drops off leaves nothing picked, so a press cannot tune
 * to something other than what was marked. A turn starts again. */
static void a_frequency_that_went_is_not_replaced_by_another(void) {
  RdsPick p = opened();
  const uint32_t other[] = {88000, 89000};
  TEST_ASSERT_EQUAL_INT(-1, rdsPickIndex(&p, other, 2));
  rdsPickTurn(&p, other, 2, 1);
  TEST_ASSERT_EQUAL_UINT32(88000, p.khz);
}

/* A network's frequency can also be one of the alternatives. */
static void a_frequency_listed_twice_can_be_passed(void) {
  const uint32_t twice[] = {89100, 90200, 98800, 90200, 94600};
  RdsPick p;
  memset(&p, 0, sizeof(p));
  rdsPickOpen(&p, twice, 5);
  for (int want = 1; want < 5; want++) {
    rdsPickTurn(&p, twice, 5, 1);
    TEST_ASSERT_EQUAL_INT(want, rdsPickIndex(&p, twice, 5));
  }
}

static void closed_it_picks_nothing(void) {
  RdsPick p = opened();
  rdsPickClose(&p);
  TEST_ASSERT_FALSE(p.on);
  TEST_ASSERT_EQUAL_INT(-1, rdsPickIndex(&p, LIST, 3));
  rdsPickTurn(&p, LIST, 3, 1);
  TEST_ASSERT_FALSE(p.on);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(it_opens_on_the_first_frequency);
  RUN_TEST(an_empty_list_does_not_open);
  RUN_TEST(a_turn_moves_and_goes_round);
  RUN_TEST(it_follows_its_frequency_when_the_list_moves);
  RUN_TEST(a_frequency_that_went_is_not_replaced_by_another);
  RUN_TEST(closed_it_picks_nothing);
  RUN_TEST(a_frequency_listed_twice_can_be_passed);
  return UNITY_END();
}
