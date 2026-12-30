// GPS on the LoRa cap: position, waypoints with a compass arrow back, and GPX track logging.
#pragma once
#include "trail.h"
static TinyGPSPlus gps;
static bool gpsUp = false, trackOn = false;
struct Way { String name; double lat, lon; };
static std::vector<Way> ways;
static int gpsPage = 0, waySel = 0;
static String gpsMsg, wayDraft; static bool wayNaming = false, gpsShare = false, wayAsk = false;
static double trkLat = 0, trkLon = 0, trkDist = 0; static uint32_t trkAt = 0, trkPts = 0; static String trkFile;
static const char* GPX_TAIL = "</trkseg></trk></gpx>\n";
static bool gpsFix() { return gps.location.isValid() && gps.location.age() < 5000; }
static bool gpsMoving() { return gps.speed.isValid() && gps.speed.age() < 5000 && gps.speed.kmph() > 2.5; }
static void gpsStart() { if (!gpsUp) { Serial2.setRxBufferSize(1024); Serial2.begin(115200, SERIAL_8N1, 15, 13); gpsUp = true; } }
static void gpsLoadWays() {
  ways.clear();
  if (!mountSd()) return;
  if (!SD.exists("/motherlode/waypoints.csv") && SD.exists("/motherlode/way.tmp")) SD.rename("/motherlode/way.tmp", "/motherlode/waypoints.csv");
  File f = SD.open("/motherlode/waypoints.csv");
  while (f && f.available() && ways.size() < 200) {
    String s = f.readStringUntil('\n'); s.trim();
    int b = s.lastIndexOf(','), a = b > 0 ? s.lastIndexOf(',', b - 1) : -1;
    if (a > 0) ways.push_back({s.substring(0, a), atof(s.substring(a + 1, b).c_str()), atof(s.substring(b + 1).c_str())});
  }
}
static bool waySave(String n) {
  for (size_t i = 0; i < n.length(); i++) if (n[i] == ',') n[i] = ' ';
  if (!mountSd()) return false;
  File f = SD.open("/motherlode/waypoints.csv", FILE_APPEND);
  if (!f) return false;
  char b[48]; snprintf(b, sizeof b, ",%.6f,%.6f", gps.location.lat(), gps.location.lng());
  String line = n + b; bool ok = f.println(line) == line.length() + 2; f.close();
  if (ok) ways.push_back({n, gps.location.lat(), gps.location.lng()});
  return ok;
}
static bool trkWrite(const String& s, bool create) {  // the closing tags are rewritten every time, so the file is always valid
  File f = create ? SD.open(trkFile.c_str(), FILE_WRITE) : SD.open(trkFile.c_str(), "r+");
  if (!f) return false;
  if (!create) f.seek(f.size() - strlen(GPX_TAIL));
  String all = s + GPX_TAIL; bool ok = f.print(all) == all.length(); f.close();
  return ok;
}
static void trkToggle() {
  if (trackOn) { trackOn = false; gpsMsg = "Track saved"; return; }
  if (!gpsFix()) { gpsMsg = "Wait for a fix first"; return; }
  if (!mountSd()) { gpsMsg = "No SD card"; return; }
  if (!SD.exists("/tracks")) SD.mkdir("/tracks");
  int n = 1; char b[32]; do snprintf(b, sizeof b, "/tracks/track_%03d.gpx", n++); while (SD.exists(b) && n < 1000);
  trkFile = b; trkPts = 0; trkDist = 0; trkAt = 0;
  trackOn = trkWrite("<?xml version=\"1.0\"?>\n<gpx version=\"1.1\" creator=\"Motherlode\" xmlns=\"http://www.topografix.com/GPX/1/1\"><trk><trkseg>\n", true);
  gpsMsg = trackOn ? "Recording " + baseName(trkFile) : String("Can't write to SD");
}
// Breadcrumbs: kept by themselves whenever the GPS is on, so there's always a way back.
static trail::Trail crumbs; static bool crumbHold = false, crumbReady = false; static uint32_t crumbAt = 0;
static const char *CRUMB_FILE = "/motherlode/trail.csv", *CRUMB_OLD = "/motherlode/trail_old.csv";
static void crumbNew() { crumbs = trail::Trail(); if (sdOk) { SD.remove(CRUMB_OLD); if (SD.exists(CRUMB_FILE)) SD.rename(CRUMB_FILE, CRUMB_OLD); } }
static void crumbLoad() {
  if (sdOk && !SD.exists(CRUMB_FILE) && SD.exists("/motherlode/trail.tmp")) SD.rename("/motherlode/trail.tmp", CRUMB_FILE);
  crumbs = trail::Trail(); File f = mountSd() ? SD.open(CRUMB_FILE) : File(); if (!f) return;
  while (f.available()) { String s = f.readStringUntil('\n'); int c = s.indexOf(','); if (c < 1) continue; double la = atof(s.substring(0, c).c_str()), lo = atof(s.substring(c + 1).c_str()); if (fabs(la) > 0.001 && fabs(la) <= 90 && fabs(lo) <= 180) crumbs.add({(int32_t)lround(la * 1e7), (int32_t)lround(lo * 1e7)}); }
}
// Picking the trail up again after a restart, or after walking back along part of it.
static void crumbResume(const trail::P& q) {
  if (crumbs.p.size() < 2) return; auto k = trail::back(crumbs.p, q, crumbs.gap);
  if (k.off > 300) { crumbNew(); return; }                                                   // somewhere else: a new trip
  if (k.off > 40 || trail::dist(crumbs.p.back(), q) < std::max(30.0f, crumbs.gap * 2)) return;  // still at the end of it
  crumbs.p.resize(k.at + 1); if (!sdOk) return;                                              // part way back: drop the bit already walked back, so the way home stays simple
  File f = SD.open("/motherlode/trail.tmp", FILE_WRITE); if (!f) return; bool ok = true; for (auto& p : crumbs.p) { char b[40]; snprintf(b, sizeof b, "%.6f,%.6f\n", p.la / 1e7, p.lo / 1e7); ok = ok && f.print(b) == strlen(b); } f.close();
  if (!ok) { SD.remove("/motherlode/trail.tmp"); return; } SD.remove(CRUMB_OLD); SD.rename(CRUMB_FILE, CRUMB_OLD); SD.rename("/motherlode/trail.tmp", CRUMB_FILE);
}
static void crumbService() {
  static bool held = false; if (crumbHold) { held = true; return; }
  if (!gpsFix() || gps.hdop.hdop() > 4 || millis() - crumbAt < 2000) return; crumbAt = millis();
  trail::P q = {(int32_t)lround(gps.location.lat() * 1e7), (int32_t)lround(gps.location.lng() * 1e7)};
  if (!crumbReady) { crumbReady = true; crumbLoad(); held = true; }
  if (held) { held = false; crumbResume(q); }
  if (!crumbs.add(q) || !sdOk) return;
  File f = SD.open(CRUMB_FILE, FILE_APPEND); if (f) { char b[40]; snprintf(b, sizeof b, "%.6f,%.6f\n", q.la / 1e7, q.lo / 1e7); f.print(b); f.close(); }
}
static bool wayDelete(int i) {  // writes a new file first, so a power cut can't lose the list
  if (i < 0 || i >= (int)ways.size() || !mountSd()) return false; File f = SD.open("/motherlode/way.tmp", FILE_WRITE); if (!f) return false; bool ok = true;
  for (int k = 0; k < (int)ways.size(); k++) { if (k == i) continue; char b[48]; snprintf(b, sizeof b, ",%.6f,%.6f\r\n", ways[k].lat, ways[k].lon); String s = ways[k].name + b; ok = ok && f.print(s) == s.length(); }
  f.close(); if (!ok) { SD.remove("/motherlode/way.tmp"); return false; } SD.remove("/motherlode/waypoints.csv"); if (!SD.rename("/motherlode/way.tmp", "/motherlode/waypoints.csv")) return false; ways.erase(ways.begin() + i); return true;
}
static void gpsService() {
  if (!gpsUp) return;
  int n = 1024; while (n-- && Serial2.available()) gps.encode(Serial2.read());
  static bool timeSet = false;
  if (!timeSet && !clockSet() && gps.date.isValid() && gps.date.year() > 2024 && gps.time.isValid() && gps.time.age() < 1500) {
    // days since 1970 from the civil date (UTC)
    int y = gps.date.year(), m = gps.date.month(), d = gps.date.day(); y -= m <= 2; int e = y / 400, yo = y - e * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    timeval tv = {(time_t)((e * 146097L + yo * 365 + yo / 4 - yo / 100 + doy - 719468L) * 86400L + gps.time.hour() * 3600L + gps.time.minute() * 60 + gps.time.second()), 0};
    settimeofday(&tv, nullptr); timeSet = true;
  }
  crumbService();
  if (trackOn && gpsFix() && gps.hdop.hdop() < 5 && millis() - trkAt > 2000) {
    double la = gps.location.lat(), lo = gps.location.lng(), d = trkPts ? TinyGPSPlus::distanceBetween(trkLat, trkLon, la, lo) : 0;
    if (!trkPts || d > 5) {
      char b[200], t[40] = "";
      if (clockSet()) { time_t now = time(nullptr); struct tm u; gmtime_r(&now, &u); strftime(t, sizeof t, "<time>%Y-%m-%dT%H:%M:%SZ</time>", &u); }
      snprintf(b, sizeof b, "<trkpt lat=\"%.6f\" lon=\"%.6f\"><ele>%.1f</ele>%s</trkpt>\n", la, lo, gps.altitude.meters(), t);
      trkAt = millis();
      if (trkWrite(b, false)) { trkDist += d; trkLat = la; trkLon = lo; trkPts++; } else { trackOn = false; gpsMsg = "SD error, track stopped"; dirty = true; }
    }
  }
}
static void gpsEnter() { gpsStart(); gpsLoadWays(); gpsMsg = ""; wayNaming = gpsShare = wayAsk = false; }
static void gpsTick() {
  static uint32_t last = 0;
  if (!dirty && millis() - last < 250) return;
  dirty = false; last = millis();
  char b[48]; bool fix = gpsFix();
  snprintf(b, sizeof b, "%s%d sats", trackOn ? "REC  " : "", (int)gps.satellites.value());
  header(gpsPage ? "Waypoints" : "GPS", 0x97E0, b);
  if (gps.charsProcessed() < 10) { cv.setTextColor(ACC); cv.drawString("No GPS heard. It's in the LoRa cap.", 6, 40); footer("` back"); push(); return; }
  if (gpsPage == 0) {
    cv.setFont(&fonts::Font4); cv.setTextColor(fix ? FG : DIM);
    if (gps.location.isValid()) { snprintf(b, sizeof b, "%.5f", gps.location.lat()); cv.drawString(b, 6, 20); snprintf(b, sizeof b, "%.5f", gps.location.lng()); cv.drawString(b, 6, 46); }
    else cv.drawString("Searching...", 6, 30);
    cv.setFont(&fonts::Font0); cv.setTextColor(DIM);
    if (!fix) cv.drawString("Go outside with a clear view of the sky", 4, 76);
    else {
      snprintf(b, sizeof b, "Speed %.1f km/h   Alt %.0f m", gps.speed.kmph(), gps.altitude.meters()); cv.drawString(b, 6, 76);
      snprintf(b, sizeof b, "Heading %s   Accuracy %s", gpsMoving() ? TinyGPSPlus::cardinal(gps.course.deg()) : "(move)", gps.hdop.hdop() < 1.5 ? "great" : gps.hdop.hdop() < 4 ? "ok" : "poor"); cv.drawString(b, 6, 88);
    }
    if (trackOn) { snprintf(b, sizeof b, "Track %.2f km, %lu points", trkDist / 1000, (unsigned long)trkPts); cv.setTextColor(BAD); cv.drawString(b, 6, 100); }
  } else {
    if (ways.empty()) { cv.setTextColor(DIM); cv.drawString("None yet. Press w to save this spot.", 6, 40); }
    int rows = rowsFor(8, 11), top = std::max(0, std::min(waySel - 3, (int)ways.size() - rows));
    body();
    for (int r = 0; r < rows && top + r < (int)ways.size(); r++) { int y = 18 + r * lineH(11); if (top + r == waySel) cv.fillRect(0, y - 2, 128, lineH(11), SEL); cv.setTextColor(FG); cv.drawString(fitPx(fold(ways[top + r].name), 122), 4, y - up()); }
    cv.setFont(&fonts::Font0);
    if (waySel < (int)ways.size() && fix) {
      double d = TinyGPSPlus::distanceBetween(gps.location.lat(), gps.location.lng(), ways[waySel].lat, ways[waySel].lon), br = TinyGPSPlus::courseTo(gps.location.lat(), gps.location.lng(), ways[waySel].lat, ways[waySel].lon);
      bool mv = gpsMoving(); float a = (br - (mv ? gps.course.deg() : 0) - 90) * 0.0174533f; int cx = 184, cy = 52, R = 30;
      cv.drawCircle(cx, cy, R + 3, DIM);
      cv.fillTriangle(cx + cosf(a) * R, cy + sinf(a) * R, cx + cosf(a + 2.5f) * 18, cy + sinf(a + 2.5f) * 18, cx + cosf(a - 2.5f) * 18, cy + sinf(a - 2.5f) * 18, ACC);
      cv.setTextDatum(top_center); cv.setTextColor(FG);
      snprintf(b, sizeof b, d < 1000 ? "%.0f m" : "%.2f km", d < 1000 ? d : d / 1000); cv.drawString(b, cx, 90);
      snprintf(b, sizeof b, "%.0f deg %s", br, TinyGPSPlus::cardinal(br)); cv.setTextColor(DIM); cv.drawString(b, cx, 101);
      cv.drawString(mv ? "up = ahead" : "up = north", cx, 112); cv.setTextDatum(top_left);
    }
  }
  if (wayAsk) { cv.fillRect(0, 100, W, 35, BAD); cv.setTextColor(FG); cv.drawString(("Delete " + fold(ways[waySel].name) + "?").substring(0, 38), 4, 105); cv.drawString("y = yes   any other key = no", 4, 119); }
  else if (gpsShare) { cv.fillRect(0, 100, W, 35, PANEL); cv.setTextColor(ACC); cv.drawString("Post your exact position on the PUBLIC", 4, 104); cv.drawString("mesh channel?   y = yes   any key = no", 4, 116); }
  else if (wayNaming) { cv.fillRect(0, 108, W, 13, BG); cv.setTextColor(DIM); cv.drawString("Name this spot, then Enter", 4, 110); inputBar(wayDraft); }
  else if (gpsMsg.length()) { cv.setTextColor(ACC); cv.drawString(gpsMsg, 4, 114); }
  if (!gpsShare && !wayNaming && !wayAsk) footer(gpsPage ? "w save   d delete   Tab GPS   ` back" : "w save  t track  m mesh  Tab list  `");
  push();
}
static void gpsKey(const Key& k) {
  dirty = true;
  if (gpsShare) {
    gpsShare = false; gpsMsg = "Not sent";
    if (k.ch == 'y' && gpsFix()) { char b[64]; snprintf(b, sizeof b, "My position: %.5f, %.5f", gps.location.lat(), gps.location.lng()); uint32_t id = meshQueue(mt::ALL, mt::PORT_TEXT, b); if (id) { meshAdd({meshId, id, b, true, 0, 0}); gpsMsg = "Sent to mesh"; } }
    return;
  }
  if (wayNaming) {
    if (k.code == K_ESC) wayNaming = false;
    else if (k.code == K_BKSP) { if (wayDraft.length()) wayDraft.remove(wayDraft.length() - 1); }
    else if (k.code == K_ENTER) { wayDraft.trim(); if (!wayDraft.length()) return; if (!gpsFix()) gpsMsg = "Lost the fix, NOT saved"; else gpsMsg = waySave(wayDraft) ? "Saved" : "NOT saved - check SD"; wayNaming = false; }
    else if (k.ch && !k.ctrl && wayDraft.length() < 30) wayDraft += k.ch;
    return;
  }
  if (wayAsk) { wayAsk = false; if (k.ch == 'y') { gpsMsg = wayDelete(waySel) ? "Deleted" : "SD error, not deleted"; waySel = std::max(0, std::min(waySel, (int)ways.size() - 1)); } return; }
  gpsMsg = "";
  if (gpsPage && k.ch == 'd' && waySel < (int)ways.size()) wayAsk = true;
  else if (k.code == K_TAB) gpsPage ^= 1;
  else if (k.ch == 'w') { if (gpsFix()) { wayNaming = true; wayDraft = ""; } else gpsMsg = "Wait for a fix first"; }
  else if (k.ch == 't') trkToggle();
  else if (k.ch == 'm') { if (meshState != M_ON) gpsMsg = "Start the Mesh app first"; else if (gpsFix()) gpsShare = true; else gpsMsg = "Wait for a fix first"; }
  else if (navCode(k) == K_ESC) goHome();
  else if (navCode(k) == K_UP) waySel = std::max(0, waySel - 1);
  else if (navCode(k) == K_DOWN) waySel = std::max(0, std::min((int)ways.size() - 1, waySel + 1));
}
