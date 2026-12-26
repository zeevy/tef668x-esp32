/*
 * The RDS screen's view: what it says, built from the radio's snapshot.
 *
 * A part of `screen_task.cpp` kept in its own file. Which screen owns the
 * panel, and when the RDS screen opens, closes or turns a page, stays there;
 * this file only fills the page in and keeps the two timers the page shows,
 * which nothing else needs. Glue like the task files, not a layer of its own.
 */
#ifndef SCREEN_TASK_RDS_H
#define SCREEN_TASK_RDS_H

#include <stdint.h>

/* Fill the RDS screen in from the radio, on page `page`, 0 to
 * SCREEN_RDS_PAGES - 1, and draw it. Does nothing when the snapshot cannot
 * be read. */
void screenTaskRdsDraw(uint8_t page);

/* Picking a frequency off page 3, on the page last drawn. Start is false on
 * another page and with nothing to pick. Take gives the frequency picked in
 * kHz and ends the pick, or 0 when it is no longer listed; TakeAt gives the
 * frequency of a place a finger touched. */
bool screenTaskRdsPickStart(void);
bool screenTaskRdsPickOn(void);
void screenTaskRdsPickTurn(int32_t clicks);
void screenTaskRdsPickStop(void);
uint32_t screenTaskRdsPickTake(void);
uint32_t screenTaskRdsPickTakeAt(int place);

#endif /* SCREEN_TASK_RDS_H */
