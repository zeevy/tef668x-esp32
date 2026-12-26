/* Implementation of the schedule file store. */
#include "eibi_fs.h"

#include "core/eibi.h"

#include <LittleFS.h>

#define EIBI_PATH "/eibi.csv"
#define EIBI_NEW_PATH "/eibi.new"

static File sNew;
static File sOld; /* Held open between reads, closed when the file changes. */
static EibiFsResult sResult = EIBI_FS_OK;
static uint32_t sWritten = 0;
static uint32_t sGeneration = 1;
/* Set once the file system was asked and held no file, so that it is not
 * asked again on every screen pass. */
static bool sNone = false;

static void letGo(void) {
  if (sOld) {
    sOld.close();
  }
}

void eibiFsBegin(void) {
  eibiFsAbort();
  sResult = EIBI_FS_OK;
  sWritten = 0;
  sNew = LittleFS.open(EIBI_NEW_PATH, "w");
  if (!sNew) {
    sResult = EIBI_FS_WRITE;
  }
}

void eibiFsWrite(const uint8_t *data, size_t len) {
  if (sResult != EIBI_FS_OK || !sNew) {
    return;
  }
  if (len > EIBI_FS_MAX_BYTES - sWritten) {
    sResult = EIBI_FS_TOO_BIG;
    return;
  }
  if (sNew.write(data, len) != len) {
    sResult = EIBI_FS_WRITE;
    return;
  }
  sWritten += (uint32_t)len;
}

static bool startsAsSchedule(void) {
  File f = LittleFS.open(EIBI_NEW_PATH, "r");
  if (!f) {
    return false;
  }
  char line[EIBI_LINE_MAX];
  const size_t n = f.read((uint8_t *)line, sizeof(line) - 1);
  line[n] = '\0';
  f.close();
  return eibiIsHeader(line);
}

EibiFsResult eibiFsEnd(void) {
  if (sNew) {
    sNew.close();
  }
  if (sResult == EIBI_FS_OK && !startsAsSchedule()) {
    sResult = EIBI_FS_NOT_SCHEDULE;
  }
  if (sResult == EIBI_FS_OK) {
    letGo();
    if (!LittleFS.rename(EIBI_NEW_PATH, EIBI_PATH)) {
      sResult = EIBI_FS_WRITE;
    } else {
      sNone = false;
      sGeneration++;
    }
  }
  if (sResult != EIBI_FS_OK) {
    LittleFS.remove(EIBI_NEW_PATH);
  }
  return sResult;
}

void eibiFsAbort(void) {
  if (sNew) {
    sNew.close();
    LittleFS.remove(EIBI_NEW_PATH);
  }
}

static File &held(void) {
  if (!sOld && !sNone) {
    if (LittleFS.exists(EIBI_PATH)) {
      sOld = LittleFS.open(EIBI_PATH, "r");
    }
    sNone = !sOld;
  }
  return sOld;
}

uint32_t eibiFsSize(void) {
  File &f = held();
  return f ? (uint32_t)f.size() : 0;
}

uint32_t eibiFsGeneration(void) {
  return sGeneration;
}

void eibiFsRemove(void) {
  letGo();
  LittleFS.remove(EIBI_PATH);
  sGeneration++;
}

size_t eibiFsRead(void *ctx, uint32_t offset, char *out, size_t len) {
  (void)ctx;
  File &f = held();
  if (!f || !f.seek(offset)) {
    return 0;
  }
  return f.read((uint8_t *)out, len);
}
