// Cave survey: /caves/cave_NNN.csv, plus a .kml if the entrance had a GPS fix. x writes .svx (Survex) and .th (Therion) too.
#pragma once
#include "cave.h"
static std::vector<cave::Shot> cvShots; static std::vector<String> cvNotes; static std::vector<cave::Pt> cvPts{{0, 0, 0}};
static std::vector<cave::Loop> cvLoops; static bool cvShort = true, cvHelp = false;
static int cvNo = 0, cvPage = 0, cvAt = 0, cvScroll = 0, cvMode = 0, cvField = 0;  // page 0 map, 1 way out, 2 shots; mode 0 view, 1 shot form, 2 confirm new, 3 confirm undo, 4 trip time
static bool cvFix = false, cvLoaded = false, cvTrue = false, cvTurn = false; static double cvLat = 0, cvLon = 0;
static String cvT[4], cvMsg, cvDraft; static int cvFrom = 0, cvTo = -1;  // cvTo -1 = a new station
 static bool cvUp = false;  // cvT: 0 distance 1 bearing 2 slope 3 note
static float cvMag = 0;  // compass error this survey was made with
static int cvReal(int st) { return cave::real(cvShots, st); }
static float cvDecl() { return cvTrue ? 0 : cvMag; }
static float cvMagNow() { return declination == DECL_UNSET ? 0 : declination; }
static String cvFile(const char* ext) { char b[32]; snprintf(b, sizeof b, "/caves/cave_%03d.%s", cvNo, ext); return b; }
static void cvSolve() { cvPts = cave::solve(cvShots, cvDecl(), &cvLoops); }
static bool cvWrite(const String& path, const String& body) {  // write a new copy first, then swap, so a failure can't eat the survey
  String tmp = path + ".new"; File f = SD.open(tmp.c_str(), FILE_WRITE); if (!f) return false;
  bool ok = f.print(body) == body.length(); f.close();
  if (!ok) { SD.remove(tmp.c_str()); return false; }
  if (SD.exists(path.c_str()) && !SD.remove(path.c_str())) return false;
  return SD.rename(tmp.c_str(), path.c_str());
}
static bool cvSave() {
  if (!mountSd()) return false;
  if (!SD.exists("/caves")) SD.mkdir("/caves");
  char b[160]; String o = "# entrance,"; if (cvFix) { snprintf(b, sizeof b, "%.6f,%.6f", cvLat, cvLon); o += b; }
  o += String("\n# compass,") + (cvTrue ? "true" : "magnetic") + "," + String((int)cvMag) + "\nfrom,to,distance_m,bearing,slope,east_m,north_m,up_m,note\n";
  for (size_t i = 0; i < cvShots.size(); i++) { auto& s = cvShots[i]; auto& p = cvPts[i + 1]; snprintf(b, sizeof b, "%d,%d,%.2f,%.1f,%.1f,%.2f,%.2f,%.2f,", s.from, cvReal(i + 1), s.dist, s.bearing, s.slope, p.x, p.y, p.z); o += b; o += csvCell(cvNotes[i]) + "\n"; }
  if (!cvWrite(cvFile("csv"), o)) { sdOk = false; return false; }
  prefs.putInt("caveno", cvNo);
  if (!cvFix) return true;
  auto at = [&](const cave::Pt& p) { snprintf(b, sizeof b, "%.7f,%.7f,0 ", cvLon + p.x / (111320.0 * cos(cvLat * 0.0174533)), cvLat + p.y / 111320.0); return String(b); };
  o = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<kml xmlns=\"http://www.opengis.net/kml/2.2\"><Document><name>Motherlode cave survey</name>\n<Placemark><name>Entrance</name><Point><coordinates>" + at(cvPts[0]) + "</coordinates></Point></Placemark>\n<Placemark><name>Passages</name><MultiGeometry>";
  for (size_t i = 0; i < cvShots.size(); i++) o += "<LineString><coordinates>" + at(cvPts[cvReal(cvShots[i].from)]) + at(cvPts[i + 1]) + "</coordinates></LineString>";
  o += "</MultiGeometry></Placemark>\n";
  for (size_t i = 0; i < cvShots.size(); i++) if (cvNotes[i].length()) { String c = at(cvPts[i + 1]); snprintf(b, sizeof b, "%.1f m from entrance level", cvPts[i + 1].z); o += "<Placemark><name>" + htmlEsc(cvNotes[i]) + "</name><description>" + b + "</description><Point><coordinates>" + c + "</coordinates></Point></Placemark>\n"; }
  return cvWrite(cvFile("kml"), o + "</Document></kml>\n");
}
// The raw shots, for desktop caving software. It does its own loop closing.
static bool cvExport() {
  if (!mountSd()) return false;
  char b[120], nm[16]; snprintf(nm, sizeof nm, "cave_%03d", cvNo); float dec = cvDecl();
  String v = String("; Motherlode cave survey. Station 0 is the entrance. Metres and degrees.\n"), t = String("encoding utf-8\nsurvey ") + nm + " -title \"" + nm + "\"\n  centreline\n";
  if (cvFix) { v += "*cs long-lat\n"; int z = (int)floor((cvLon + 180) / 6) + 1; snprintf(b, sizeof b, "*cs out UTM%d%c\n", z, cvLat < 0 ? 'S' : 'N'); v += b; }
  v += String("*begin ") + nm + "\n*title \"" + nm + "\"\n*entrance 0\n";
  if (cvFix) { snprintf(b, sizeof b, "*fix 0 %.6f %.6f 0  ; height not known\n", cvLon, cvLat); v += b; snprintf(b, sizeof b, "    cs long-lat\n    fix 0 %.6f %.6f 0\n", cvLon, cvLat); t += b; }
  snprintf(b, sizeof b, "*declination %.0f degrees\n*data normal from to tape compass clino\n", dec); v += b;
  snprintf(b, sizeof b, "    declination %.0f degrees\n    station 0 \"entrance\" entrance\n    data normal from to tape compass clino\n", dec); t += b;
  for (size_t i = 0; i < cvShots.size(); i++) { auto& s = cvShots[i]; snprintf(b, sizeof b, "%d %d %.2f %.1f %.1f", cvReal(s.from), cvReal(i + 1), s.dist, s.bearing, s.slope); String n = cvNotes[i]; n.replace("\"", "'"); v += String(b) + (n.length() ? "  ; " + n : String("")) + "\n"; t += String("    ") + b + (n.length() ? "  # " + n : String("")) + "\n"; }
  v += String("*end ") + nm + "\n"; t += "  endcentreline\nendsurvey\n";
  return cvWrite(cvFile("svx"), v) && cvWrite(cvFile("th"), t);
}
static String cvLoopSay(const cave::Loop& l) { char b[48]; snprintf(b, sizeof b, "Loop %.0f m: off by %.1f m (%.1f%%)", l.len, l.off, l.len > 0 ? 100 * l.off / l.len : 0); return b; }
static String cvShotName(int i) { return String(cvReal(cvShots[i].from)) + ">" + String(cvReal(i + 1)); }
static void cvLoad() {
  cvShots.clear(); cvNotes.clear(); cvFix = false; cvMag = cvMagNow(); cvNo = prefs.getInt("caveno", 0);
  if (cvNo && mountSd()) {
    File f = SD.open(cvFile("csv").c_str());
    if (!f && SD.exists((cvFile("csv") + ".new").c_str())) { SD.rename((cvFile("csv") + ".new").c_str(), cvFile("csv").c_str()); f = SD.open(cvFile("csv").c_str()); }  // power died mid-swap
    while (f && f.available()) {
      String l = f.readStringUntil('\n'); l.trim(); auto c = csvSplit(l);
      if (c[0] == "# entrance" && c.size() > 2) { cvFix = true; cvLat = atof(c[1].c_str()); cvLon = atof(c[2].c_str()); }
      else if (c[0] == "# compass" && c.size() > 1) { cvTrue = c[1] == "true"; if (c.size() > 2) cvMag = c[2].toInt(); }
      else if (c.size() >= 9 && isdigit((uint8_t)l[0])) { int from = c[0].toInt(), to = c[1].toInt(), n = cvShots.size(); if (from > n) break; cvShots.push_back({from, (float)atof(c[2].c_str()), (float)atof(c[3].c_str()), (float)atof(c[4].c_str()), to >= 0 && to <= n && to != from ? to + 1 : 0}); cvNotes.push_back(c[8]); }
    }
  }
  cvSolve(); cvAt = cvReal(cvShots.size()); cvLoaded = true;
}
static void cvEnter() { gpsStart(); if (!cvLoaded || (cvNo && cvShots.empty())) cvLoad(); if (!cvMode) cvMsg = ""; }
static void cvNew() { cvShots.clear(); cvNotes.clear(); cvSolve(); cvAt = 0; cvNo = prefs.getInt("caveno", 0) + 1; cvTrue = false; cvMag = cvMagNow(); cvFix = gpsFix(); if (cvFix) { cvLat = gps.location.lat(); cvLon = gps.location.lng(); } cvMsg = cvFix ? "Entrance position taken" : "No GPS: map won't be placed"; }
static bool cvNum(const String& s, float& v) { calc::Val a; std::string x, y; if (!s.length() || !calc::run(s.c_str(), a, x, y) || a.dim > 1) return false; v = a.dim ? a.v * 0.0254 : a.v; return true; }
static const char* CV_L[] = {"From station", "To station", "Distance", "Bearing", "Slope", "Going", "Note", "SAVE"};
enum { CV_FROM, CV_TO, CV_DIST, CV_BEAR, CV_SLOPE, CV_GO, CV_NOTE, CV_SAVE, CV_N };
static String& cvText(int f) { return cvT[f == CV_NOTE ? 3 : f - CV_DIST]; }
static bool cvIsText(int f) { return f == CV_DIST || f == CV_BEAR || f == CV_SLOPE || f == CV_NOTE; }
static void cvForm() { cvMode = 1; cvField = CV_DIST; cvFrom = cvAt; cvTo = -1; for (auto& t : cvT) t = ""; cvUp = false; cvMsg = ""; }
static void cvAdd() {
  float d, b, s = 0;
  if (cvShots.size() >= 300) { cvMsg = "Survey is full. n = new one"; return; }
  if (!cvNum(cvT[0], d) || d <= 0 || d > 500) { cvMsg = "Distance? like 12.5 or 41'"; cvField = CV_DIST; return; }
  if (!cvNum(cvT[1], b) || b < 0 || b > 360) { cvMsg = "Bearing? 0 to 360"; cvField = CV_BEAR; return; }
  if (cvT[2].length() && (!cvNum(cvT[2], s) || s < 0 || s > 90)) { cvMsg = "Slope? 0 to 90"; cvField = CV_SLOPE; return; }
  if (cvTo >= 0 && cvTo == cvFrom) { cvMsg = "To and From are the same"; cvField = CV_TO; return; }
  if (cvTo >= 0 && cvLoops.size() >= 40) { cvMsg = "That's the most loops it can hold"; return; }
  int was = cvAt;
  cvShots.push_back({cvFrom, d, b, cvUp ? s : -s, cvTo + 1}); cvNotes.push_back(cvT[3]); cvSolve(); cvAt = cvReal(cvShots.size());
  if (cvSave()) { cvMode = 0; if (cvTo >= 0) { cvPage = 3; cvScroll = std::max(0, (int)cvLoops.size() - 2); cvMsg = "Loop closed"; } else cvMsg = "Station " + String(cvAt) + " saved"; }
  else { cvShots.pop_back(); cvNotes.pop_back(); cvSolve(); cvAt = was; cvMsg = "NOT saved. Check the SD card"; }
}
static void cvTick() {
  static uint32_t last = 0; if (cvTurn && !tmOn) { dirty = dirty || millis() - last > 500; }
  if (!dirty && millis() - last < 1000) return;
  dirty = false; last = millis(); char b[56];
  if (cvTurn && tmOn) { uint32_t l = (tmEnd - millis()) / 60000; snprintf(b, sizeof b, "turn in %lu min", (unsigned long)l + 1); } else if (cvTurn) snprintf(b, sizeof b, "TURN AROUND"); else snprintf(b, sizeof b, "%d%%", (int)M5Cardputer.Power.getBatteryLevel());
  header(cvMode == 1 ? "New shot" : cvPage == 0 ? "Cave map" : cvPage == 1 ? "Way out" : cvPage == 2 ? "Cave shots" : "Loops", 0xA534, b);
  if (cvTurn && !tmOn && !cvMode) { cv.fillRect(150, 0, 90, 12, BAD); cv.setTextColor(FG); cv.drawString("TURN AROUND", 158, 2); }
  float len = 0; for (auto& s : cvShots) len += s.dist;
  if (cvMode == 1) {
    auto place = [&](int st) { return String(st) + (st ? "  " + cvNotes[st - 1].substring(0, 16) : String("  entrance")); };
    for (int f = 0; f < CV_N; f++) {
      int y = 16 + f * 12; bool on = f == cvField; if (on) cv.fillRect(0, y - 2, W, 12, f == CV_SAVE ? 0x0480 : SEL);
      cv.setTextColor(f == CV_SAVE ? GOOD : on ? ACC : DIM); cv.drawString(CV_L[f], 4, y); String v = f == CV_FROM ? place(cvFrom) : f == CV_TO ? (cvTo < 0 ? String("new") : place(cvTo)) : f == CV_GO ? String(cvUp ? "up" : "down") : f == CV_SAVE ? String("") : cvText(f);
      if (on && cvIsText(f)) v += "_"; cv.setTextColor(FG); cv.drawString((int)v.length() <= 24 ? v : on ? "<" + v.substring(v.length() - 23) : v.substring(0, 23) + ">", 92, y);
    }
    static const char* TIP[] = {", / where the shot starts", ", / back at an old station? pick it", "metres, or feet like 41' 6\"", "compass degrees to the next station", "point long edge there, then Enter", ", / up or down", "like: big room, pool, tight squeeze", "Enter = save"};
    cv.setTextColor(cvMsg.length() ? BAD : DIM); cv.drawString((cvMsg.length() ? cvMsg : String(TIP[cvField])).substring(0, 39), 4, 114); footer("Fn+up/down move   Fn+esc cancel");
  } else if (cvPage == 0) {
    float x0 = 0, x1 = 0, y0 = 0, y1 = 0; for (auto& p : cvPts) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
    float sc = std::min(140 / std::max(5.0f, x1 - x0), 90 / std::max(5.0f, y1 - y0)), mx = (x0 + x1) / 2, my = (y0 + y1) / 2; auto X = [&](const cave::Pt& p) { return (int)(76 + (p.x - mx) * sc); }; auto Y = [&](const cave::Pt& p) { return (int)(66 - (p.y - my) * sc); };
    for (size_t i = 0; i < cvShots.size(); i++) { auto &a = cvPts[cvReal(cvShots[i].from)], &e = cvPts[i + 1]; cv.drawLine(X(a), Y(a), X(e), Y(e), cvShots[i].tie ? GOOD : 0x9CD3); }
    for (size_t i = 1; i < cvPts.size(); i++) if (!cvShots[i - 1].tie) cv.fillCircle(X(cvPts[i]), Y(cvPts[i]), cvNotes[i - 1].length() ? 2 : 1, cvNotes[i - 1].length() ? 0x07FF : FG);
    cv.fillTriangle(X(cvPts[0]) - 4, Y(cvPts[0]) + 3, X(cvPts[0]) + 4, Y(cvPts[0]) + 3, X(cvPts[0]), Y(cvPts[0]) - 5, GOOD); cv.drawCircle(X(cvPts[cvAt]), Y(cvPts[cvAt]), 5, ACC);
    const cave::Pt& p = cvPts[cvAt]; int y = 18; auto line = [&](const char* k, const char* v) { cv.setTextColor(DIM); cv.drawString(k, 156, y); cv.setTextColor(FG); cv.drawString(v, 156, y + 9); y += 23; };
    snprintf(b, sizeof b, "%d of %d", cvAt, (int)cvShots.size()); line("At station", b); snprintf(b, sizeof b, "%.1f m %s", fabsf(p.z), p.z > 0.05f ? "up" : "down"); line("From entrance", b);
    snprintf(b, sizeof b, "%.0f m", len); line("Surveyed", b); float bar = 40 / sc; snprintf(b, sizeof b, "%.0f m", bar); cv.drawFastHLine(156, 106, 40, FG); cv.setTextColor(DIM); cv.drawString(b, 200, 102); cv.drawString("N up", 4, 16);
    if (cvShots.empty()) { cv.fillRect(0, 26, 150, 66, BG); cv.setTextColor(FG); cv.drawString("At the entrance, press n", 4, 34); cv.drawString("then a for each stretch.", 4, 46); cv.setTextColor(DIM); cv.drawString("t = turn-around alarm", 4, 60); cv.setTextColor(BAD); cv.drawString("Bad air gives no sign.", 4, 76); cv.drawString("Carry a real gas meter.", 4, 86); }
  } else if (cvPage == 1) {
    auto w = cave::wayOut(cvShots, cvAt, cvShort); if (cvLoops.size() && !cvMsg.length()) { float m = 0; for (auto& k : w) m += k.dist; snprintf(b, sizeof b, "%s, %.0f m  (r = other)", cvShort ? "Shortest" : "As you surveyed it", m); cv.setTextColor(DIM); cv.drawString(b, 4, 113); } if (w.empty()) { cv.setTextColor(GOOD); cv.drawString("You're at the entrance.", 4, 40); }
    int rows = rowsFor(8, 12), h = lineH(12); cvScroll = constrain(cvScroll, 0, std::max(0, (int)w.size() - rows)); body();
    for (int r = 0; r < rows && cvScroll + r < (int)w.size(); r++) { auto& s = w[cvScroll + r]; snprintf(b, sizeof b, "%5.1f m  at %03.0f  %2.0f %s", s.dist, s.bearing, fabsf(s.slope), s.slope > 0.5f ? "up  " : s.slope < -0.5f ? "down" : "flat"); cv.setTextColor(r ? FG : ACC); cv.drawString(b, 4, 18 + r * h - up()); int x = std::max(170, 14 + (int)cv.textWidth(b)); cv.setTextColor(DIM); cv.drawString(fitPx(s.from ? "> " + String(s.from) + " " + cvNotes[s.from - 1] : String("> OUT"), W - 4 - x), x, 18 + r * h - up()); }
  } else if (cvPage == 3) {
    cv.setTextColor(DIM); if (cvLoops.empty()) { cv.drawString("No loops yet.", 4, 24); cv.drawString("When a passage comes back to a station", 4, 40); cv.drawString("you know, add that last shot and set", 4, 51); cv.drawString("To station to its number. You'll see how", 4, 62); cv.drawString("far off the survey is.", 4, 73); }
    cvScroll = constrain(cvScroll, 0, std::max(0, (int)cvLoops.size() - 1));
    for (int r = 0; r < 3 && cvScroll + r < (int)cvLoops.size(); r++) {
      auto& l = cvLoops[cvScroll + r]; float pc = l.len > 0 ? 100 * l.off / l.len : 0; int y = 18 + r * 31;
      cv.setTextColor(pc < 2 ? GOOD : pc < 5 ? ACC : BAD); cv.drawString(cvLoopSay(l), 4, y); cv.setTextColor(DIM); snprintf(b, sizeof b, "closed by %s. %s", cvShotName(l.shot).c_str(), pc < 2 ? "Good" : pc < 5 ? "Fair" : "Something's wrong"); cv.drawString(b, 4, y + 10);
      if (l.suspect >= 0) { cv.setTextColor(FG); cv.drawString(("Check " + cvShotName(l.suspect) + (l.other >= 0 ? " or " + cvShotName(l.other) : String("")) + ": " + l.why).substring(0, 39), 4, y + 20); }
      else if (pc >= 5) { cv.setTextColor(FG); cv.drawString("Measure these shots again", 4, y + 20); }
    }
  } else { body(); for (int r = 0; r < rowsFor(8, 12); r++) { int i = (int)cvShots.size() - 1 - cvScroll - r; if (i < 0) break; auto& s = cvShots[i]; snprintf(b, sizeof b, "%s %.1fm %03.0f %+.0f ", cvShotName(i).c_str(), s.dist, s.bearing, s.slope + 0.0f); cv.setTextColor(FG); cv.drawString(fitPx(b + cvNotes[i], W - 6), 4, 18 + r * lineH(12) - up()); } }
  cv.setFont(&fonts::Font0);
  if (cvMode == 2 || cvMode == 3) { cv.fillRect(0, 100, W, 35, BAD); cv.setTextColor(FG); cv.drawString(cvMode == 2 ? "Start a new cave? This one stays on SD." : "Remove the last shot?", 4, 105); cv.drawString("y = yes   any other key = no", 4, 119); }
  else if (cvMode == 4) { cv.fillRect(0, 84, W, 37, PANEL); cv.setTextColor(FG); cv.drawString("Minutes your light and time allow?", 4, 88); cv.setTextColor(DIM); cv.drawString("It beeps at one third: time to turn.", 4, 100); inputBar(cvDraft); }
  else if (cvHelp) { cv.fillRect(0, 14, W, 108, PANEL); static const char* H1[] = {"a  add a shot", "n  new cave", "u  undo the last shot", "t  turn-around alarm", "x  export for Survex and Therion", "c  compass is magnetic / true", "r  way out: shortest / as surveyed", ", /  step through stations", "Tab  map, way out, shots, loops"}; cv.setTextColor(FG); for (int i = 0; i < 9; i++) cv.drawString(H1[i], 8, 18 + i * 11); footer("Any key closes this"); }
  else if (!cvMode) { if (!cvMsg.length() && !cvTrue && declination == DECL_UNSET && cvPage == 0) { cv.setTextColor(ACC); cv.drawString("Set compass error in Settings", 4, 113); } if (cvMsg.length()) { cv.setTextColor(ACC); cv.drawString(cvMsg, 4, 113); } footer("a add   u undo   Tab page   h help   `"); }
  push();
}
static int cvStep(int at, int d) { int i = at + d; while (i > 0 && i <= (int)cvShots.size() && cvShots[i - 1].tie) i += d; return i < 0 || i > (int)cvShots.size() ? at : i; }  // the next real station
static void cvKey(const Key& k) {
  dirty = true; int nav = navCode(k);
  if (cvMode == 2 || cvMode == 3) {
    int m = cvMode; cvMode = 0; if (k.ch != 'y') return;
    if (m == 2) cvNew();
    else { auto s = cvShots.back(); int at = cvReal(s.from); String n = cvNotes.back(); cvShots.pop_back(); cvNotes.pop_back(); cvSolve(); if (cvSave()) { cvAt = std::min(at, (int)cvShots.size()); cvMsg = "Removed"; } else { cvShots.push_back(s); cvNotes.push_back(n); cvSolve(); cvMsg = "SD error, nothing removed"; } }
    return;
  }
  if (cvMode == 4) {
    if (k.code == K_ESC) cvMode = 0; else if (k.code == K_BKSP) { if (cvDraft.length()) cvDraft.remove(cvDraft.length() - 1); }
    else if (k.code == K_ENTER) { int m = cvDraft.toInt(); cvMode = 0; if (m >= 3 && m <= 1440) { tmMin = m / 3; tmEnd = millis() + tmMin * 60000UL; tmOn = cvTurn = true; tmRing = false; cvMsg = "Alarm in " + String(tmMin) + " min"; } else { cvTurn = false; tmOn = false; cvMsg = "Alarm off"; } }
    else if (k.ch >= '0' && k.ch <= '9' && cvDraft.length() < 4) cvDraft += k.ch;
    return;
  }
  if (cvMode == 1) {
    bool text = cvIsText(cvField); int c = text ? k.code : nav; cvMsg = "";
    if (c == K_ESC) { cvMode = 0; return; } if (c == K_UP) { cvField = (cvField + CV_N - 1) % CV_N; return; } if (c == K_DOWN || k.code == K_TAB) { cvField = (cvField + 1) % CV_N; return; }
    if (text) {
      String& t = cvText(cvField);
      if (k.code == K_BKSP) { if (t.length()) t.remove(t.length() - 1); }
      else if (k.code == K_ENTER) { if (cvField == CV_SLOPE && !t.length()) { float s[3] = {0, 0, 0}, m; for (int i = 0; i < 20; i++) { float x, y, z; if (M5.Imu.getAccel(&x, &y, &z)) { s[0] += x; s[1] += y; s[2] += z; } delay(15); } m = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]); if (m > 10) t = String((int)lroundf(asinf(std::min(1.0f, fabsf(s[0]) / m)) * 57.2958f)); else cvMsg = "Motion sensor didn't answer"; } else cvField++; }
      else if (k.ch && !k.ctrl && t.length() < 40) t += k.ch;
    } else if (cvField == CV_FROM) { if (c == K_LEFT) cvFrom = cvStep(cvFrom, -1); if (c == K_RIGHT) cvFrom = cvStep(cvFrom, 1); if (c == K_ENTER) cvField++; }
    else if (cvField == CV_TO) { if (c == K_LEFT) { int n = cvTo < 0 ? cvReal(cvShots.size()) : cvStep(cvTo, -1); cvTo = n == cvTo ? -1 : n; } if (c == K_RIGHT) { int n = cvTo < 0 ? 0 : cvStep(cvTo, 1); cvTo = n == cvTo ? -1 : n; } if (c == K_ENTER) cvField++; }
    else if (cvField == CV_GO) { if (c == K_LEFT || c == K_RIGHT) cvUp = !cvUp; if (c == K_ENTER) cvField++; }
    else if (c == K_ENTER) cvAdd();
    return;
  }
  if (cvHelp) { cvHelp = false; return; }
  cvMsg = "";
  if (k.code == K_TAB) { cvPage = (cvPage + 1) % 4; cvScroll = 0; }
  else if (k.ch == 'h') cvHelp = true;
  else if (k.ch == 'r') { cvShort = !cvShort; cvPage = 1; cvScroll = 0; }
  else if (k.ch == 'x') cvMsg = cvShots.empty() ? "Nothing to export yet" : cvExport() ? "Saved .svx and .th in /caves" : "SD error, NOT exported";
  else if (k.ch == 'a') { if (!cvNo) cvNew(); cvForm(); }
  else if (k.ch == 'n') { if (cvShots.empty()) cvNew(); else cvMode = 2; }
  else if (k.ch == 'u' && cvShots.size()) cvMode = 3;
  else if (k.ch == 't') { cvMode = 4; cvDraft = ""; }
  else if (k.ch == 'c') { cvTrue = !cvTrue; cvSolve(); if (!cvTrue) cvMag = cvMagNow(); cvSolve(); cvMsg = cvTrue ? String("Bearings are true north") : "Bearings are magnetic (" + (declination == DECL_UNSET ? String("error not set") : declStr(cvMag)) + ")"; if (cvShots.size() && !cvSave()) cvMsg = "SD error, not saved"; }
  else if (nav == K_LEFT) cvAt = cvStep(cvAt, -1); else if (nav == K_RIGHT) cvAt = cvStep(cvAt, 1);
  else if (nav == K_UP) cvScroll = std::max(0, cvScroll - 1); else if (nav == K_DOWN) cvScroll = std::min(cvScroll + 1, std::max(0, (int)cvShots.size() - 8));
  else if (nav == K_ESC) goHome();
}
