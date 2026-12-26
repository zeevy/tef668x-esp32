/*
 * The broadcast schedule over HTTP: send the file, ask what is held, remove
 * it. The file is what names a station on LW, MW and SW.
 */
#include "debug_log.h"
#include "drivers/eibi_fs.h"
#include "net/web_api_internal.h"
#include "net/web_internal.h"
#include "schedule_name.h"
#include "sleep_task.h"

#include <Arduino.h>

static WebContext *sWeb = NULL;

/* The flags of the upload in the request being handled: whether one began,
 * whether it was signed in, whether it is being written, and how it ended. */
static bool sGot = false;
static bool sSigned = false;
static bool sWriting = false;
static EibiFsResult sResult = EIBI_FS_WRITE;

void webApiScheduleNewRequest(void) {
  /* A body that broke off never reaches the reply that clears these, and the
   * next request must not be taken for it. */
  if (sWriting) {
    eibiFsAbort();
  }
  sGot = false;
  sSigned = false;
  sWriting = false;
  sResult = EIBI_FS_WRITE;
}

static void handleScheduleData(void) {
  /* The server calls this for a plain body too, with no upload behind it. */
  if (!sWeb->server.header("Content-Type").startsWith("multipart/")) {
    return;
  }
  HTTPUpload &upload = sWeb->server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    if (sGot) {
      return; /* A second file in one request is dropped. */
    }
    sGot = true;
    sSigned = signedIn();
    sWriting = sSigned;
    if (sWriting) {
      eibiFsBegin();
    } else {
      DebugLog.println(F("[web] schedule refused, no PIN"));
    }
  } else if (!sWriting) {
    return;
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    /* The whole upload is one pass of the loop, and 488 KB takes over 10 s. */
    feedLoopWDT();
    eibiFsWrite(upload.buf, upload.currentSize);
  } else if (upload.status == UPLOAD_FILE_END) {
    sResult = eibiFsEnd();
    sWriting = false;
    DebugLog.printf("[web] schedule upload ended, result %d\n", (int)sResult);
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    eibiFsAbort();
    sWriting = false;
    DebugLog.println(F("[web] schedule upload broke off"));
  }
}

static void handleScheduleDone(void) {
  /* The session may run out while a signed in upload is still arriving. */
  if (!sSigned && !requireAuth(false)) {
    return;
  }
  sleepTaskUsed();
  if (!sGot) {
    apiFail(400, "Send the schedule file as an upload.");
  } else if (sResult == EIBI_FS_NOT_SCHEDULE) {
    apiFail(400, "That is not an EiBi schedule file, such as sked-b26.csv.");
  } else if (sResult == EIBI_FS_TOO_BIG) {
    apiFail(413, "The file is too large for the storage.");
  } else if (sResult != EIBI_FS_OK) {
    apiFail(503, "Not saved: the storage did not take the file.");
  } else {
    sWeb->server.send(200, "text/plain", "Schedule saved.\n");
  }
}

static void handleScheduleGet(void) {
  char out[64];
  snprintf(out, sizeof(out), "{\"size\":%lu,\"us\":%lu}",
           (unsigned long)eibiFsSize(), (unsigned long)scheduleNameUs());
  sWeb->server.send(200, "application/json", out);
}

static void handleScheduleDelete(void) {
  if (!requireAuth(false)) {
    return;
  }
  if (!eibiFsRemove()) {
    apiFail(503, "Not removed: the storage did not take it.");
    return;
  }
  DebugLog.println(F("[web] schedule removed"));
  sWeb->server.send(200, "text/plain", "Schedule removed.\n");
}

void webApiScheduleRoutes(WebContext *web) {
  sWeb = web;
  sWeb->server.on("/api/schedule", HTTP_GET, handleScheduleGet);
  sWeb->server.on("/api/schedule", HTTP_POST, handleScheduleDone,
                  handleScheduleData);
  sWeb->server.on("/api/schedule/delete", HTTP_POST, handleScheduleDelete);
}
