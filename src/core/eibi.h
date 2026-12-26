/*
 * The EiBi broadcast schedule: who is on a frequency at a given time.
 *
 * The file is one station time slot a line, fields split by semicolons:
 * kHz; UTC window; days; country; station; language; target; remarks;
 * persistence; start date; stop date. It is read where it lies, through a
 * callback, so this code needs no file system and runs on a PC.
 */
#ifndef CORE_EIBI_H
#define CORE_EIBI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EIBI_NAME_LEN 24
#define EIBI_LINE_MAX 160
/* The most reads one lookup makes. The real file takes about 32, and a
 * frequency with a hundred rows about 230, so past this the file is not the
 * schedule and no name is given. */
#define EIBI_READS_MAX 400

/* Read up to `len` bytes at `offset` into `out`. Returns how many, 0 at the
 * end or on a failed read. */
typedef size_t (*EibiRead)(void *ctx, uint32_t offset, char *out, size_t len);

typedef struct {
  uint16_t minute; /* Minute of the UTC day, 0 to 1439. */
  uint8_t weekday; /* 1 Monday to 7 Sunday, the UTC day. */
  uint16_t date;   /* Month times 100 plus day, 101 to 1231, UTC. */
} EibiTime;

typedef struct {
  char name[EIBI_NAME_LEN + 1]; /* The first station on air, "" for none. */
  uint8_t others;               /* Further stations on air there. */
} EibiHit;

/* Whether the first line of a file is the schedule's own. */
bool eibiIsHeader(const char *line);

/* Whether `line` is on air at `khz` and `when`. The station's name goes to
 * `name`, at least EIBI_NAME_LEN + 1 long, when it is. */
bool eibiLineOnAir(const char *line, uint32_t khz, const EibiTime *when,
                   char *name);

/* Look `khz` up in a file of `size` bytes. */
void eibiFind(EibiRead read, void *ctx, uint32_t size, uint32_t khz,
              const EibiTime *when, EibiHit *out);

#ifdef __cplusplus
}
#endif

#endif /* CORE_EIBI_H */
