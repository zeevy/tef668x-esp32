/* Implementation of the frequency pick. */
#include "rds_pick.h"

#include <stddef.h>

bool rdsPickOpen(RdsPick *p, const uint32_t *khz, uint8_t count) {
  if (p == NULL) {
    return false;
  }
  p->on = khz != NULL && count > 0;
  p->khz = p->on ? khz[0] : 0;
  p->at = 0;
  return p->on;
}

void rdsPickClose(RdsPick *p) {
  if (p != NULL) {
    p->on = false;
  }
}

int rdsPickIndex(const RdsPick *p, const uint32_t *khz, uint8_t count) {
  if (p == NULL || !p->on || khz == NULL) {
    return -1;
  }
  if (p->at < count && khz[p->at] == p->khz) {
    return p->at;
  }
  for (uint8_t i = 0; i < count; i++) {
    if (khz[i] == p->khz) {
      return i;
    }
  }
  return -1;
}

void rdsPickTurn(RdsPick *p, const uint32_t *khz, uint8_t count,
                 int32_t clicks) {
  if (p == NULL || !p->on || khz == NULL || count == 0) {
    return;
  }
  const int at = rdsPickIndex(p, khz, count);
  int32_t next = 0;
  if (at >= 0) {
    next = (at + clicks % count + count) % count;
  }
  p->khz = khz[next];
  p->at = (uint8_t)next;
}
