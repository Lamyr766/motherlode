// Update: new firmware over WiFi or from the SD card. It goes into the spare slot, so the running one isn't touched until the new one checks out.
// If the new one doesn't get through its first seconds, the chip starts the old one again by itself.
#pragma once
static const char FW_MARK[] = "MOTHERLODE-FIRMWARE";  // every build carries this, so another firmware can't be sent by accident
static String upMsg; static bool upUp = false, upBusy = false, upDone = false; static uint32_t upGot = 0, upSize = 0, upAt = 0; static int upMatch = 0; static bool upSeen = false;
static const char* upFind() { for (const char* p : {"/Motherlode.bin", "/motherlode/Motherlode.bin", "/motherlode/update.bin"}) if (sdOk && SD.exists(p)) return p; return nullptr; }
static void upScan(const uint8_t* b, size_t n) { for (size_t i = 0; i < n && !upSeen; i++) { upMatch = b[i] == (uint8_t)FW_MARK[upMatch] ? upMatch + 1 : b[i] == (uint8_t)FW_MARK[0] ? 1 : 0; if (upMatch == (int)sizeof FW_MARK - 1) upSeen = true; } }
static void upDraw() {
  char b[56]; header("Update", ACC, "now " MOTHERLODE_VERSION); cv.setTextColor(FG);
  if (upBusy || upDone) {
    cv.setFont(&fonts::Font4); cv.setTextColor(upDone ? GOOD : ACC); cv.drawString(upDone ? "Done. Restarting" : "Updating...", 6, 24); cv.setFont(&fonts::Font0);
    cv.drawRect(6, 60, 228, 12, DIM); if (upSize) cv.fillRect(6, 60, 228 * std::min(1.0f, (float)upGot / upSize), 12, upDone ? GOOD : ACC); cv.setTextColor(FG); snprintf(b, sizeof b, "%lu KB", (unsigned long)(upGot / 1024)); cv.drawString(b, 6, 80); cv.setTextColor(DIM); cv.drawString(upDone ? "Leave it on for 10 seconds after" : "Don't switch it off", 6, 96);
  } else {
    cv.drawString(!wifiSsid.length() ? "Open WiFi and join your network first" : upUp ? "On a computer on the same WiFi, open:" : "Connecting...", 6, 18);
    if (upUp) { cv.setFont(&fonts::Font4); cv.setTextColor(ACC); cv.drawString(WiFi.localIP().toString(), 6, 30); cv.setFont(&fonts::Font0); cv.setTextColor(FG); cv.drawString("User: miner    PIN:", 6, 60); cv.setFont(&fonts::Font4); cv.setTextColor(GOOD); cv.drawString(shPin, 124, 53); cv.setFont(&fonts::Font0); }
    cv.setTextColor(DIM); const char* f = upFind(); cv.drawString(f ? "s = install the file on the SD card" : "Or put Motherlode.bin on the SD card", 6, 82);
    if (upMsg.length()) { cv.setTextColor(ACC); cv.drawString(upMsg.substring(0, 39), 6, 98); }
    footer("` back");
  }
  push();
}
#ifndef MOTHERLODE_SIM
#include <Update.h>
#include <esp_ota_ops.h>
extern "C" bool verifyRollbackLater() { return true; }  // don't call an update good until it has really run
static const esp_partition_t* upSlot() {  // the spare slot, only if this is Motherlode's own layout (not inside a launcher)
  const esp_partition_t *r = esp_ota_get_running_partition(), *n = esp_ota_get_next_update_partition(nullptr);
  return r && n && r != n && n->size >= 0x300000 && r->size >= 0x300000 && (r->address == 0x10000 || r->address == 0x340000) && (n->address == 0x10000 || n->address == 0x340000) ? n : nullptr;
}
static bool upBegin(uint32_t size) {
  muStop(); upGot = 0; upSize = size; upMatch = 0; upSeen = false; upDone = false;
  if (!upSlot()) { const esp_partition_t* r = esp_ota_get_running_partition(); upMsg = r && r->address != 0x10000 && r->address != 0x340000 ? "Under Launcher: install it from there" : "Needs one update over USB first"; return false; }
  if (!Update.begin(UPDATE_SIZE_UNKNOWN)) { upMsg = "Couldn't start the update"; return false; }
  upMsg = ""; upBusy = true; upDraw(); return true;
}
static bool upWrite(uint8_t* b, size_t n) { upScan(b, n); if (Update.write(b, n) != n) return false; uint32_t was = upGot; upGot += n; lastInput = millis(); if (was / 65536 != upGot / 65536) upDraw(); return true; }
static bool upEnd() {
  upBusy = false;
  if (!upSeen) { Update.abort(); upMsg = "That isn't Motherlode. Nothing changed"; return false; }
  const esp_partition_t* n = upSlot();
  if (!Update.end(true)) { upMsg = "File is damaged. Nothing changed"; return false; }  // checks the image before switching over
  prefs.putUInt("upslot", n ? n->address : 0); prefs.putString("upfrom", MOTHERLODE_VERSION); upDone = true; upAt = millis(); upDraw(); return true;
}
static void upBooted() {  // say how the last update went
  uint32_t want = prefs.getUInt("upslot", 0); if (!want) return;
  const esp_partition_t* r = esp_ota_get_running_partition(); String from = prefs.getString("upfrom", "");
  if (!r || r->address != want) prefs.putUInt("upslot", 0);  // otherwise it stays until this version has proved itself, so a failed one can still be reported
  upMsg = r && r->address == want ? "Updated from " + from + " to " MOTHERLODE_VERSION : String("The update didn't start. Went back");
}
static void upSettled() { static bool done = false; if (done || millis() < 8000) return; done = true; esp_ota_mark_app_valid_cancel_rollback(); if (prefs.getUInt("upslot", 0)) prefs.putUInt("upslot", 0); }
static bool upOkWeb = false;
static void upStart() {
  web = new WebServer(80); const char* h[] = {"Authorization", "Content-Length"}; web->collectHeaders(h, 2);
  web->on("/", HTTP_GET, [] { if (!shAuth()) return; web->send(200, "text/html; charset=utf-8", "<!doctype html><meta name=viewport content='width=device-width'><title>Motherlode update</title><style>body{font:17px system-ui;background:#111;color:#eee;max-width:560px;margin:auto;padding:16px}button,input{font:inherit;margin:8px 0}</style><h2>Motherlode update</h2><p>This one is " MOTHERLODE_VERSION ". Pick the new <b>Motherlode.bin</b>.</p><form method=post enctype=multipart/form-data action=/update><input type=file name=f accept=.bin required><br><button>Update</button></form><p>Takes about a minute. Watch the Cardputer."); });
  web->on("/update", HTTP_POST, [] { if (!shAuth()) return; web->sendHeader("Connection", "close"); if (upDone) web->send(200, "text/plain", "OK. The Cardputer is restarting.\n"); else web->send(400, "text/plain", (upMsg.length() ? upMsg : String("No file came through")) + "\n"); dirty = true; },
    [] { HTTPUpload& u = web->upload();
      if (u.status == UPLOAD_FILE_START) { upOkWeb = !upBusy && !upDone && !(shBad >= 8 && millis() - shLock < 60000) && web->authenticate("miner", shPin.c_str()) && upBegin(web->header("Content-Length").toInt()); }
      else if (u.status == UPLOAD_FILE_WRITE && upOkWeb) { if (!upWrite(u.buf, u.currentSize)) { upOkWeb = false; upBusy = false; Update.abort(); upMsg = "Couldn't write it. Nothing changed"; } }
      else if (u.status == UPLOAD_FILE_END && upOkWeb) { upOkWeb = false; upEnd(); }
      else if (u.status == UPLOAD_FILE_ABORTED) { if (upBusy) Update.abort(); upBusy = false; upOkWeb = false; upMsg = "Connection lost. Nothing changed"; dirty = true; } });
  web->begin(); MDNS.begin("motherlode");
}
static void upFromSd() {
  const char* p = upFind(); if (!p) { upMsg = "No Motherlode.bin on the SD card"; return; }
  File f = SD.open(p); static uint8_t b[4096]; if (!f || !upBegin(f.size())) { if (f) f.close(); return; }
  bool ok = true; while (ok && f.available()) { int n = f.read(b, sizeof b); ok = n > 0 && upWrite(b, n); if (upGot % 65536 < 4096) delay(1); }
  bool whole = upGot == f.size(); f.close();
  if (!ok || !whole) { Update.abort(); upBusy = false; upMsg = "SD read error. Nothing changed"; return; }
  upEnd();
}
static void upRestart() { shStop(); WiFi.mode(WIFI_OFF); delay(200); ESP.restart(); }
#else
static void upStart() {} static void upFromSd() { const char* p = upFind(); if (!p) { upMsg = "No Motherlode.bin on the SD card"; return; } File f = SD.open(p); uint8_t b[64]; upSeen = false; upMatch = 0; int n; while ((n = f.read(b, 64)) > 0) upScan(b, n); if (!upSeen) upMsg = "That isn't Motherlode. Nothing changed"; else { upDone = true; upAt = millis(); } }
static void upBooted() {} static void upSettled() {} static void upRestart() { upDone = false; }
#endif
static void upEnter() { char b[12]; snprintf(b, sizeof b, "%06lu", (unsigned long)(esp_random() % 1000000)); shPin = b; upUp = upBusy = upDone = false; mountSd(); if (wifiSsid.length()) netStart(wifiSsid, wifiPass); }
static void upLeave() { shStop(); upUp = false; upMsg = ""; netStop(); }
static void upTick() {
  if (upDone && millis() - upAt > 2500) { upRestart(); return; }
  if (!upUp && netUp()) { upStart(); upUp = true; dirty = true; }
  if (upUp) shPoll();
  static uint32_t last = 0; if (!dirty && millis() - last < 1000) return; dirty = false; last = millis(); upDraw();
}
static void upKey(const Key& k) { dirty = true; if (upBusy || upDone) return; if (navCode(k) == K_ESC) goHome(); else if (k.ch == 's') upFromSd(); }
