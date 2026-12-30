// Phone map: the Cardputer makes its own WiFi and serves a map of your finds, caves, tracks and radiation. Read only, no internet.
#pragma once
#include "phone_page.h"
static String phPass; static bool phUp = false, phFail = false; static int phStep = 0; static uint32_t phHits = 0; static int phSeen = 0;
static const char* PH_SSID = "Motherlode";
static const char *TEST_PATH = "/motherlode/selftest.txt", *CRASH_PATH = "/motherlode/crash.txt";
static bool phMay(const String& p) {  // only field data, nothing with passwords in it
  if (!cleanPath(p) || p.indexOf("//") >= 0) return false; if (p == "/motherlode/waypoints.csv" || p == TEST_PATH || p == CRASH_PATH) return true;
  static const char* DIR[] = {"/prospect/", "/caves/", "/rad/", "/tracks/"}; static const char* EXT[] = {".csv", ".kml", ".svx", ".th", ".gpx", ".wav"};
  bool d = false, e = false; for (auto x : DIR) d |= p.startsWith(x) && p.indexOf('/', strlen(x)) < 0; for (auto x : EXT) e |= p.endsWith(x); return d && e;
}
static String phList(const char* dir, int most) {
  String o = "["; File d = SD.open(dir); int n = 0;
  while (d && d.isDirectory() && n < most) { File f = d.openNextFile(); if (!f) break; String nm = baseName(f.name()); if (f.isDirectory() || !phMay(String(dir) + "/" + nm)) continue; String q; for (size_t i = 0; i < nm.length(); i++) if (nm[i] != '"' && nm[i] != '\\' && (uint8_t)nm[i] >= 32) q += nm[i]; o += (n++ ? ",\"" : "\"") + q + "\""; }
  return o + "]";
}
static String phLs() { return String("{\"reports\":[") + (SD.exists(TEST_PATH) ? "\"selftest.txt\"" : "") + (SD.exists(TEST_PATH) && SD.exists(CRASH_PATH) ? "," : "") + (SD.exists(CRASH_PATH) ? "\"crash.txt\"" : "") + "],\"finds\":" + (SD.exists(PL_CSV) ? "true" : "false") + ",\"findmap\":" + (SD.exists(PL_KML) ? "true" : "false") + ",\"ways\":" + (SD.exists("/motherlode/waypoints.csv") ? "true" : "false") + ",\"caves\":" + phList("/caves", 160) + ",\"rad\":" + phList("/rad", 80) + ",\"tracks\":" + phList("/tracks", 60) + "}"; }
static String phNow() {
  char b[200]; int n = snprintf(b, sizeof b, "{\"fix\":%s,\"sats\":%d,\"batt\":%d", gpsFix() ? "true" : "false", (int)gps.satellites.value(), (int)M5Cardputer.Power.getBatteryLevel());
  if (gpsFix()) n += snprintf(b + n, sizeof b - n, ",\"lat\":%.6f,\"lon\":%.6f", gps.location.lat(), gps.location.lng());
  if (rLive() && rFull()) n += snprintf(b + n, sizeof b - n, ",\"cpm\":%lu", (unsigned long)(rSum() * 60 / rad::WIN));
  snprintf(b + n, sizeof b - n, "}"); return b;
}
#ifndef MOTHERLODE_SIM
#include <DNSServer.h>
static DNSServer* phDns = nullptr;
static bool phStart() {
  WiFi.persistent(false); WiFi.mode(WIFI_AP); if (!WiFi.softAP(PH_SSID, phPass.c_str(), 1, 0, 4)) return false; delay(100);
  web = new WebServer(80); phDns = new DNSServer(); phDns->start(53, "*", WiFi.softAPIP());  // any address the phone tries lands here, so the page pops up by itself
  web->on("/", HTTP_GET, [] { phHits++; dirty = true; web->sendHeader("Content-Encoding", "gzip"); web->sendHeader("Cache-Control", "no-store"); web->send_P(200, "text/html; charset=utf-8", (const char*)PHONE_PAGE, sizeof PHONE_PAGE); });
  web->on("/ls", HTTP_GET, [] { web->sendHeader("Cache-Control", "no-store"); web->send(200, "application/json", phLs()); });
  web->on("/now", HTTP_GET, [] { web->sendHeader("Cache-Control", "no-store"); web->send(200, "application/json", phNow()); });
  web->on("/f", HTTP_GET, [] { String p = web->arg("p"); File f = phMay(p) ? SD.open(p) : File(); if (!f || f.isDirectory()) { web->send(404, "text/plain", "not found"); return; } web->sendHeader("Cache-Control", "no-store"); if (web->hasArg("dl")) web->sendHeader("Content-Disposition", "attachment; filename=\"" + baseName(p) + "\""); web->streamFile(f, web->hasArg("dl") ? "application/octet-stream" : p.endsWith(".wav") ? "audio/wav" : "text/plain; charset=utf-8"); });
  web->onNotFound([] { web->sendHeader("Location", "http://192.168.4.1/"); web->send(302); });
  web->begin(); return true;
}
static void phPoll() { if (phDns) phDns->processNextRequest(); if (web) web->handleClient(); int n = WiFi.softAPgetStationNum(); if (n != phSeen) { if (n > phSeen && !phStep) phStep = 1; phSeen = n; dirty = true; } }
static void phStop() { shStop(); if (phDns) { phDns->stop(); delete phDns; phDns = nullptr; } WiFi.softAPdisconnect(true); WiFi.mode(WIFI_OFF); }
#else
static bool phStart() { return true; } static void phPoll() {} static void phStop() {}
#endif
static void phEnter() {
  phPass = prefs.getString("phpass", ""); if (phPass.length() < 8) { char b[12]; snprintf(b, sizeof b, "%08lu", (unsigned long)(esp_random() % 100000000)); phPass = b; prefs.putString("phpass", phPass); }
  phUp = phFail = false; phStep = 0; phSeen = 0; phHits = 0; mountSd(); gpsStart(); netStop();
}
static void phLeave() { if (phUp) phStop(); phUp = false; }
static void phTick() {
  if (!phUp && !phFail && sdOk && !netInUse() && !netOff) { phUp = phStart(); phFail = !phUp; if (phFail) phStop(); dirty = true; }
  if (phUp) phPoll();
  static uint32_t last = 0; if (!dirty && millis() - last < 1000) return; dirty = false; last = millis();
  char b[24]; snprintf(b, sizeof b, "%d connected", phSeen); header("Phone map", 0x7E5F, phUp ? b : "starting"); cv.setTextColor(FG);
  if (!sdOk) cv.drawString("No SD card", 6, 40); else if (phFail) { cv.drawString("WiFi didn't start.", 6, 40); cv.drawString("Leave and try again", 6, 52); }
  else if (!phUp) { cv.drawString(radioOn ? "Stop the web radio first" : "Starting...", 6, 40); }
  else {
    String q = phStep ? String("http://192.168.4.1") : String("WIFI:T:WPA;S:") + PH_SSID + ";P:" + phPass + ";;"; cv.fillRect(4, 16, 104, 104, 0xFFFF);
#ifndef MOTHERLODE_SIM
    cv.qrcode(q.c_str(), 7, 19, 98, phStep ? 2 : 3);
#else
    cv.qrcode(q.c_str(), 7, 19, 98, phStep ? 2 : 3);
#endif
    int x = 116; cv.setTextColor(ACC); cv.drawString(phStep ? "2. Open the page" : "1. Join its WiFi", x, 18); cv.setTextColor(DIM); cv.drawString("Scan with the", x, 32); cv.drawString("phone's camera.", x, 42);
    if (!phStep) { cv.drawString("Or by hand:", x, 58); cv.setTextColor(FG); cv.drawString(PH_SSID, x, 69); cv.setTextColor(GOOD); cv.drawString(phPass, x, 80); cv.setTextColor(DIM); cv.drawString("\"No internet\" is", x, 97); cv.drawString("normal. Stay on.", x, 107); }
    else { cv.drawString("Or type:", x, 58); cv.setTextColor(FG); cv.drawString("192.168.4.1", x, 69); cv.setTextColor(DIM); cv.drawString("Turn off mobile", x, 86); cv.drawString("data if it won't", x, 96); cv.drawString("open.", x, 106); }
  }
  footer(phStep ? "Enter = back to step 1   ` stop" : "Enter = next   n new password   ` stop"); push();
}
static void phKey(const Key& k) {
  dirty = true; if (navCode(k) == K_ESC) goHome(); else if (navCode(k) == K_ENTER) phStep ^= 1;
  else if (k.ch == 'n' && !phStep) { prefs.putString("phpass", ""); phLeave(); phEnter(); }
}
