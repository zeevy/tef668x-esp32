/*
 * The schedule's name for what the radio is on.
 *
 * Glue like the task files: it joins the clock, the file and the lookup, and
 * keeps the answer until the frequency, the minute or the file changes. Used
 * from the loop task only.
 */
#ifndef SCHEDULE_NAME_H
#define SCHEDULE_NAME_H

#include <stdint.h>

/* The station on air at `khz` now, with "+N" for further ones, or NULL: no
 * file, no set clock, or nobody listed. Good until the next call. */
const char *scheduleName(uint32_t khz);

/* How long the last lookup took. */
uint32_t scheduleNameUs(void);

#endif /* SCHEDULE_NAME_H */
