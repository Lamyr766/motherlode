// Radiation map: MightyOhm Geiger counter on the Grove port + GPS -> /rad/rad_NNN.csv and .kml
#pragma once
#include "rad.h"
struct RPos { double lat, lon; float alt, hdop; bool ok; };
struct RDot { float x, y; uint8_t lvl; };
static const uint16_t R_COL[] = {0x3D88, 0xFFE0, 0xFC00, 0xF800};
static const char* R_NAME[] = {"background", "above background", "HOT", "VERY HOT"};
static uint32_t rCnt[rad::WIN]; static RPos rPos[rad::WIN]; static uint32_t rN = 0, rLast = 0; static rad::Line rLine = {0, 0, 0};
static char rBuf[80]; static int rLen = 0; static bool rPort = false, rTrack = false, rSound = true, rGotAny = false;
static float rBg = 0; static uint32_t rBgSum = 0; static int rBgSecs = -1;  // -1 = not measuring
static std::vector<RDot> rDots; static double rLat0 = 0, rLon0 = 0, rPrevLat = 0, rPrevLon = 0; static bool rPrev = false; static int rPrevLvl = 0;
static int rNo = 0, rPage = 0, rLvl = 0, rRun = 0; static uint32_t rPts = 0; static float rTop = 0, rRunTop = 0; static RPos rRunPos; static uint32_t rRunCpm = 0;
static bool rTyping = false; static String rDraft, rMsg; static uint16_t rHist[116];
static const char* R_HEAD = "when,lat,lon,alt_m,hdop,cpm,times_background,level,background_cpm,source\n";
static bool rLive() { return rGotAny && millis() - rLast < 3500; }
static uint32_t rSum() { uint32_t s = 0; for (int i = 0; i < rad::WIN; i++) s += rCnt[i]; return s; }
static bool rFull() { return rN >= (uint32_t)rad::WIN; }
static void rPortOn() { if (rPort) return; Serial1.setRxBufferSize(512); Serial1.begin(9600, SERIAL_8N1, GROVE_RX, -1); rPort = true; rLen = 0; rN = 0; rGotAny = false; }  // listens only
static String rFile(const char* e) { char b[32]; snprintf(b, sizeof b, "/rad/rad_%03d.%s", rNo, e); return b; }
static String rKmlHead() {
  String h = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<kml xmlns=\"http://www.opengis.net/kml/2.2\"><Document><name>Motherlode radiation map</name>\n";
  static const char* C[] = {"ff50c050", "ff00e0ff", "ff0080ff", "ff0000ff"};
  for (int i = 0; i < 4; i++) h += String("<Style id=\"r") + String(i) + "\"><LineStyle><color>" + C[i] + "</color><width>6</width></LineStyle><IconStyle><color>" + C[i] + "</color></IconStyle></Style>\n";
  return h;
}
static bool rCsv(const RPos& p, uint32_t cpm, float x, int lvl, float bg, const char* src) {
  char t[24] = "", b[180]; if (clockSet()) { time_t n = time(nullptr); struct tm u; localtime_r(&n, &u); strftime(t, sizeof t, "%Y-%m-%d %H:%M:%S", &u); }
  snprintf(b, sizeof b, "%s,%.6f,%.6f,%.1f,%.1f,%lu,%.2f,%d,%.1f,%s\n", t, p.lat, p.lon, p.alt, p.hdop, (unsigned long)cpm, x, lvl, bg, src);
  return plAppend(rFile("csv").c_str(), R_HEAD, b, "");
}
static bool rPin(const RPos& p, uint32_t cpm, float x, int lvl, const char* src) {
  char b[330]; snprintf(b, sizeof b, "<Placemark><name>%.1fx</name><styleUrl>#r%d</styleUrl><description>%lu cpm, %.1f times background (%s)</description><Point><coordinates>%.6f,%.6f,0</coordinates></Point></Placemark>\n", x, lvl, (unsigned long)cpm, x, src, p.lon, p.lat);
  return plAppend(rFile("kml").c_str(), rKmlHead(), b, KML_TAIL);
}
static void rDot(const RPos& p, int lvl) {
  if (rDots.empty()) { rLat0 = p.lat; rLon0 = p.lon; }
  if (rDots.size() >= 600) { std::vector<RDot> k; for (size_t i = 0; i < rDots.size(); i++) if (rDots[i].lvl || i % 2) k.push_back(rDots[i]); if (k.size() > 500) k.erase(k.begin(), k.begin() + (k.size() - 500)); rDots.swap(k); }  // thin the picture, never the files
  rDots.push_back({(float)((p.lon - rLon0) * 111320 * cos(rLat0 * 0.0174533)), (float)((p.lat - rLat0) * 111320), (uint8_t)lvl});
}
static bool rNewFile() {
  if (!mountSd()) { rMsg = "No SD card"; return false; }
  if (!SD.exists("/rad")) SD.mkdir("/rad");
  rNo = prefs.getInt("radno", 0) + 1; while (SD.exists(rFile("csv").c_str())) rNo++;
  prefs.putInt("radno", rNo); rDots.clear(); rPts = 0; rTop = 0; rPrev = false; rRun = 0; rRunTop = 0;
  return true;
}
static void rFlushRun() { if (rRun && rRunTop > 0 && !rPin(rRunPos, rRunCpm, rRunTop, rRun, "counter")) rMsg = "SD error: hot spot pin not saved"; rRun = 0; rRunTop = 0; }
static void rStop(const char* why) { if (!rTrack) return; rTrack = false; rFlushRun(); rMsg = why; dirty = true; }
static void rGiveUpPort() { rStop("Track stopped: Pi Term took the port"); rBgSecs = -1; if (rPort) { Serial1.end(); rPort = false; } }
static void rGotLine() {
  uint32_t now = millis();
  if (rGotAny && now - rLast > 3500) { rN = 0; rPrev = false; rBgSecs = rBgSecs >= 0 ? 0 : -1; rBgSum = 0; }  // cable was out: don't mix old and new counts
  rGotAny = true; rLast = now; int i = rN % rad::WIN;
  rCnt[i] = rLine.cps; rPos[i] = {gps.location.lat(), gps.location.lng(), (float)gps.altitude.meters(), (float)gps.hdop.hdop(), gpsFix() && gps.hdop.hdop() < 6}; rN++;
  dirty = true;
  if (rBgSecs >= 0) { rBgSum += rLine.cps; if (++rBgSecs >= 120) { rBg = std::max(1.0f, rBgSum * 60.0f / rBgSecs); prefs.putFloat("radbg", rBg); rBgSecs = -1; rMsg = "Background saved"; rN = 0; } return; }
  if (!rFull()) return;
  uint32_t s = rSum(); int was = rLvl; rLvl = rad::level(s, rad::WIN, rBg);
  memmove(rHist, rHist + 1, sizeof rHist - sizeof rHist[0]); rHist[115] = std::min<uint32_t>(65535, s * 60 / rad::WIN);
  if (rSound && rLvl && (rLvl > was || rN % 2 == 0)) M5Cardputer.Speaker.tone(500 + 500 * rLvl, 60, 3);
  static const char* STRONG = "STRONG source. Don't linger"; if (rLine.usv >= 5) rMsg = STRONG; else if (rMsg == STRONG) rMsg = "";
  if (!rTrack || rN % 5) return;
  // the counts cover the last 15 s, so they belong to where you were in the middle of them, not where you are now
  RPos p = rPos[(rN - 1 - rad::WIN / 2) % rad::WIN];
  if (!p.ok) { rPrev = false; return; }
  double d = rPrev ? TinyGPSPlus::distanceBetween(rPrevLat, rPrevLon, p.lat, p.lon) : 1e9;
  if (d < 3 && rLvl <= rPrevLvl) return;  // standing still
  uint32_t cpm = s * 60 / rad::WIN; float x = rad::ratio(s, rad::WIN, rBg);
  bool ok = rCsv(p, cpm, x, rLvl, rBg, "counter");
  if (ok && rPrev && d < 200) { char b[260]; snprintf(b, sizeof b, "<Placemark><styleUrl>#r%d</styleUrl><LineString><coordinates>%.6f,%.6f,0 %.6f,%.6f,0</coordinates></LineString></Placemark>\n", rLvl, rPrevLon, rPrevLat, p.lon, p.lat); ok = plAppend(rFile("kml").c_str(), rKmlHead(), b, KML_TAIL); }
  if (!ok) { sdOk = false; rTrack = false; rMsg = "SD ERROR. Track stopped"; M5Cardputer.Speaker.tone(300, 600, 3); return; }
  if (rLvl) { rRun = std::max(rRun, rLvl); if (x > rRunTop) { rRunTop = x; rRunPos = p; rRunCpm = cpm; } } else rFlushRun();  // one pin per hot spot, at its peak
  rTop = std::max(rTop, x); rDot(p, rLvl); rPrev = true; rPrevLat = p.lat; rPrevLon = p.lon; rPrevLvl = rLvl; rPts++;
}
static void radService() {
  if (!rPort) return;
  int n = 256;
  while (n-- && Serial1.available()) { char c = Serial1.read(); if (c == '\n' || c == '\r') { rBuf[rLen] = 0; if (rLen && rad::parse(rBuf, rLine)) rGotLine(); rLen = 0; } else if (rLen < (int)sizeof rBuf - 1) rBuf[rLen++] = c; else rLen = 0; }
}
static void radEnter() { gpsStart(); rPortOn(); rBg = prefs.getFloat("radbg", 0); rTyping = false; if (!rTrack) rMsg = ""; M5Cardputer.Speaker.begin(); }
static void radLeave() { rBgSecs = -1; if (!rTrack && rPort) { Serial1.end(); rPort = false; } }
static bool rSpot(uint32_t cpm, float bg) {  // a reading typed in from another meter
  RPos p = {gps.location.lat(), gps.location.lng(), (float)gps.altitude.meters(), (float)gps.hdop.hdop(), gpsFix()};
  if (!p.ok) { rMsg = "No GPS fix, NOT saved"; return false; }
  if (!mountSd()) { rMsg = "No SD card, NOT saved"; return false; }
  if (!rNo && !rNewFile()) return false;
  float x = cpm / bg; int l = x >= 10 ? 3 : x >= 3 ? 2 : x >= 1.5f ? 1 : 0;
  bool ok = rCsv(p, cpm, x, l, bg, "typed") && rPin(p, cpm, x, l, "typed in");
  if (ok) { rDot(p, l); rPts++; } else sdOk = false;
  rMsg = ok ? "Spot saved" : "SD error, NOT saved";
  return ok;
}
static void radTick() {
  static uint32_t last = 0; if (!dirty && millis() - last < 1000) return;
  dirty = false; last = millis(); char b[56]; snprintf(b, sizeof b, "%s%s %d sats", rTrack ? "REC  " : "", gpsFix() ? "GPS ok" : "no fix", (int)gps.satellites.value());
  header(rPage ? "Rad map" : "Radiation", 0xFFE0, b); uint32_t s = rSum(), cpm = s * 60 / rad::WIN;
  if (rPage) {
    float x0 = 0, x1 = 0, y0 = 0, y1 = 0; for (auto& d : rDots) { x0 = std::min(x0, d.x); x1 = std::max(x1, d.x); y0 = std::min(y0, d.y); y1 = std::max(y1, d.y); }
    float sc = std::min(150 / std::max(20.0f, x1 - x0), 90 / std::max(20.0f, y1 - y0)), mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
    for (int l = 0; l < 4; l++) for (auto& d : rDots) if (d.lvl == l) cv.fillCircle(80 + (d.x - mx) * sc, 66 - (d.y - my) * sc, l ? 2 + l : 1, R_COL[l]);
    if (rDots.size()) { auto& d = rDots.back(); cv.drawCircle(80 + (d.x - mx) * sc, 66 - (d.y - my) * sc, 6, FG); } else { cv.setTextColor(DIM); cv.drawString("Nothing mapped yet", 20, 60); }
    cv.setTextColor(DIM); cv.drawString("N up", 4, 16); snprintf(b, sizeof b, "%lu points", (unsigned long)rPts); cv.drawString(b, 170, 20); snprintf(b, sizeof b, "top %.1fx", rTop); cv.drawString(b, 170, 34); for (int l = 0; l < 4; l++) { static const char* N[] = {"normal", "above", "3x +", "10x +"}; cv.fillCircle(174, 53 + l * 12, 3, R_COL[l]); cv.drawString(N[l], 184, 50 + l * 12); }
    cv.drawFastHLine(170, 106, 30, FG); snprintf(b, sizeof b, "%.0f m", 30 / sc); cv.drawString(b, 204, 102);
  } else if (rBgSecs >= 0) {
    cv.setFont(&fonts::Font4); cv.setTextColor(ACC); cv.drawString("Background...", 6, 24); cv.setFont(&fonts::Font0); cv.setTextColor(FG); snprintf(b, sizeof b, "%d of 120 seconds, %lu counts", rBgSecs, (unsigned long)rBgSum); cv.drawString(b, 6, 54);
    cv.drawRect(6, 68, 228, 8, DIM); cv.fillRect(6, 68, 228 * rBgSecs / 120, 8, ACC); cv.setTextColor(DIM); cv.drawString("Do this away from the rocks and the", 6, 86); cv.drawString("dump. Keep still until it's done.", 6, 96);
  } else if (!rLive()) {
    cv.setTextColor(ACC); cv.drawString(rGotAny ? "LOST the counter. Check the wires." : "No counter heard yet", 6, 20); cv.setTextColor(FG); cv.drawString("MightyOhm J7 pin 5 (TX)  -> G1", 6, 38); cv.drawString("MightyOhm J7 pin 1 (GND) -> black GND", 6, 50); cv.setTextColor(BAD); cv.drawString("Leave the red 5V wire disconnected", 6, 64); cv.setTextColor(DIM); cv.drawString("Other meter? m types in a reading.", 6, 82);
  } else {
    cv.setFont(&fonts::Font4); cv.setTextColor(rFull() ? R_COL[rLvl] : DIM); if (rFull()) snprintf(b, sizeof b, "%lu cpm", (unsigned long)cpm); else snprintf(b, sizeof b, "wait %d s", rad::WIN - (int)rN); cv.drawString(b, 6, 17);
    cv.setTextDatum(top_right); if (rBg > 0 && rFull()) { snprintf(b, sizeof b, "%.1fx", rad::ratio(s, rad::WIN, rBg)); cv.drawString(b, W - 6, 17); } cv.setTextDatum(top_left); cv.setFont(&fonts::Font0);
    cv.setTextColor(rBg > 0 ? R_COL[rLvl] : ACC); cv.drawString(rBg <= 0 ? "Press b to measure background first" : rFull() ? R_NAME[rLvl] : "", 6, 44);
    cv.setTextColor(DIM); if (rBg > 0) { snprintf(b, sizeof b, "background %.0f", rBg); cv.setTextDatum(top_right); cv.drawString(b, W - 6, 44); cv.setTextDatum(top_left); }
    float top = std::max(20.0f, rBg * 3); for (uint16_t v : rHist) top = std::max(top, (float)v); for (int i = 0; i < 116; i++) { int h = rHist[i] / top * 48; cv.fillRect(4 + i * 2, 108 - h, 2, h, rBg > 0 ? R_COL[rad::level(rHist[i] * rad::WIN / 60, rad::WIN, rBg)] : DIM); }
    if (rBg > 0) cv.drawFastHLine(4, 108 - (int)(rBg / top * 48), 232, FG);
  }
  if (rTyping) { cv.fillRect(0, 96, W, 25, PANEL); cv.setTextColor(FG); cv.drawString("Reading / its background, like 120/25", 4, 100); cv.setTextColor(rMsg.length() ? BAD : DIM); cv.drawString(rMsg.length() ? rMsg : String("both in cpm, from the same meter"), 4, 110); inputBar(rDraft); }
  else { if (rMsg.length()) { cv.fillRect(0, 111, W, 11, BG); cv.setTextColor(ACC); cv.drawString(rMsg, 4, 113); } footer("b bkgnd t track m type l log s snd Tab"); }
  push();
}
static void radKey(const Key& k) {
  dirty = true;
  if (rTyping) {
    rMsg = "";
    if (k.code == K_ESC) rTyping = false; else if (k.code == K_BKSP) { if (rDraft.length()) rDraft.remove(rDraft.length() - 1); }
    else if (k.code == K_ENTER) { int sl = rDraft.indexOf('/'); float v = atof(rDraft.c_str()), g = sl > 0 ? atof(rDraft.substring(sl + 1).c_str()) : prefs.getFloat("typebg", 0); if (v <= 0 || g <= 0) { rMsg = "Need both, like 120/25"; return; } prefs.putFloat("typebg", g); if (rSpot(v, g)) rTyping = false; }
    else if (((k.ch >= '0' && k.ch <= '9') || k.ch == '/' || k.ch == '.') && rDraft.length() < 14) rDraft += k.ch;
    return;
  }
  if (navCode(k) == K_ESC) { goHome(); return; }
  rMsg = "";
  if (k.code == K_TAB) rPage ^= 1;
  else if (k.ch == 's') { rSound = !rSound; rMsg = rSound ? "Beeps on" : "Beeps off"; }
  else if (k.ch == 'm') { rTyping = true; rDraft = ""; }
  else if (k.ch == 'b') { if (rBgSecs >= 0) { rBgSecs = -1; rMsg = "Cancelled"; } else if (rTrack) rMsg = "Stop the track first"; else if (!rLive()) rMsg = "No counter heard"; else { rBgSecs = 0; rBgSum = 0; rPage = 0; } }
  else if (k.ch == 't') {
    if (rTrack) rStop("Saved. Copy it off with Share");
    else if (rBg <= 0) rMsg = "Press b first, away from the rocks"; else if (rBgSecs >= 0) rMsg = "Wait for the background"; else if (!rLive()) rMsg = "No counter heard"; else if (!gpsFix()) rMsg = "Wait for a GPS fix"; else if (rNewFile()) { rTrack = true; rMsg = "Tracking. Walk slowly"; }
  } else if (k.ch == 'l') {
    if (!rLive() || !rFull()) { rMsg = "No reading to log"; return; } if (pfOpen) { rMsg = "Finish your open find in Prospect"; return; }
    char b[40]; uint32_t s = rSum(); if (rBg > 0) snprintf(b, sizeof b, "%lu cpm, %.1fx bkgnd", (unsigned long)(s * 60 / rad::WIN), rad::ratio(s, rad::WIN, rBg)); else snprintf(b, sizeof b, "%lu cpm", (unsigned long)(s * 60 / rad::WIN));
    pfNew(); pf.kind = 2; pf.text[F_RAD] = b; pfField = F_NAME; openByName(plEnter);
  }
}
