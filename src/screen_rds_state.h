/*
 * The RDS screen's view, built from the decoder's answer.
 *
 * Split out of screen_task_rds.cpp so it touches no driver and no clock,
 * and runs on a PC too: tools/screenshot.cpp draws the pages through this
 * same code. What has arrived, what it is called, and how a number is
 * written are all decided here; ui/ draws strings.
 */
#ifndef SCREEN_RDS_STATE_H
#define SCREEN_RDS_STATE_H

#include <stdbool.h>
#include <stdint.h>

#include "core/rds.h"
#include "core/rds_country.h"
#include "core/rds_pick.h"
#include "core/seek.h"
#include "ui/screen.h"

typedef struct {
  const RdsInfo *rds;    /* Never NULL. */
  uint8_t page;          /* 0 to SCREEN_RDS_PAGES - 1. */
  const char *frequency; /* The header's frequency and unit, or NULL. */
  const char *clock;     /* Or NULL until a server has answered. */
  /* The lock as the task times it: off, not locked, or how long. */
  const char *sync;
  bool syncGood;
  RdsRegion region; /* Whether a PI is read as call letters. */
  /* Where the carrier sits, for whether the PI is this channel's own. */
  SeekReading reading;
  /* The preset the dial is on, MEMORY_NO_SLOT for none, and its stored PI,
   * 0 for none learnt. */
  int16_t presetSlot;
  uint16_t presetPi;
  const char *message; /* A moment's message for the header, or NULL. */
  const RdsPick *pick; /* The frequency picked on page 3, or NULL. */
} ScreenRdsInputs;

/*
 * Fill `out` in from `in`. Every page is filled, not only `page`: they are
 * cheap. The strings point into buffers of this file, good until the next
 * call.
 */
void screenRdsStateBuild(const ScreenRdsInputs *in, ScreenRds *out);

/*
 * What can be tuned to from page 3, as the page shows it: each frequency
 * tile, then the first frequency of each network row. `khz` and `place` take
 * SCREEN_RDS_PICKS entries, and the count is returned. A tile counting the
 * rest, and a row with no frequency, are left out.
 */
uint8_t screenRdsPickList(const RdsInfo *r, uint32_t *khz, uint8_t *place);

#endif /* SCREEN_RDS_STATE_H */
