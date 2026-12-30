// Prospector's log and shaft depth.
#pragma once
#include "depth.h"

// ================= Prospector's log: /prospect/log.csv and /prospect/log.kml =================
enum { F_POS, F_KIND, F_NAME, F_MIN, F_VIN, F_HARD, F_UV, F_RAD, F_DIP, F_DIR, F_DEPTH, F_NOTE, F_VOICE, F_SAVE, F_COUNT };
static const char* F_LABEL[] = {"Position", "Kind", "Name", "Minerals", "Vinegar", "Hardness", "UV glow", "Radiation", "Slope", "Slopes to", "Depth", "Note", "Voice", "SAVE"};
static const char* KINDS[] = {"Outcrop", "Loose rock", "Sample", "Vein", "Shaft", "Adit", "Pit / trench", "Tailings", "Other"};
static const char* VINS[] = {"not tested", "no fizz", "weak fizz", "strong fizz"};
static const int KIND_N = 9, KIND_SHAFT = 4;
struct Find { bool fix = false; double lat = 0, lon = 0, alt = 0; float hdop = 0; int kind = 0, vin = 0, hard = 0; String when, text[F_COUNT], voice; };  // hard is in half steps
static Find pf; static bool pfOpen = false;  // an unsaved find survives leaving the app
static int pfField = 0, plMode = 0, plSel = 0, plTop = 0, plLine = 0;  // mode 0 list, 1 form, 2 reading one, 3 confirm discard, 4 confirm delete
static String plMsg; static uint32_t plMsgAt = 0;
struct PlRow { String id, name; uint32_t pos; };
static std::vector<PlRow> plRows; static std::vector<String> plLines;
static const char* PL_CSV = "/prospect/log.csv"; static const char* PL_KML = "/prospect/log.kml";
static const char* PL_HEAD = "id,when,lat,lon,alt_m,hdop,kind,name,minerals,vinegar,hardness,uv,radiation,slope_deg,slopes_to,depth,note,voice";
static const char* KML_TAIL = "</Document></kml>\n";
static void plSay(const String& s) { plMsg = s; plMsgAt = millis(); dirty = true; }
static bool fIsText(int f) { return f == F_NAME || f == F_MIN || f == F_UV || f == F_RAD || f == F_DIR || f == F_DEPTH || f == F_NOTE; }
static String csvCell(const String& s) { String o = "\""; for (size_t i = 0; i < s.length(); i++) { if (s[i] == '"') o += '"'; o += s[i] == '\n' || s[i] == '\r' ? ' ' : s[i]; } o += '"'; return o; }
static std::vector<String> csvSplit(const String& s) {
  std::vector<String> v; String c; bool q = false;
  for (size_t i = 0; i < s.length(); i++) { char x = s[i]; if (q) { if (x == '"') { if (i + 1 < s.length() && s[i + 1] == '"') { c += '"'; i++; } else q = false; } else c += x; } else if (x == '"') q = true; else if (x == ',') { v.push_back(c); c = ""; } else c += x; }
  v.push_back(c); return v;
}
static String hardStr(int h) { char b[8]; if (!h) return ""; snprintf(b, sizeof b, h % 2 ? "%d.5" : "%d", h / 2); return b; }
static void pfFix() { pf.fix = gpsFix(); if (pf.fix) { pf.lat = gps.location.lat(); pf.lon = gps.location.lng(); pf.alt = gps.altitude.meters(); pf.hdop = gps.hdop.hdop(); } }
static void pfNew() {
  pf = Find(); pfOpen = true; pfField = F_POS; plMode = 1; pfFix(); char b[24] = "";
  if (clockSet()) { time_t n = time(nullptr); struct tm t; localtime_r(&n, &t); strftime(b, sizeof b, "%Y-%m-%d %H:%M", &t); }
  pf.when = b; dirty = true;
}
static String pfShow(int f) {
  char b[48];
  switch (f) {
    case F_POS: if (!pf.fix) return "NO FIX (Enter = retry)"; snprintf(b, sizeof b, "%.5f, %.5f", pf.lat, pf.lon); return b;
    case F_KIND: return KINDS[pf.kind];
    case F_VIN: return VINS[pf.vin];
    case F_HARD: return pf.hard ? hardStr(pf.hard) : String("not tested");
    case F_DIP: return pf.text[F_DIP].length() ? pf.text[F_DIP] + " deg from flat" : String("");
    case F_VOICE: return recOn ? String("RECORDING, any key stops") : pf.voice.length() ? baseName(pf.voice) : String("");
    case F_SAVE: return "";
  }
  return pf.text[f];
}
static bool plAppend(const char* path, const String& head, const String& body, const char* tail) {  // the tail is rewritten each time, so the file is always complete
  File f = SD.open(path);
  uint32_t at = f ? f.size() : 0, n = strlen(tail);
  if (at && n) {  // find where the old tail starts
    uint32_t from = at > 600 ? at - 600 : 0; char buf[601]; f.seek(from); int got = f.read((uint8_t*)buf, at - from); buf[std::max(0, got)] = 0;
    char *p = nullptr, *q = buf; while ((q = strstr(q, tail))) p = q++;
    if (!p) { f.close(); return false; }
    at = from + (p - buf);
  }
  if (f) f.close();
  bool fresh = at == 0;
  f = SD.open(path, fresh ? FILE_WRITE : "r+");
  if (!f) return false;
  String all = (fresh ? head : String("")) + body + tail;
  bool ok = f.seek(at) && f.print(all) == all.length();
  if (!ok && fresh) { f.close(); SD.remove(path); return false; }
  if (!ok) { uint32_t end = f.size(); f.seek(at); f.print(tail); while (f.position() < end && f.print("\n")) {} }  // card full: put the tail back and blank the rest
  f.close();
  return ok;
}
static bool pfSave() {
  if (!mountSd()) { plSay("No SD card. NOT saved"); return false; }
  if (!SD.exists("/prospect")) SD.mkdir("/prospect");
  int id = prefs.getInt("findno", 0) + 1; char b[96]; String row = String(id) + "," + csvCell(pf.when);
  if (pf.fix) snprintf(b, sizeof b, ",%.6f,%.6f,%.1f,%.1f,", pf.lat, pf.lon, pf.alt, pf.hdop); else snprintf(b, sizeof b, ",,,,,");
  row += b; row += csvCell(KINDS[pf.kind]);
  row += "," + csvCell(pf.text[F_NAME]) + "," + csvCell(pf.text[F_MIN]) + "," + csvCell(pf.vin ? VINS[pf.vin] : "") + "," + csvCell(hardStr(pf.hard));
  for (int f : {F_UV, F_RAD, F_DIP, F_DIR, F_DEPTH, F_NOTE}) row += "," + csvCell(pf.text[f]);
  row += "," + csvCell(pf.voice) + "\n";
  if (!plAppend(PL_CSV, String(PL_HEAD) + "\n", row, "")) { sdOk = false; plSay("SD error. NOT saved, try again"); return false; }
  prefs.putInt("findno", id);
  bool kml = true;
  if (pf.fix) {
    String nm = pf.text[F_NAME].length() ? pf.text[F_NAME] : String(KINDS[pf.kind]) + " " + String(id), d = String(KINDS[pf.kind]);
    if (pf.when.length()) d += "\nWhen: " + pf.when;
    for (int f = F_MIN; f <= F_NOTE; f++) { if ((f == F_VIN && !pf.vin) || (f == F_HARD && !pf.hard)) continue; String v = pfShow(f); if (v.length()) d += String("\n") + F_LABEL[f] + ": " + v; }
    if (pf.voice.length()) d += "\nVoice note: " + baseName(pf.voice);
    snprintf(b, sizeof b, "<Point><coordinates>%.6f,%.6f,%.1f</coordinates></Point></Placemark>\n", pf.lon, pf.lat, pf.alt);
    kml = plAppend(PL_KML, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<kml xmlns=\"http://www.opengis.net/kml/2.2\"><Document><name>Motherlode finds</name>\n", "<Placemark><name>" + htmlEsc(nm) + "</name><description>" + htmlEsc(d) + "</description>" + b, KML_TAIL);
  }
  pfOpen = false; pf = Find();
  plSay(!kml ? "Saved to CSV, but the map file failed" : "Saved as #" + String(id));
  return true;
}
static String pfKmlMark(const std::vector<String>& c) {  // one saved row as a map pin
  auto h = csvSplit(PL_HEAD); String nm = c[7].length() ? c[7] : c[6] + " " + c[0], d = c[6]; if (c[1].length()) d += "\nWhen: " + c[1];
  for (int i = 8; i < 18; i++) { String v = c[i]; v.trim(); if (v.length()) d += "\n" + h[i] + ": " + (i == 17 ? baseName(v) : v); }
  return "<Placemark><name>" + htmlEsc(nm) + "</name><description>" + htmlEsc(d) + "</description><Point><coordinates>" + c[3] + "," + c[2] + "," + (c[4].length() ? c[4] : String("0")) + "</coordinates></Point></Placemark>\n";
}
static bool plSwap(const char* tmp, const char* to) { SD.remove(to); return SD.rename(tmp, to); }
static void plHeal() { if (!SD.exists(PL_CSV) && SD.exists("/prospect/log.tmp")) SD.rename("/prospect/log.tmp", PL_CSV); }  // power went out mid-delete
// Rewrites the log without one find (at = where its line starts, -1 = none) or with one put back, then rebuilds the map file. The old log is only replaced once the new one is complete.
static bool plRewrite(int at, const String& extra, String& gone) {
  if (!mountSd()) return false; plHeal(); File in = SD.open(PL_CSV); if (!in) return false; File out = SD.open("/prospect/log.tmp", FILE_WRITE); if (!out) return false; bool ok = true, hit = false;
  auto put = [&](const String& s) { ok = ok && out.print(s + "\n") == s.length() + 1; };
  if (in.available()) put(in.readStringUntil('\n'));
  while (ok && in.available()) { int here = in.position(); String s = in.readStringUntil('\n'); if (!s.length()) continue; if (here == at) { gone = s; hit = true; continue; } if (extra.length() && !hit && s.toInt() > extra.toInt()) { put(extra); hit = true; } put(s); }
  if (extra.length() && !hit) put(extra); in.close(); out.close();
  if (!ok || (at >= 0 && !hit)) { SD.remove("/prospect/log.tmp"); return false; }
  if (at >= 0) { File k = SD.open("/prospect/deleted.csv", FILE_APPEND); String g = gone + "\n"; bool kept = k && k.print(g) == g.length(); if (k) k.close(); if (!kept) { SD.remove("/prospect/log.tmp"); return false; } }  // nothing is ever lost for good by accident
  if (!plSwap("/prospect/log.tmp", PL_CSV)) return false;
  in = SD.open(PL_CSV); out = SD.open("/prospect/kml.tmp", FILE_WRITE); if (!in || !out) return true; String t = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<kml xmlns=\"http://www.opengis.net/kml/2.2\"><Document><name>Motherlode finds</name>\n"; ok = out.print(t) == t.length(); in.readStringUntil('\n');
  while (ok && in.available()) { auto c = csvSplit(in.readStringUntil('\n')); if (c.size() < 18 || !c[2].length()) continue; t = pfKmlMark(c); ok = out.print(t) == t.length(); }
  ok = ok && out.print(KML_TAIL) == strlen(KML_TAIL); in.close(); out.close(); if (ok) plSwap("/prospect/kml.tmp", PL_KML); else SD.remove("/prospect/kml.tmp"); return true;
}
static String plGone;  // the last one deleted, until you leave the app
static void plLoad() {
  plRows.clear(); plSel = plTop = 0;
  if (!mountSd()) { plSay("No SD card"); return; }
  plHeal(); File f = SD.open(PL_CSV);
  if (!f) return;
  f.readStringUntil('\n');
  while (f.available()) {
    uint32_t at = f.position(); String s = f.readStringUntil('\n'); s.trim();
    if (!s.length()) continue;
    auto c = csvSplit(s); if (c.size() < 18) continue;
    plRows.push_back({c[0], fold(c[7].length() ? c[7] : c[6]), at});
    if (plRows.size() > 200) plRows.erase(plRows.begin());
  }
  std::reverse(plRows.begin(), plRows.end());  // newest first
}
static void plRead(int i) {
  plLines.clear(); plLine = 0;
  File f = SD.open(PL_CSV); if (!f || !f.seek(plRows[i].pos)) return;
  auto h = csvSplit(PL_HEAD), c = csvSplit(f.readStringUntil('\n'));
  for (size_t k = 1; k < h.size() && k < c.size(); k++) { c[k].trim(); if (c[k].length()) wrapText(plLines, h[k] + ": " + fold(c[k]), 39); }
  plMode = 2;
}
static void plEnter() { gpsStart(); plMsg = ""; plGone = ""; if (pfOpen) plMode = 1; else { plMode = 0; plLoad(); } }
static void plVoiceStop() { if (!recOn) return; recStop(); if (!recMsg.startsWith("Saved")) { pf.voice = ""; plSay(recMsg); } }
static void plLeave() { plVoiceStop(); if (recBuf) { free(recBuf); recBuf = nullptr; M5Cardputer.Speaker.begin(); } }
static void plVoice() {
  muStop();
  if (!recBuf) recBuf = (int16_t*)malloc(RB * RN * 2);
  if (!recBuf) { plSay("Out of memory"); return; }
  if (!mountSd()) { plSay("No SD card"); return; }
  if (!SD.exists("/prospect")) SD.mkdir("/prospect");
  int n = 1; char b[36]; do snprintf(b, sizeof b, "/prospect/voice_%03d.wav", n++); while (SD.exists(b) && n < 1000);
  recStart(b); if (recOn) pf.voice = b; else plSay(recMsg);
}
static bool plSlope(float& deg) {  // back of the Cardputer flat on the rock: angle between the rock face and level ground
  float s[3] = {0, 0, 0}; int n = 0;
  for (int i = 0; i < 20; i++) { float x, y, z; if (M5.Imu.getAccel(&x, &y, &z)) { s[0] += x; s[1] += y; s[2] += z; n++; } delay(15); }
  float m = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
  if (n < 10 || m < 0.5f * n) return false;
  deg = acosf(std::min(1.0f, fabsf(s[2]) / m)) * 57.2958f;
  return true;
}
// Only the line being typed scrolls. Anything else is cut at the END, so "20.3 m" can never read as "3 m".
static String pfFit(const String& v, bool typing) { const int n = bigText ? 21 : 28; if ((int)v.length() <= n) return v; return typing ? "<" + v.substring(v.length() - n + 1) : v.substring(0, n - 1) + ">"; }
static void plTick() {
  if (recOn) recPump();
  if (plMsg.length() && millis() - plMsgAt > 4000) { plMsg = ""; dirty = true; }
  static uint32_t last = 0;
  if (!dirty && millis() - last < 1000) return;
  dirty = false; last = millis();
  char b[48]; snprintf(b, sizeof b, gpsFix() ? "GPS ok  %d sats" : "no fix  %d sats", (int)gps.satellites.value());
  header(plMode == 2 || (plMode == 4 && plSel < (int)plRows.size()) ? ("Find #" + plRows[plSel].id).c_str() : plMode ? "New find" : "Prospector's log", 0xDD24, b);
  if (plMode == 0 || plMode == 4) {
    if (plRows.empty()) { cv.setTextColor(DIM); cv.drawString("No finds yet. Press n to log one.", 4, 40); }
    body();
    for (int r = 0; r < rowsFor(8, 12) && plTop + r < (int)plRows.size(); r++) { int i = plTop + r, y = TOP + 2 + r * lineH(12); if (i == plSel) cv.fillRect(0, y - 2, W, lineH(12), SEL); cv.setTextColor(DIM); cv.drawString("#" + plRows[i].id, 4, y - up()); cv.setTextColor(FG); cv.drawString(plRows[i].name.substring(0, 32), 40, y - up()); }
    footer(plGone.length() ? "n new  Enter read  d delete  u undo  `" : "n new   Enter read   d delete   ` back");
  } else if (plMode == 2) {
    cv.setTextColor(FG); body(); for (int r = 0; r < rowsFor(11, 10) && plLine + r < (int)plLines.size(); r++) cv.drawString(plLines[plLine + r], 2, TOP + r * lineH(10));
    footer(";/. scroll   d delete   ` back");
  } else {
    int rows = rowsFor(9, 12), top = constrain(pfField - rows / 2, 0, F_COUNT - rows);
    body();
    for (int r = 0; r < rows; r++) {
      int f = top + r, y = TOP + r * lineH(12); bool on = f == pfField;
      if (on) cv.fillRect(0, y - 1, W, lineH(12) - 1, f == F_SAVE ? 0x0480 : SEL);
      cv.setTextColor(f == F_SAVE ? GOOD : on ? ACC : DIM); cv.drawString(F_LABEL[f], 4, y + 1 - up() / 2);
      String v = pfShow(f); if (on && fIsText(f)) v += "_";
      cv.setTextColor(f == F_POS && !pf.fix ? BAD : f == F_VOICE && recOn ? BAD : FG); cv.drawString(pfFit(v, on && fIsText(f)), 68, y + 1 - up() / 2);
    }
    static const char* TIP[] = {"Enter = take position again", ", / change", "type it", "type it", ", / change", ", / change", "type it", "type it, like 350 cpm", "Lay it flat on the rock, then Enter", "compass direction it slopes down to", "type it", "type it", "Enter = record / stop", "Enter = save this find"};
    footer(TIP[pfField]);
  }
  cv.setFont(&fonts::Font0);
  if (plMode == 3) { cv.fillRect(0, 100, W, 35, BAD); cv.setTextColor(FG); cv.drawString("Throw away this find?", 4, 105); cv.drawString("y = yes   any other key = keep it", 4, 119); }
  else if (plMode == 4) { cv.fillRect(0, 100, W, 35, BAD); cv.setTextColor(FG); cv.drawString(("Delete #" + plRows[plSel].id + " " + plRows[plSel].name + "?").substring(0, 38), 4, 105); cv.drawString("y = yes   any other key = keep it", 4, 119); }
  else if (plMsg.length()) { cv.fillRect(0, H - 13, W, 13, PANEL); cv.setTextColor(ACC); cv.drawString(plMsg.substring(0, 39), 4, H - 10); }
  push();
}
static void plKey(const Key& k) {
  dirty = true; int nav = navCode(k);
  if (recOn) { plVoiceStop(); return; }
  if (plMode == 0) {
    if (k.ch == 'n') { pfNew(); return; }
    if (k.ch == 'd' && plSel < (int)plRows.size()) { plMode = 4; return; }
    if (k.ch == 'u' && plGone.length()) { String x; if (plRewrite(-1, plGone, x)) { plGone = ""; plLoad(); plSay("Put back"); } else plSay("SD error, not put back"); return; }
    if (nav == K_ESC) goHome();
    if (nav == K_UP) plSel = std::max(0, plSel - 1);
    if (nav == K_DOWN) plSel = std::max(0, std::min((int)plRows.size() - 1, plSel + 1));
    if (plSel < plTop) plTop = plSel;
    int last = rowsFor(8, 12) - 1;
    if (plSel > plTop + last) plTop = plSel - last;
    if (nav == K_ENTER && plSel < (int)plRows.size()) plRead(plSel);
    return;
  }
  if (plMode == 4) {
    plMode = 0; if (k.ch != 'y') return; int at = plSel, top = plTop; String id = plRows[plSel].id;
    if (!plRewrite(plRows[plSel].pos, "", plGone)) { plSay("SD error, NOT deleted"); return; }
    plLoad(); plSel = std::max(0, std::min(at, (int)plRows.size() - 1)); plTop = std::min(top, plSel); plSay("Deleted #" + id + ". u = undo"); return;
  }
  if (plMode == 2 && k.ch == 'd') { plMode = 4; return; }
  if (plMode == 2) { if (nav == K_ESC) plMode = 0; if (nav == K_UP) plLine = std::max(0, plLine - 1); if (nav == K_DOWN) plLine = std::max(0, std::min((int)plLines.size() - rowsFor(11, 10), plLine + 1)); return; }
  if (plMode == 3) { if (k.ch == 'y') { pfOpen = false; pf = Find(); plMode = 0; plLoad(); } else plMode = 1; return; }
  // the form: Fn+arrows always move; plain ; and . move too, unless you're typing
  bool text = fIsText(pfField); int c = text ? k.code : nav;
  if (c == K_ESC) { plMode = 3; return; }
  if (c == K_UP) { pfField = (pfField + F_COUNT - 1) % F_COUNT; return; }
  if (c == K_DOWN || k.code == K_TAB) { pfField = (pfField + 1) % F_COUNT; return; }
  if (text) {
    String& t = pf.text[pfField];
    if (k.code == K_BKSP) { if (t.length()) t.remove(t.length() - 1); }
    else if (k.code == K_ENTER) pfField++;
    else if (k.ch && !k.ctrl && t.length() < (pfField == F_NOTE ? 300u : 60u)) t += k.ch;
    return;
  }
  int d = c == K_RIGHT ? 1 : c == K_LEFT ? -1 : 0;
  if (pfField == F_KIND) { pf.kind = (pf.kind + d + KIND_N) % KIND_N; if (c == K_ENTER) pfField++; }
  else if (pfField == F_VIN) { pf.vin = (pf.vin + d + 4) % 4; if (c == K_ENTER) pfField++; }
  else if (pfField == F_HARD) { pf.hard = d > 0 && !pf.hard ? 2 : d < 0 && pf.hard == 2 ? 0 : constrain(pf.hard + d, 0, 20); if (c == K_ENTER) pfField++; }
  else if (c == K_BKSP && pfField == F_DIP) pf.text[F_DIP] = "";
  else if (c == K_ENTER) {
    if (pfField == F_POS) { pfFix(); plSay(pf.fix ? "Position taken" : "No fix yet. Open sky helps"); }
    if (pfField == F_DIP) { float g; if (plSlope(g)) { pf.text[F_DIP] = String((int)lroundf(g)); plSay("Slope measured"); } else plSay("Motion sensor didn't answer"); }
    if (pfField == F_VOICE) plVoice();
    if (pfField == F_SAVE && pfSave()) { plMode = 0; String m = plMsg; plLoad(); plSay(m); }
  }
}

// ================= Shaft depth: drop a rock, listen for it =================
enum { D_READY, D_HOLD, D_FALL, D_DONE };
static const int DN = 512, DBUF = 3, DBIN = 64;  // 32 ms buffers, 4 ms levels
static int dpState = D_READY, dpRock = 1, dpSens = 5, dpPick = 0, dpRel = 0;
static int16_t* dpBuf = nullptr; static int16_t dpPrev = 0;
static uint32_t dpQ = 0, dpW = 0, dpAt = 0, dpDrop = 0; static bool dpMic = false;
static std::vector<uint16_t> dpEnv; static std::vector<depth::Hit> dpHits; static std::vector<float> dpPast; static String dpMsg;
static void dpMicOff() { if (dpMic) { while (M5Cardputer.Mic.isRecording()) delay(1); M5Cardputer.Mic.end(); dpMic = false; } }
static void dpEnter() {
  muStop(); dpState = D_READY; dpMsg = ""; dpPast.clear(); dpRock = constrain(prefs.getInt("rock", 1), 0, 2);
  if (!dpBuf) dpBuf = (int16_t*)malloc(DN * DBUF * 2);
  M5Cardputer.Speaker.end();
}
static void dpLeave() { dpMicOff(); free(dpBuf); dpBuf = nullptr; std::vector<uint16_t>().swap(dpEnv); M5Cardputer.Speaker.begin(); }
static bool dpHeld() { for (auto& p : M5Cardputer.Keyboard.keyList()) if (p.x == 13 && p.y == 3) return true; return false; }
static void dpPump() {
  while (dpQ - dpW < DBUF && M5Cardputer.Mic.isRecording() < 2 && M5Cardputer.Mic.record(dpBuf + dpQ % DBUF * DN, DN, 16000)) dpQ++;
  uint32_t done = dpQ - std::min<uint32_t>(dpQ, M5Cardputer.Mic.isRecording());
  while (dpW < done) {
    int16_t* p = dpBuf + dpW % DBUF * DN;
    for (int i = 0; i < DN; i += DBIN) {
      int pk = 0; for (int j = i; j < i + DBIN; j++) { pk = std::max(pk, abs(p[j] - dpPrev)); dpPrev = p[j]; }  // difference = less wind rumble
      dpEnv.push_back(std::min(pk, 65535));
    }
    dpW++; dpAt = millis();
  }
  if (dpState == D_HOLD && dpEnv.size() > 1000) dpEnv.erase(dpEnv.begin(), dpEnv.begin() + 500);  // while waiting, keep the last few seconds
}
static float dpScale = 1;  // real seconds per second of sound: corrects the mic's clock and any gaps
static float dpSecs(int i) { return (dpHits[i].bin - dpRel) * depth::BINS * dpScale; }
static float dpMetres(int i) { return depth::fromTime(dpSecs(i), depth::ROCKS[dpRock].vt); }
static void dpFinish() {
  int n = (int)dpEnv.size() - dpRel; dpScale = n > 100 ? constrain((dpAt - dpDrop) / 1000.0f / (n * depth::BINS), 0.9f, 1.15f) : 1.0f;
  dpMicOff(); dpHits = depth::hits(dpEnv, dpRel, dpSens); dpPick = 0; dpState = D_DONE; dpMsg = ""; dirty = true; }
static void dpTick() {
  bool held = dpHeld();
  if (dpState == D_HOLD && !held) {  // key came up = rock let go
    dpRel = dpEnv.size() + std::min<uint32_t>(DN * 2, (millis() - dpAt) * 16) / DBIN;
    if (dpEnv.size() < 300) { dpMicOff(); dpState = D_READY; dpMsg = "Hold it 2 seconds first"; }
    else { dpState = D_FALL; dpDrop = millis(); }
    dirty = true;
  }
  if (dpMic) dpPump();
  if (dpState == D_FALL) {
    uint32_t el = millis() - dpDrop; static uint32_t look = 0;
    if (el > 12000) dpFinish();
    else if (el > 1000 && millis() - look > 250) { look = millis(); auto h = depth::hits(dpEnv, dpRel, dpSens); if (!h.empty() && ((int)dpEnv.size() - h.back().bin) * depth::BINS > 2.0f) dpFinish(); }
  }
  static uint32_t last = 0;
  if (!dirty && !(dpState == D_HOLD || dpState == D_FALL)) return;
  if (!dirty && millis() - last < 200) return;
  dirty = false; last = millis(); char b[48];
  snprintf(b, sizeof b, "rock: %s", depth::ROCKS[dpRock].name); header("Shaft depth", 0x9CD3, b); cv.setTextColor(FG);
  if (dpState == D_READY) {
    cv.setTextColor(BAD); cv.drawString("Stay back from the edge. Make sure", 4, 18); cv.drawString("nobody is down there.", 4, 28);
    cv.setTextColor(FG); cv.drawString("1. Hold the rock out in one hand", 4, 44); cv.drawString("2. Hold SPACE with the other, 2 sec", 4, 56); cv.drawString("3. Let go of both at the same time", 4, 68); cv.drawString("4. Keep quiet until it lands", 4, 80);
    cv.setTextColor(ACC); if (dpMsg.length()) cv.drawString(dpMsg, 4, 98);
    footer("r rock size   ` back");
  } else if (dpState == D_HOLD) {
    bool ok = dpEnv.size() >= 300; cv.setTextDatum(middle_center); cv.setFont(&fonts::Font4); cv.setTextColor(ok ? GOOD : ACC); cv.drawString(ok ? "DROP IT" : "Wait...", W / 2, 56); cv.setFont(&fonts::Font0); cv.setTextColor(FG); cv.drawString("let go of SPACE and the rock together", W / 2, 86); cv.setTextDatum(top_left);
  } else if (dpState == D_FALL) {
    cv.setTextDatum(middle_center); cv.setFont(&fonts::Font4); cv.setTextColor(ACC); cv.drawString("Listening", W / 2, 50); cv.setFont(&fonts::Font0); cv.setTextColor(FG); snprintf(b, sizeof b, "%.1f s", (millis() - dpDrop) / 1000.0f); cv.drawString(b, W / 2, 76); cv.setTextDatum(top_left); footer("Enter = stop now");
  } else {
    int n = (int)dpEnv.size() - dpRel, top = 1; for (int i = dpRel + (int)(depth::BLANK / depth::BINS); i < (int)dpEnv.size(); i++) top = std::max<int>(top, dpEnv[i]);
    for (int x = 0; x < W && n > 0; x++) { int a = dpRel + (int64_t)x * n / W, e = std::max(a + 1, dpRel + (int)((int64_t)(x + 1) * n / W)), m = 0; for (int i = a; i < e && i < (int)dpEnv.size(); i++) m = std::max<int>(m, dpEnv[i]); int h = std::min(30.0f, sqrtf(m / (float)top) * 30); cv.drawFastVLine(x, 92 - h, h + 1, 0x3C8B); }
    if (dpHits.empty()) { cv.setFont(&fonts::Font4); cv.setTextColor(ACC); cv.drawString("Didn't hear it", 4, 20); cv.setFont(&fonts::Font0); cv.setTextColor(FG); cv.drawString("; = more sensitive, or a bigger rock", 4, 46); }
    else {
      float m = dpMetres(dpPick), e = depth::fromTime(dpSecs(dpPick) + 0.1f, depth::ROCKS[dpRock].vt) - m;
      for (size_t i = 0; i < dpHits.size(); i++) { int x = (int64_t)(dpHits[i].bin - dpRel) * W / std::max(1, n); cv.drawFastVLine(x, 60, 34, (int)i == dpPick ? ACC : DIM); }
      cv.setFont(&fonts::Font4); cv.setTextColor(GOOD); snprintf(b, sizeof b, "%.1f m", m); cv.drawString(b, 4, 18);
      cv.setFont(&fonts::Font0); cv.setTextColor(FG); snprintf(b, sizeof b, "give or take %.1f m", e); cv.drawString(b, 112, 19); snprintf(b, sizeof b, "%.0f ft   %.2f s", m * 3.28084f, dpSecs(dpPick)); cv.drawString(b, 112, 31);
      cv.setTextColor(DIM); snprintf(b, sizeof b, "sound %d of %d", dpPick + 1, (int)dpHits.size()); cv.drawString(b, 4, 46);
      if (dpHits.size() > 1) { cv.setTextColor(ACC); cv.drawString("hit a wall? drop again", 100, 46); }
    }
    cv.setTextColor(DIM);
    if (dpPast.size()) { String s = "Kept:"; for (float v : dpPast) { snprintf(b, sizeof b, " %.1f", v); s += b; } cv.drawString(s.substring(0, 39), 4, 98); }
    cv.drawString(", / pick sound   ; . sensitivity", 4, 110);
    footer("k keep  l log it  Enter again  ` back");
  }
  push();
}
static void dpKey(const Key& k) {
  int nav = navCode(k);
  if (dpState == D_HOLD) return;
  dirty = true;
  if (dpState == D_FALL) { if (nav == K_ENTER) dpFinish(); else if (nav == K_ESC) goHome(); return; }
  if (nav == K_ESC) { goHome(); return; }
  if (k.ch == 'r') { dpRock = (dpRock + 1) % 3; prefs.putInt("rock", dpRock); return; }
  if (k.ch == ' ') {
    if (!dpBuf || !M5Cardputer.Mic.begin()) { dpMsg = "Mic didn't start"; dpState = D_READY; return; }
    dpMic = true; dpEnv.clear(); dpEnv.reserve(4200); dpQ = dpW = 0; dpPrev = 0; dpAt = millis(); dpState = D_HOLD; dpMsg = "";
    return;
  }
  if (dpState != D_DONE) return;
  if (nav == K_ENTER) dpState = D_READY;
  else if (nav == K_LEFT) dpPick = std::max(0, dpPick - 1);
  else if (nav == K_RIGHT) dpPick = std::max(0, std::min((int)dpHits.size() - 1, dpPick + 1));
  else if (nav == K_UP || nav == K_DOWN) { dpSens = constrain(dpSens + (nav == K_UP ? 1 : -1), 1, 9); dpHits = depth::hits(dpEnv, dpRel, dpSens); dpPick = 0; }
  else if (k.ch == 'k' && dpHits.size()) { dpPast.push_back(dpMetres(dpPick)); if (dpPast.size() > 6) dpPast.erase(dpPast.begin()); dpState = D_READY; dpMsg = "Kept. Drop another to compare"; }
  else if (k.ch == 'l' && dpHits.size()) {
    if (pfOpen) { dpState = D_READY; dpMsg = "Finish your open find in Prospect first"; return; }
    float m = 0; std::vector<float> v = dpPast; v.push_back(dpMetres(dpPick)); for (float x : v) m += x; m /= v.size();
    char b[60]; snprintf(b, sizeof b, "%.1f m (%d rock %s)", m, (int)v.size(), v.size() > 1 ? "drops" : "drop");
    gpsStart(); pfNew(); pf.kind = KIND_SHAFT; pf.text[F_DEPTH] = b; pfField = F_NAME;
    openByName(plEnter);
  }
}
