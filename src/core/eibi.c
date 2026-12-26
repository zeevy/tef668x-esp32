/* Implementation of the schedule lookup. */
#include "eibi.h"

#include <string.h>

/* The fields of a line, by their place. */
#define FIELD_KHZ 0
#define FIELD_TIME 1
#define FIELD_DAYS 2
#define FIELD_NAME 4
#define FIELD_PERSISTENCE 8

/* A line the file itself marks as not on air. */
#define INACTIVE '8'

static const char *const kDays[] = {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"};

bool eibiIsHeader(const char *line) {
  return line != NULL && strncmp(line, "kHz:", 4) == 0 &&
         strstr(line, ";Time(UTC)") != NULL;
}

/* Field `n` of a line and its length, NULL when the line is too short. */
static const char *field(const char *line, int n, size_t *len) {
  for (int i = 0; i < n; i++) {
    line = strchr(line, ';');
    if (line == NULL) {
      return NULL;
    }
    line++;
  }
  *len = strcspn(line, ";\r\n");
  return line;
}

/* The frequency in tenths of a kHz, 0 when the line does not start with a
 * number. */
static uint32_t tenths(const char *line) {
  uint32_t v = 0;
  const char *p = line;
  while (*p >= '0' && *p <= '9' && v < 10000000U) {
    v = v * 10U + (uint32_t)(*p++ - '0');
  }
  if (p == line) {
    return 0;
  }
  v *= 10U;
  if (*p == '.' && p[1] >= '0' && p[1] <= '9') {
    v += (uint32_t)(p[1] - '0');
    p += 2;
    while (*p >= '0' && *p <= '9') {
      p++;
    }
  }
  return *p == ';' ? v : 0;
}

/* "HHMM-HHMM" as two minutes of the day. */
static bool window(const char *s, size_t len, uint16_t *from, uint16_t *to) {
  if (len != 9 || s[4] != '-') {
    return false;
  }
  uint16_t v[2];
  for (int k = 0; k < 2; k++) {
    const char *p = s + k * 5;
    for (int i = 0; i < 4; i++) {
      if (p[i] < '0' || p[i] > '9') {
        return false;
      }
    }
    v[k] = (uint16_t)(((p[0] - '0') * 10 + (p[1] - '0')) * 60 +
                      (p[2] - '0') * 10 + (p[3] - '0'));
  }
  *from = v[0];
  *to = v[1];
  return true;
}

/* The day two letters name, 1 to 7, 0 for none. */
static int dayOf(const char *s, size_t len) {
  if (len < 2) {
    return 0;
  }
  for (int i = 0; i < 7; i++) {
    if (s[0] == kDays[i][0] && s[1] == kDays[i][1]) {
      return i + 1;
    }
  }
  return 0;
}

/* Whether the days field takes in `weekday`. A form not read here, such as
 * one Saturday a month, takes in no day. */
static bool onDay(const char *s, size_t len, uint8_t weekday) {
  if (len == 0 || (len == 3 && strncmp(s, "irr", 3) == 0)) {
    return true;
  }
  if (s[0] >= '1' && s[0] <= '7') {
    bool hit = false;
    for (size_t i = 0; i < len; i++) {
      if (s[i] < '1' || s[i] > '7') {
        return false;
      }
      hit = hit || s[i] - '0' == weekday;
    }
    return hit;
  }
  if (len == 5 && s[2] == '-') {
    const int a = dayOf(s, 2);
    const int b = dayOf(s + 3, 2);
    if (a == 0 || b == 0) {
      return false;
    }
    return a <= b ? weekday >= a && weekday <= b : weekday >= a || weekday <= b;
  }
  /* A list, with commas or without: "Tu,Th", "SaSu". */
  bool hit = false;
  size_t i = 0;
  while (i < len) {
    const int d = dayOf(s + i, len - i);
    if (d == 0) {
      return false;
    }
    hit = hit || d == weekday;
    i += 2;
    if (i < len && s[i] == ',') {
      i++;
    }
  }
  return hit;
}

bool eibiLineOnAir(const char *line, uint32_t khz, const EibiTime *when,
                   char *name) {
  if (line == NULL || when == NULL || name == NULL) {
    return false;
  }
  const uint32_t at = tenths(line);
  const uint32_t want = khz * 10U;
  /* Within half a kHz, which is what a radio tuning whole kHz can hear. */
  if (at == 0 || (at > want ? at - want : want - at) >= 5U) {
    return false;
  }
  size_t len = 0;
  const char *s = field(line, FIELD_TIME, &len);
  uint16_t from = 0;
  uint16_t to = 0;
  if (s == NULL || !window(s, len, &from, &to)) {
    return false;
  }
  /* Past midnight, the window belongs to the day it began on. */
  uint8_t day = when->weekday;
  if (from < to) {
    if (when->minute < from || when->minute >= to) {
      return false;
    }
  } else if (when->minute < to) {
    day = day == 1 ? 7 : (uint8_t)(day - 1);
  } else if (when->minute < from) {
    return false;
  }
  s = field(line, FIELD_DAYS, &len);
  if (s == NULL || !onDay(s, len, day)) {
    return false;
  }
  s = field(line, FIELD_PERSISTENCE, &len);
  if (s == NULL || (len == 1 && s[0] == INACTIVE)) {
    return false;
  }
  s = field(line, FIELD_NAME, &len);
  if (s == NULL || len == 0) {
    return false;
  }
  if (len > EIBI_NAME_LEN) {
    len = EIBI_NAME_LEN;
  }
  /* The file is not UTF-8, so anything past plain ASCII is shown as a
   * question mark rather than as a broken letter. */
  for (size_t i = 0; i < len; i++) {
    name[i] = s[i] >= ' ' && s[i] <= '~' ? s[i] : '?';
  }
  name[len] = '\0';
  return true;
}

/* The first whole line that starts at or after `offset`, into `line`. False
 * at the end. `*next` is where the line after it starts. */
static bool lineAt(EibiRead read, void *ctx, uint32_t offset, char *line,
                   uint32_t *next) {
  char buf[EIBI_LINE_MAX];
  if (offset > 0) {
    /* From one byte before, so a line that starts at `offset` is kept. */
    offset--;
    for (;;) {
      const size_t n = read(ctx, offset, buf, sizeof(buf));
      if (n == 0) {
        return false;
      }
      const char *end = (const char *)memchr(buf, '\n', n);
      if (end != NULL) {
        offset += (uint32_t)(end - buf) + 1U;
        break;
      }
      offset += (uint32_t)n;
    }
  }
  const size_t n = read(ctx, offset, buf, sizeof(buf) - 1);
  if (n == 0) {
    return false;
  }
  const char *end = (const char *)memchr(buf, '\n', n);
  const size_t len = end != NULL ? (size_t)(end - buf) : n;
  memcpy(line, buf, len);
  line[len] = '\0';
  *next = offset + (uint32_t)len + 1U;
  return true;
}

void eibiFind(EibiRead read, void *ctx, uint32_t size, uint32_t khz,
              const EibiTime *when, EibiHit *out) {
  if (out == NULL) {
    return;
  }
  out->name[0] = '\0';
  out->others = 0;
  if (read == NULL || when == NULL || khz == 0) {
    return;
  }
  /* The file runs upwards, but for a few rows under a kHz out of place. So
   * find a point below khz - 1 and read on until khz + 1 is passed. */
  const uint32_t below = (khz - 1U) * 10U;
  const uint32_t above = (khz + 1U) * 10U;
  uint32_t lo = 0;
  uint32_t hi = size;
  char line[EIBI_LINE_MAX];
  uint32_t next = 0;
  while (hi - lo > EIBI_LINE_MAX) {
    const uint32_t mid = lo + (hi - lo) / 2U;
    if (!lineAt(read, ctx, mid, line, &next) || tenths(line) >= below) {
      hi = mid;
    } else {
      lo = mid;
    }
  }
  uint32_t at = lo;
  while (at < size && lineAt(read, ctx, at, line, &next)) {
    at = next;
    if (tenths(line) > above) {
      break;
    }
    char name[EIBI_NAME_LEN + 1];
    if (eibiLineOnAir(line, khz, when, name)) {
      if (out->name[0] == '\0') {
        memcpy(out->name, name, sizeof(name));
      } else if (out->others < UINT8_MAX) {
        out->others++;
      }
    }
  }
}
