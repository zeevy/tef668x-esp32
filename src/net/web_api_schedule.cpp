/*
 * The broadcast schedule over HTTP: send the file, ask what is held, remove
 * it. The file is what names a station on LW, MW and SW.
 */
#include "drivers/eibi_fs.h"
#include "net/web_api_internal.h"
#include "net/web_internal.h"
#include "schedule_name.h"

#include <Arduino.h>

static WebContext *sWeb = NULL;

/* One upload at a time: whether one began, whether it may be written, and
 * how it ended. */
static bool sGot = false;
static bool sAllowed = false;
static EibiFsResult sResult = EIBI_FS_OK;

static void handleScheduleData(void) {
  /* The server calls this for a plain body too, with no upload behind it. */
  if (!sWeb->server.header("Content-Type").startsWith("multipart/")) {
    return;
  }
  HTTPUpload &upload = sWeb->server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    sAllowed = !sGot && signedIn();
    sGot = true;
    if (sAllowed) {
      eibiFsBegin();
    }
  } else if (!sAllowed) {
    return;
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    eibiFsWrite(upload.buf, upload.currentSize);
  } else if (upload.status == UPLOAD_FILE_END) {
    sResult = eibiFsEnd();
    sAllowed = false;
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    eibiFsAbort();
    sAllowed = false;
    sGot = false;
  }
}

static void handleScheduleDone(void) {
  const bool got = sGot;
  sGot = false;
  sAllowed = false;
  if (!requireAuth(false)) {
    return;
  }
  if (!got) {
    apiFail(400, "Send the schedule file as an upload.");
  } else if (sResult == EIBI_FS_NOT_SCHEDULE) {
    apiFail(400, "That is not an EiBi schedule file, such as sked-b26.csv.");
  } else if (sResult == EIBI_FS_TOO_BIG) {
    apiFail(413, "The file is larger than 900 KB.");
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
  eibiFsRemove();
  sWeb->server.send(200, "text/plain", "Schedule removed.\n");
}

void webApiScheduleRoutes(WebContext *web) {
  sWeb = web;
  sWeb->server.on("/api/schedule", HTTP_GET, handleScheduleGet);
  sWeb->server.on("/api/schedule", HTTP_POST, handleScheduleDone,
                  handleScheduleData);
  sWeb->server.on("/api/schedule/delete", HTTP_POST, handleScheduleDelete);
}
