/*
 * Picking one frequency off a list that changes under the cursor.
 *
 * The cursor is held by the frequency, not by its place, because the lists an
 * RDS station sends grow while they are being read. No screen and no tuner
 * here, so it can be tested on a PC.
 */
#ifndef CORE_RDS_PICK_H
#define CORE_RDS_PICK_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Zero it before first use, which is closed. */
typedef struct {
  bool on;
  uint32_t khz; /* The frequency the cursor is on. */
  uint8_t at;   /* Which entry, for a frequency listed twice. */
} RdsPick;

/* Start on the first frequency. False, and closed, with an empty list. */
bool rdsPickOpen(RdsPick *p, const uint32_t *khz, uint8_t count);

void rdsPickClose(RdsPick *p);

/* Where the cursor's frequency is in the list now, or -1 when closed or when
 * the frequency is no longer listed. */
int rdsPickIndex(const RdsPick *p, const uint32_t *khz, uint8_t count);

/* Move by `clicks`, going round the ends. From a frequency that is no longer
 * listed, the cursor goes back to the first. Nothing when closed. */
void rdsPickTurn(RdsPick *p, const uint32_t *khz, uint8_t count,
                 int32_t clicks);

#ifdef __cplusplus
}
#endif

#endif /* CORE_RDS_PICK_H */
