// Map: offline map from the SD card, where you are on it, and three ways home: back the way you came, to a saved spot, or to the nearest road.
#pragma once
#include "mapfile.h"
static mlm::Map mpMap; static std::vector<String> mpFiles; static int mpFile = 0;
struct MpPin { float x, y; uint8_t kind; String name; double lat, lon; };  // kind 0 spot, 1 find
static std::vector<MpPin> mpPins;
static const float MP_ZOOM[] = {2, 4, 8, 15, 30, 60, 120, 240};  // metres per dot
static int mpZ = 2, mpPage = 0, mpPick = 0, mpTop = 0; static float mpX = 0, mpY = 0; static bool mpFollow = true, mpHelp = false; static String mpMsg; static uint32_t mpMsgAt = 0;
enum { G_NONE, G_POINT, G_BACK }; static int mpGoal = G_NONE; static double mpGLat = 0, mpGLon = 0; static String mpGName;
static String wayDraft2; static bool mpNaming = false, mpAskNew = false;
static uint16_t* mpCross = nullptr; static uint8_t* mpCount = nullptr; static const int MP_TOP = 13, MP_BOT = 123, MP_MAX = 28;  // fill work space, only while the app is open
static void mpSay(const String& s) { mpMsg = s; mpMsgAt = millis(); dirty = true; }
static trail::P mpMe() { return {(int32_t)lround(gps.location.lat() * 1e7), (int32_t)lround(gps.location.lng() * 1e7)}; }
struct MpDraw {
  float x0, y1, s; int l; bool lite;  // left and top edge in metres, dots per metre
  struct Lab { int x, y; uint8_t k; char s[24]; }; Lab lab[26]; int n = 0;
  int px(float x) { return (int)floorf((x - x0) * s); } int py(float y) { return MP_TOP + (int)floorf((y1 - y) * s); }
  void line(int t, float ax, float ay, float bx, float by) {
    if (t > mlm::DAM) return;
    int a = px(ax), b = py(ay), c = px(bx), d = py(by); if ((a < 0 && c < 0) || (a >= W && c >= W) || (b < MP_TOP && d < MP_TOP) || (b >= MP_BOT && d >= MP_BOT)) return;
    static const uint16_t C[] = {0x3943, 0x62A5, 0x1BD2, 0x2C96, 0x6A8E, 0xFD20, 0xBD0C, 0xAD75, 0xFF2F, 0x7BEF, 0x9285, 0xAD55}; uint16_t col = C[t - mlm::CONT];
    if (t == mlm::TRAIL || t == mlm::POWER) { int len = std::max(abs(c - a), abs(d - b)); if (len > 3) { for (int i = 0; i < len; i += 5) cv.drawLine(a + (c - a) * i / len, b + (d - b) * i / len, a + (c - a) * std::min(i + 2, len) / len, b + (d - b) * std::min(i + 2, len) / len, col); return; } }
    cv.drawLine(a, b, c, d, col); if (t == mlm::MAIN || (t == mlm::RIVER && l == 0)) { if (abs(c - a) > abs(d - b)) cv.drawLine(a, b + 1, c, d + 1, col); else cv.drawLine(a + 1, b, c + 1, d, col); }
  }
  void areaBegin(int) { memset(mpCount, 0, MP_BOT); }
  void edge(float ax, float ay, float bx, float by) {  // note where the edge crosses the middle of each row of dots
    float a = MP_TOP + (y1 - ay) * s, b = MP_TOP + (y1 - by) * s, xa = (ax - x0) * s, xb = (bx - x0) * s; if (a > b) { std::swap(a, b); std::swap(xa, xb); }
    int r0 = std::max((float)MP_TOP, ceilf(a - 0.5f)), r1 = std::min((float)MP_BOT, ceilf(b - 0.5f)); if (r0 >= r1) return; float m = (xb - xa) / (b - a);
    for (int r = r0; r < r1; r++) { int k = mpCount[r]; if (k >= MP_MAX) { mpCount[r] = 255; continue; } float x = xa + (r + 0.5f - a) * m; mpCross[(r - MP_TOP) * MP_MAX + k] = (uint16_t)(int)constrain(ceilf(x - 0.5f), 0.0f, (float)W); mpCount[r] = k + 1; }
  }
  void areaEnd(int t) { for (int r = MP_TOP; r < MP_BOT; r++) { int k = mpCount[r]; if (k < 2 || k == 255) continue; uint16_t* c = mpCross + (r - MP_TOP) * MP_MAX; std::sort(c, c + k); for (int i = 0; i + 1 < k; i += 2) if (c[i + 1] > c[i]) { if (t == mlm::WATER) cv.drawFastHLine(c[i], r, c[i + 1] - c[i], 0x122F); else if (r % 3 == 0) cv.drawFastHLine(c[i], r, c[i + 1] - c[i], 0x1A85); } } }
  void spot(int, float x, float y) { int a = px(x), b = py(y); if (a > 0 && a < W && b >= MP_TOP && b < MP_BOT) cv.fillRect(a - 1, b - 1, 2, 2, 0xAD55); }
  void label(int k, float x, float y, const char* t) { int a = px(x), b = py(y); if (n < 26 && a > -20 && a < W + 20 && b > MP_TOP + 3 && b < MP_BOT - 4) { lab[n].x = a; lab[n].y = b; lab[n].k = k; strncpy(lab[n].s, t, 23); lab[n].s[23] = 0; n++; } }
};
static void mpDrawBase(MpDraw& d) {
  if (!mpMap.ready()) return; float s = MP_ZOOM[mpZ], hw = W / 2 * s, hh = (MP_BOT - MP_TOP) / 2 * s; d.l = mpZ < 3 ? 0 : mpZ < 5 ? 1 : 2; int c = mpMap.lv[d.l].cell; mpMap.bad = false;
  for (int r = floorf((mpY - hh) / c); r <= floorf((mpY + hh) / c); r++) for (int q = floorf((mpX - hw) / c); q <= floorf((mpX + hw) / c); q++) if (!mpMap.cell(d.l, q, r, d)) return;
}
static void mpLabels(MpDraw& d) {
  static const uint8_t RANK[] = {2, 5, 0, 3, 1, 1, 6, 4, 0, 4, 4}; int box[27][4], m = 0;
  std::stable_sort(d.lab, d.lab + d.n, [](const MpDraw::Lab& a, const MpDraw::Lab& b) { return (a.k < 11 ? RANK[a.k] : 9) < (b.k < 11 ? RANK[b.k] : 9); });
  for (int i = 0; i < d.n; i++) {
    auto& l = d.lab[i]; int w = strlen(l.s) * 6, x = constrain(l.x - w / 2, 1, std::max(1, W - w - 1)), y = l.y - 4; bool hit = false; if (y < MP_TOP + 1) continue; for (int j = 0; j < m; j++) if (x < box[j][2] + 4 && x + w + 4 > box[j][0] && y < box[j][3] + 2 && y + 10 > box[j][1]) hit = true; if (hit) continue;
    box[m][0] = x; box[m][1] = y; box[m][2] = x + w; box[m][3] = y + 8; m++;
    cv.setTextColor(BG); for (int k = 0; k < 4; k++) cv.drawString(l.s, x + (k == 0) - (k == 1), y + (k == 2) - (k == 3)); cv.setTextColor(l.k == 0 || l.k == 10 ? 0x867F : l.k == 2 ? FG : l.k == 4 || l.k == 5 ? BAD : 0xE616); cv.drawString(l.s, x, y);
  }
}
static void mpPinsLoad() {
  mpPins.clear(); gpsLoadWays(); for (auto& w : ways) mpPins.push_back({0, 0, 0, fold(w.name), w.lat, w.lon});
  File f = sdOk ? SD.open(PL_CSV) : File(); if (f) { f.readStringUntil('\n'); while (f.available() && mpPins.size() < 300) { auto c = csvSplit(f.readStringUntil('\n')); if (c.size() < 18 || !c[2].length()) continue; mpPins.push_back({0, 0, 1, fold(c[7].length() ? c[7] : c[6] + " #" + c[0]), atof(c[2].c_str()), atof(c[3].c_str())}); } }
}
static void mpPlace() { for (auto& p : mpPins) mpMap.toXY(p.lat, p.lon, p.x, p.y); }
static bool mpOpen(int i) {
  if (mpMap.ready()) mpMap.close(); mpFile = i; if (i < 0 || i >= (int)mpFiles.size()) return false;
  if (!mpMap.open("/maps/" + mpFiles[i])) { mpSay("Can't read " + mpFiles[i]); return false; } return true;
}
static void mpNoMap() { mpMap.close(); mpMap.lat0 = gpsFix() ? gps.location.lat() : mpPins.size() ? mpPins[0].lat : crumbs.p.size() ? crumbs.p[0].la / 1e7 : 45; mpMap.lon0 = gpsFix() ? gps.location.lng() : mpPins.size() ? mpPins[0].lon : crumbs.p.size() ? crumbs.p[0].lo / 1e7 : -75; mpMap.mLat = 111132; mpMap.mLon = 111320 * cosf(mpMap.lat0 * 0.0174533); mpX = mpY = 0; }
static void mpStart() {  // choose the map we're standing on, or the last one used
  double la, lo; bool here = gpsFix(); if (here) { la = gps.location.lat(); lo = gps.location.lng(); } else { la = prefs.getFloat("mplat", 0); lo = prefs.getFloat("mplon", 0); }
  String last = prefs.getString("mpfile", ""); int pick = -1, good = -1, was = -1; float x, y;
  for (int k = 0; k < (int)mpFiles.size() && k < 40; k++) if (mpOpen(k)) { if (good < 0) good = k; if (mpFiles[k] == last) was = k; mpMap.toXY(la, lo, x, y); if (mpMap.inside(x, y) && (pick < 0 || mpFiles[k] == last)) pick = k; }
  if (pick < 0) pick = was >= 0 ? was : good;
  if (pick >= 0 && mpOpen(pick)) { mpMap.toXY(la, lo, mpX, mpY); if (!mpMap.inside(mpX, mpY)) { mpX = mpMap.w / 2; mpY = mpMap.h / 2; } } else mpNoMap();
  mpPlace();
}
static void mpEnter() {
  gpsStart(); mountSd(); mpMsg = ""; mpPage = 0; mpHelp = mpNaming = mpAskNew = false; mpFollow = true; mpZ = constrain((int)prefs.getInt("mpz", 2), 0, 7);
  if (!mpCross) mpCross = (uint16_t*)malloc((MP_BOT - MP_TOP) * MP_MAX * 2); if (!mpCount) mpCount = (uint8_t*)malloc(MP_BOT);
  mpFiles.clear(); if (sdOk) { File d = SD.open("/maps"); while (d && d.isDirectory() && mpFiles.size() < 40) { File f = d.openNextFile(); if (!f) break; String n = baseName(f.name()); if (!f.isDirectory() && isExt(n, {".mlm"}) && n[0] != '.') mpFiles.push_back(n); } std::sort(mpFiles.begin(), mpFiles.end()); }
  mpPinsLoad(); mpStart(); if (!mpCross || !mpCount) mpSay("Not enough memory for the map");
}
static void mpLeave() {
  double la, lo; mpMap.toLL(mpX, mpY, la, lo); if (mpMap.ready()) { prefs.putFloat("mplat", la); prefs.putFloat("mplon", lo); prefs.putString("mpfile", mpFiles[mpFile]); } prefs.putInt("mpz", mpZ);
  mpMap.close(); free(mpCross); free(mpCount); mpCross = nullptr; mpCount = nullptr; mpPins.clear();
}
static String mpDist(float d) { char b[16]; snprintf(b, sizeof b, d < 1000 ? "%.0f m" : "%.1f km", d < 1000 ? d : d / 1000); return b; }
static void mpArrow(int cx, int cy, int R, float deg, uint16_t c) { float a = (deg - 90) * 0.0174533f; cv.fillTriangle(cx + cosf(a) * R, cy + sinf(a) * R, cx + cosf(a + 2.5f) * R * .7f, cy + sinf(a + 2.5f) * R * .7f, cx + cosf(a - 2.5f) * R * .7f, cy + sinf(a - 2.5f) * R * .7f, c); }
static void mpGuide() {  // the strip that tells you where to go
  if (mpGoal == G_NONE) return; cv.fillRect(0, 95, W, 28, PANEL); cv.drawFastHLine(0, 95, W, ACC); char b[56];
  if (!gpsFix()) { cv.setTextColor(BAD); cv.drawString("No GPS fix. Find open sky.", 30, 100); cv.setTextColor(DIM); cv.drawString(mpGoal == G_BACK ? "Going: back the way you came" : ("Going: " + mpGName).substring(0, 33), 30, 111); return; }
  trail::P me = mpMe(), to = {(int32_t)lround(mpGLat * 1e7), (int32_t)lround(mpGLon * 1e7)}; String l1, l2; bool there = false;
  if (mpGoal == G_BACK) {
    auto k = trail::back(crumbs.p, me, crumbs.gap); if (k.at < 0) { mpGoal = G_NONE; return; } to = k.go; there = k.arrived;
    if (there) l1 = "You're back where you started"; else if (k.astray) l1 = "OFF YOUR TRAIL by " + mpDist(k.off); else l1 = "Back the way you came: " + mpDist(k.left); l2 = k.astray && !there ? "Go this way to get back on it" : "";
  } else { float d = trail::dist(me, to); there = d < 15; l1 = there ? "You're at " + mpGName : mpDist(d) + " to " + mpGName; }
  bool mv = gpsMoving(); float br = trail::bearing(me, to); static const char* CP[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  if (!there) mpArrow(14, 109, 11, br - (mv ? gps.course.deg() : 0), ACC);
  snprintf(b, sizeof b, "Head %s (%.0f)  arrow: up = %s", CP[(int)((br + 22.5f) / 45) % 8], br, mv ? "ahead" : "north"); cv.setTextColor(FG); cv.drawString(l1.substring(0, 34), 30, 100); cv.setTextColor(DIM); cv.drawString(there ? String("x = done") : l2.length() ? l2 : String(b), 30, 111);
}
static void mpTick() {
  static uint32_t last = 0, drew = 0; bool fix = gpsFix(); if (mpMsg.length() && millis() - mpMsgAt > 5000) { mpMsg = ""; dirty = true; }
  if (fix && !mpMap.ready() && mpFiles.empty() && mpX == 0 && mpY == 0 && fabs(mpMap.lat0 - gps.location.lat()) > 0.5) { mpNoMap(); mpPlace(); }
  float gx = 0, gy = 0; if (fix) mpMap.toXY(gps.location.lat(), gps.location.lng(), gx, gy);
  if (!dirty && millis() - last < 1000) return; last = millis();
  float s = MP_ZOOM[mpZ]; if (mpFollow && fix && (fabsf(gx - mpX) > 20 * s || fabsf(gy - mpY) > 12 * s || dirty)) { mpX = gx; mpY = gy; dirty = true; }
  if (!dirty && !fix && millis() - drew < 5000) return;
  dirty = false; drew = millis(); char b[48];
  if (mpPage == 1) {  // where to?
    header("Go to", 0x97E0, fix ? "nearest first" : "no fix"); body(); if (mpPins.empty()) { cv.setFont(&fonts::Font0); cv.setTextColor(DIM); cv.drawString("No saved spots or finds yet.", 4, 40); cv.drawString("m on the map saves where you are.", 4, 52); }
    for (int r = 0; r < rowsFor(8, 12) && mpTop + r < (int)mpPins.size(); r++) { auto& p = mpPins[mpTop + r]; int y = TOP + 2 + r * lineH(12); if (mpTop + r == mpPick) cv.fillRect(0, y - 2, W, lineH(12), SEL); cv.setTextColor(p.kind ? ACC : 0x7F18); cv.drawString(p.kind ? "*" : "+", 4, y - up()); cv.setTextColor(FG); cv.drawString(fitPx(p.name, 160), 16, y - up()); if (fix) { cv.setTextColor(DIM); cv.setTextDatum(top_right); cv.drawString(mpDist(hypotf(p.x - gx, p.y - gy)), W - 4, y - up()); cv.setTextDatum(top_left); } }
    footer("Enter = guide me there   ` map"); push(); return;
  }
  if (fix) snprintf(b, sizeof b, "%d sats", (int)gps.satellites.value()); else snprintf(b, sizeof b, gps.charsProcessed() < 10 ? "no GPS" : "no fix");
  header(mpMap.ready() ? mpMap.name.substring(0, 24).c_str() : "Map", 0x97E0, b);
  MpDraw d; d.s = 1 / s; d.x0 = mpX - W / 2 * s; d.y1 = mpY + (MP_BOT - MP_TOP) / 2 * s; cv.setClipRect(0, MP_TOP, W, MP_BOT - MP_TOP); if (mpCross && mpCount) mpDrawBase(d); if (mpMap.bad) { mpMap.bad = false; mpSay("Part of the map can't be read"); }
  auto X = [&](double la, double lo, int& a, int& c) { float x, y; mpMap.toXY(la, lo, x, y); a = d.px(x); c = d.py(y); return a > -200 && a < W + 200 && c > -200 && c < H + 200; };
  int pa = 0, pc = 0; bool pv = false; for (auto& q : crumbs.p) { int a, c; bool v = X(q.la / 1e7, q.lo / 1e7, a, c); if (v && pv) { cv.drawLine(pa, pc, a, c, 0xF81F); cv.drawLine(pa + 1, pc, a + 1, c, 0xF81F); } pa = a; pc = c; pv = v; }
  if (crumbs.p.size()) { int a, c; if (X(crumbs.p[0].la / 1e7, crumbs.p[0].lo / 1e7, a, c)) { cv.fillCircle(a, c, 4, 0xF81F); cv.fillCircle(a, c, 2, FG); } }
  mpLabels(d);
  for (auto& p : mpPins) { int a = d.px(p.x), c = d.py(p.y); if (a < 0 || a >= W || c < MP_TOP || c >= MP_BOT) continue; if (p.kind) { cv.fillCircle(a, c, 3, ACC); cv.drawCircle(a, c, 4, BG); } else { cv.fillRect(a - 3, c - 3, 7, 7, 0x7F18); cv.drawRect(a - 4, c - 4, 9, 9, BG); } if (mpZ < 3) { cv.setTextColor(BG); cv.drawString(p.name.substring(0, 14), a + 7, c - 3); cv.setTextColor(FG); cv.drawString(p.name.substring(0, 14), a + 6, c - 4); } }
  if (mpGoal == G_POINT) { int a, c; if (X(mpGLat, mpGLon, a, c)) { cv.drawCircle(a, c, 7, ACC); cv.drawCircle(a, c, 8, ACC); if (fix) cv.drawLine(d.px(gx), d.py(gy), a, c, ACC); } }
  if (fix) { int a = d.px(gx), c = d.py(gy); if (gpsMoving()) { mpArrow(a, c, 10, gps.course.deg(), FG); mpArrow(a, c, 7, gps.course.deg(), 0x2BDF); } else { cv.fillCircle(a, c, 5, FG); cv.fillCircle(a, c, 3, 0x2BDF); } }
  if (!mpFollow || !fix) { cv.drawFastHLine(W / 2 - 5, (MP_TOP + MP_BOT) / 2, 11, FG); cv.drawFastVLine(W / 2, (MP_TOP + MP_BOT) / 2 - 5, 11, FG); }
  cv.clearClipRect();
  static const int NICE[] = {50, 100, 200, 500, 1000, 2000, 5000, 10000}; int m = 50; for (int n : NICE) if (n / s <= 62) m = n; int bw = m / s, by = mpGoal ? 90 : 118; String sc = mpDist(m); cv.fillRect(2, by - 10, std::max(bw, (int)sc.length() * 6) + 6, 13, BG); cv.setTextColor(FG); cv.drawString(sc, 5, by - 9); cv.drawFastHLine(5, by, bw, FG); cv.drawFastVLine(5, by - 2, 3, FG); cv.drawFastVLine(5 + bw, by - 2, 3, FG);
  mpGuide();
  if (mpFiles.empty()) { cv.fillRect(0, 14, W, 24, PANEL); cv.setTextColor(ACC); cv.drawString("No map on the SD card. Make one with", 4, 17); cv.drawString("tools/mapmaker.html, put it in /maps", 4, 27); }
  if (mpHelp) { cv.fillRect(0, 14, W, 109, PANEL); static const char* L[] = {"arrows  move the map    = -  zoom", "f  back to me           m  save spot", "b  BACK the way I came", "r  nearest road         t  any trail", "g  go to a spot or find", "x  stop guiding", "n  start a new trail here", "o  next map", "Pink line = where you've walked"}; cv.setTextColor(FG); for (int i = 0; i < 9; i++) cv.drawString(L[i], 4, 18 + i * 11); }
  if (mpAskNew) { cv.fillRect(0, 100, W, 35, BAD); cv.setTextColor(FG); cv.drawString("Forget the trail so far, start here?", 4, 105); cv.drawString("y = yes   any other key = no", 4, 119); }
  else if (mpNaming) { cv.fillRect(0, 104, W, 13, BG); cv.setTextColor(DIM); cv.drawString("Name this spot, then Enter", 4, 106); inputBar(wayDraft2); }
  else if (mpMsg.length()) { cv.fillRect(0, H - 12, W, 12, PANEL); cv.setTextColor(ACC); cv.drawString(mpMsg.substring(0, 39), 4, H - 10); }
  else footer(mpHelp ? "Map (c) OpenStreetMap contributors" : "b back  r road  g go  = - zoom  h help");
  push();
}
static void mpHoldTrail() { crumbHold = mpGoal == G_BACK; }  // walking back shouldn't add to the trail
static void mpRoad(int kind) {
  if (!gpsFix()) { mpSay("Needs a GPS fix"); return; } if (!mpMap.ready()) { mpSay("Needs a map"); return; }
  mlm::Near n; n.kind = kind; mpMap.toXY(gps.location.lat(), gps.location.lng(), n.x, n.y); header("Looking for the nearest...", 0x97E0); push();
  if (!mlm::nearest(mpMap, n, 6)) { mpSay("None within 12 km on this map"); return; }
  double la, lo; mpMap.toLL(n.bx, n.by, la, lo); mpGoal = G_POINT; mpGLat = la; mpGLon = lo; mpGName = n.type == mlm::TRAIL ? "a trail" : n.type == mlm::TRACK ? "a rough road" : "a road"; mpHoldTrail(); mpFollow = true;
}
static void mpKey(const Key& k) {
  dirty = true; int nav = navCode(k); float s = MP_ZOOM[mpZ];
  if (mpNaming) {
    if (k.code == K_ESC) mpNaming = false; else if (k.code == K_BKSP) { if (wayDraft2.length()) wayDraft2.remove(wayDraft2.length() - 1); }
    else if (k.code == K_ENTER) { wayDraft2.trim(); if (!wayDraft2.length()) return; mpNaming = false; mpSay(!gpsFix() ? "Lost the fix, NOT saved" : waySave(wayDraft2) ? "Saved" : "NOT saved - check SD"); mpPinsLoad(); mpPlace(); }
    else if (k.ch && !k.ctrl && wayDraft2.length() < 30) wayDraft2 += k.ch; return;
  }
  if (mpAskNew) { mpAskNew = false; if (k.ch == 'y') { crumbNew(); mpSay("New trail started"); } return; }
  if (mpHelp) { mpHelp = false; return; }
  if (mpPage == 1) {
    if (nav == K_ESC) mpPage = 0; if (nav == K_UP) mpPick = std::max(0, mpPick - 1); if (nav == K_DOWN) mpPick = std::max(0, std::min((int)mpPins.size() - 1, mpPick + 1)); int last = rowsFor(8, 12) - 1; if (mpPick < mpTop) mpTop = mpPick; if (mpPick > mpTop + last) mpTop = mpPick - last;
    if (nav == K_ENTER && mpPick < (int)mpPins.size()) { auto& p = mpPins[mpPick]; mpGoal = G_POINT; mpGLat = p.lat; mpGLon = p.lon; mpGName = p.name; mpHoldTrail(); mpPage = 0; if (!gpsFix()) { mpFollow = false; mpX = p.x; mpY = p.y; } } return;
  }
  switch (nav) {
    case K_ESC: goHome(); return;
    case K_UP: mpY += 35 * s; mpFollow = false; return; case K_DOWN: mpY -= 35 * s; mpFollow = false; return;
    case K_LEFT: mpX -= 60 * s; mpFollow = false; return; case K_RIGHT: mpX += 60 * s; mpFollow = false; return;
  }
  switch (k.ch) {
    case '=': case '+': mpZ = std::max(0, mpZ - 1); break; case '-': case '_': mpZ = std::min(7, mpZ + 1); break;
    case 'f': mpFollow = true; if (!gpsFix()) mpSay("No GPS fix yet"); break;
    case 'h': mpHelp = true; break;
    case 'm': if (gpsFix()) { mpNaming = true; wayDraft2 = ""; } else mpSay("Needs a GPS fix"); break;
    case 'b': if (crumbs.p.size() < 2) mpSay("No trail yet. It records as you walk"); else { mpGoal = G_BACK; mpHoldTrail(); mpFollow = true; } break;
    case 'r': mpRoad(0); break; case 't': mpRoad(1); break;
    case 'g': { mpPage = 1; mpPick = mpTop = 0; if (gpsFix()) { float x, y; mpMap.toXY(gps.location.lat(), gps.location.lng(), x, y); std::sort(mpPins.begin(), mpPins.end(), [&](const MpPin& a, const MpPin& b) { return hypotf(a.x - x, a.y - y) < hypotf(b.x - x, b.y - y); }); } break; }
    case 'x': mpGoal = G_NONE; mpHoldTrail(); break;
    case 'n': if (crumbs.p.size()) mpAskNew = true; else mpSay("It starts by itself once you walk"); break;
    case 'o': {
      if (mpFiles.size() < 2) { mpSay("Only one map on the card"); break; }
      double la, lo; mpMap.toLL(mpX, mpY, la, lo); int from = mpFile, n = mpFiles.size(), i = 1; while (i <= n && !mpOpen((from + i) % n)) i++;
      if (i > n) mpNoMap(); else { mpMap.toXY(la, lo, mpX, mpY); if (!mpMap.inside(mpX, mpY)) { mpX = mpMap.w / 2; mpY = mpMap.h / 2; mpFollow = false; } } mpPlace(); break;
    }
  }
}
