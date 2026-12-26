/*
 * The schedule file in littlefs, as a person sent it.
 *
 * A new file is written beside the old one and takes its place only when it
 * arrived whole and starts as the schedule does, so a failed send leaves the
 * radio with what it had. Used from the loop task only.
 */
#ifndef DRIVERS_EIBI_FS_H
#define DRIVERS_EIBI_FS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The current file is 488 KB. */
#define EIBI_FS_MAX_BYTES (900u * 1024u)
/* Left free for the station log and the DX files. */
#define EIBI_FS_KEEP_FREE_BYTES (200u * 1024u)

typedef enum {
  EIBI_FS_OK = 0,
  EIBI_FS_NOT_SCHEDULE, /* The first line is not the schedule's. */
  EIBI_FS_TOO_BIG,
  EIBI_FS_WRITE /* The file system did not take it. */
} EibiFsResult;

/* Drop a half received file left by a restart. Call once, after the file
 * system is mounted. */
void eibiFsStart(void);

/* Receive a file: begin, give its parts, then end. Abort drops it. */
void eibiFsBegin(void);
void eibiFsWrite(const uint8_t *data, size_t len);
EibiFsResult eibiFsEnd(void);
void eibiFsAbort(void);

/* The size of the file held, 0 for none. */
uint32_t eibiFsSize(void);

/* Goes up with each file taken or removed. */
uint32_t eibiFsGeneration(void);

/* False when the file is still there. */
bool eibiFsRemove(void);

/* The read callback `eibiFind` takes; `ctx` is not used. */
size_t eibiFsRead(void *ctx, uint32_t offset, char *out, size_t len);

#endif /* DRIVERS_EIBI_FS_H */
