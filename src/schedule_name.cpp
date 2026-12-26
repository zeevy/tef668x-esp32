/* Implementation of the schedule's station name. */
#include "schedule_name.h"

#include "core/eibi.h"
#include "drivers/eibi_fs.h"
#include "net/ntp.h"

#include <Arduino.h>
#include <stdio.h>
#include <time.h>

static char sName[EIBI_NAME_LEN + 8] = "";
static uint32_t sKHz = 0;
static uint32_t sMinute = 0;
static uint32_t sFile = 0;
static uint32_t sTookUs = 0;
static uint32_t sDialKHz = 0;
static uint32_t sDialSinceMs = 0;

/* A lookup reads flash for tens of milliseconds, so it waits for the dial to
 * rest rather than running at every step of a turn. */
#define SETTLE_MS 400

const char *scheduleName(uint32_t khz) {
  if (!ntpSynchronised() || eibiFsSize() == 0) {
    return NULL;
  }
  const time_t now = time(NULL);
  struct tm utc;
  if (gmtime_r(&now, &utc) == NULL) {
    return NULL;
  }
  const uint32_t minute = (uint32_t)(now / 60);
  if (khz != sDialKHz) {
    sDialKHz = khz;
    sDialSinceMs = millis();
  }
  if (khz != sKHz && millis() - sDialSinceMs < SETTLE_MS) {
    return NULL;
  }
  if (khz != sKHz || minute != sMinute || eibiFsGeneration() != sFile) {
    sKHz = khz;
    sMinute = minute;
    sFile = eibiFsGeneration();
    EibiTime when;
    when.minute = (uint16_t)(utc.tm_hour * 60 + utc.tm_min);
    when.weekday = (uint8_t)(utc.tm_wday == 0 ? 7 : utc.tm_wday);
    when.date = (uint16_t)((utc.tm_mon + 1) * 100 + utc.tm_mday);
    EibiHit hit;
    const uint32_t start = micros();
    eibiFind(eibiFsRead, NULL, eibiFsSize(), khz, &when, &hit);
    sTookUs = micros() - start;
    if (hit.others > 0) {
      snprintf(sName, sizeof(sName), "%s +%u", hit.name, (unsigned)hit.others);
    } else {
      snprintf(sName, sizeof(sName), "%s", hit.name);
    }
  }
  return sName[0] != '\0' ? sName : NULL;
}

uint32_t scheduleNameUs(void) {
  return sTookUs;
}
