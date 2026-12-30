// Tracker check: listens for Bluetooth location tags (AirTag, SmartTag, Tile, Google network and others) and works out if the same one stays with you as you move.
#pragma once
struct TkDev { uint64_t a; char name[20]; bool away, mine, told; uint32_t first, last, close; uint64_t mins; uint16_t places; float now, best; double la, lo; bool pos; };
static std::vector<TkDev> tkDevs; static int tkSel = 0, tkTop = 0, tkPlace = 0; static bool tkWait = false, tkFind = false; static uint32_t tkT0 = 0, tkPlaceAt = 0, tkDrawn = 0, tkBeep = 0, tkPkts = 0;
enum { TK_NEW, TK_HERE, TK_WITH };
static int tkCount(uint64_t m) { int n = 0; while (m) { m &= m - 1; n++; } return n; }
static float tkMoved(const TkDev& d) { if (!d.pos || !gpsFix()) return 0; return trail::dist({(int32_t)lround(d.la * 1e7), (int32_t)lround(d.lo * 1e7)}, {(int32_t)lround(gps.location.lat() * 1e7), (int32_t)lround(gps.location.lng() * 1e7)}); }
static int tkState(const TkDev& d) {  // with you = still here, heard steadily for 10 minutes, and at 3 places or 800 m apart
  uint32_t span = (d.last - d.first) / 60000; if (d.mine || millis() - d.last > 180000 || span < 10 || tkCount(d.mins) * 10 < (int)std::min<uint32_t>(span + 1, 60) * 6) return span >= 10 && !d.mine ? TK_HERE : TK_NEW;
  return tkCount(d.places) >= 3 || tkMoved(d) > 800 ? TK_WITH : TK_HERE;
}
static void tkEnter() { muStop(); gpsStart(); bleRoom(); tkDevs.clear(); tkSel = tkTop = tkPlace = 0; tkFind = false; tkWait = true; tkPkts = 0; rqQt = rqQh; M5Cardputer.Speaker.begin(); }
static void tkLeave() { rqScanStop(); tkDevs.clear(); tkDevs.shrink_to_fit(); }
static void tkDrain() {
  while (rqQt != rqQh) {
    RqHit h; portENTER_CRITICAL(&rqMux); if (rqQh - rqQt > 32) rqQt = rqQh - 32; h = rqQ[rqQt % 32]; rqQt++; portEXIT_CRITICAL(&rqMux); tkPkts++; if (h.kind != 2 || !h.rssi) continue; uint32_t t = millis(); TkDev* d = nullptr; for (auto& x : tkDevs) if (x.a == h.a) d = &x;
    if (!d) { if (tkDevs.size() >= 40) { int old = 0; for (int i = 1; i < 40; i++) if (tkDevs[i].last < tkDevs[old].last) old = i; tkDevs.erase(tkDevs.begin() + old); tkSel = 0; } TkDev n = {}; n.a = h.a; n.first = t; n.now = n.best = h.rssi; if (gpsFix()) { n.la = gps.location.lat(); n.lo = gps.location.lng(); n.pos = true; } tkDevs.push_back(n); d = &tkDevs.back(); dirty = true; }
    strncpy(d->name, h.name[0] ? h.name : "Tag", 19); d->away = h.away; if (h.away && !d->close) d->close = t; int gap = std::min<uint32_t>(63, t / 60000 - (d->last ? d->last : t) / 60000); d->mins = d->mins << gap | 1; d->last = t; d->now += (h.rssi - d->now) * 0.3f; d->best = std::max(d->best, (float)h.rssi); if (t - tkPlaceAt > 30000 || !tkPlace) d->places |= 1 << std::min(tkPlace, 15);
  }
}
static void tkTick() {
  if (tkWait && !netInUse() && !netOff) { tkWait = false; tkT0 = tkPlaceAt = millis(); rqScan(); dirty = true; } if (!tkWait) tkDrain();
  for (auto& d : tkDevs) if (!d.told && tkState(d) == TK_WITH) { d.told = true; M5Cardputer.Speaker.tone(1000, 600, 2); dirty = true; }
  TkDev* s = tkSel < (int)tkDevs.size() ? &tkDevs[tkSel] : nullptr; if (tkFind && s && volume) { float g = constrain((s->now + 95) / 55, 0.0f, 1.0f); if (millis() - s->last < 4000 && millis() - tkBeep > 1200 - g * 1100) { tkBeep = millis(); M5Cardputer.Speaker.tone(600 + g * 1800, 40); } }
  if (!dirty && millis() - tkDrawn < (tkFind ? 150 : 1000)) return; dirty = false; tkDrawn = millis(); char b[56]; uint32_t up_ = (millis() - tkT0) / 60000; snprintf(b, sizeof b, tkWait ? "starting" : "%lu min", (unsigned long)up_);
  if (tkFind && s) {
    header(s->name, 0xF9A6, b); bool lost = millis() - s->last > 10000; float g = constrain((s->now + 95) / 55, 0.0f, 1.0f); cv.setTextDatum(top_center); cv.setFont(&fonts::Font4); cv.setTextColor(lost ? DIM : g > 0.75f ? BAD : g > 0.4f ? ACC : FG); cv.drawString(lost ? "Lost it" : g > 0.75f ? "Very close" : g > 0.4f ? "Close" : "Somewhere near", W / 2, 24); cv.setFont(&fonts::Font0); cv.setTextDatum(top_left);
    cv.drawRect(10, 56, 220, 16, DIM); if (!lost) cv.fillRect(12, 58, 216 * g, 12, g > 0.75f ? BAD : ACC); int px = 12 + 216 * constrain((s->best + 95) / 55, 0.0f, 1.0f); cv.drawFastVLine(px, 52, 24, FG); cv.setTextColor(FG); cv.drawString("Move slowly. Beeps speed up as you get", 6, 82); cv.drawString("closer. Check bags, seats, bumpers,", 6, 93); cv.drawString("wheel wells and under the car.", 6, 104); footer("` back"); push(); return;
  }
  int with = 0; for (auto& d : tkDevs) with += tkState(d) == TK_WITH; header("Tracker check", 0xF9A6, b); cv.setFont(&fonts::Font0);
  cv.fillRect(0, 14, W, 13, with ? BAD : PANEL); cv.setTextColor(with ? FG : GOOD); cv.drawString(with ? "A TAG IS STAYING WITH YOU" : tkWait ? "Starting Bluetooth..." : tkDevs.empty() ? "No tags heard so far" : up_ < 10 ? "Too early to say. Keep moving" : tkPlace < 2 && !gpsFix() ? "Go somewhere else, then press m" : "No tag is staying with you so far", 4, 17);
  if (tkDevs.empty()) { static const char* L[] = {"Leave it running while you walk or drive", "for 10 minutes or more, away from crowds.", "Press m each time you stop somewhere", "new. With GPS it knows by itself.", "Your phone does this too: keep its", "unknown tracker alerts switched on."}; cv.setTextColor(DIM); for (int i = 0; i < 6; i++) cv.drawString(L[i], 4, 34 + i * 11); }
  for (int r = 0; r < 4 && tkTop + r < (int)tkDevs.size(); r++) { int i = tkTop + r, y = 30 + r * 20; auto& d = tkDevs[i]; int st = tkState(d); if (i == tkSel) cv.fillRect(0, y - 1, W, 19, SEL); cv.setTextColor(st == TK_WITH ? BAD : d.mine ? DIM : FG); cv.drawString(d.name, 4, y); cv.setTextColor(DIM); cv.setTextDatum(top_right); cv.drawString(millis() - d.last > 60000 ? "gone quiet" : d.now > -60 ? "very near" : d.now > -78 ? "near" : "far", W - 4, y); cv.setTextDatum(top_left); snprintf(b, sizeof b, "%lu min, %d place%s%s%s", (unsigned long)((d.last - d.first) / 60000), tkCount(d.places), tkCount(d.places) == 1 ? "" : "s", d.away ? ", owner not near" : "", d.mine ? ", mine" : ""); cv.drawString(b, 4, y + 9); }
  footer(tkDevs.empty() ? "m I've moved    ` back" : "Enter find it  m moved  k mine  `"); push();
}
static void tkKey(const Key& k) {
  dirty = true; int n = navCode(k); if (n == K_ESC) { if (tkFind) tkFind = false; else goHome(); return; } if (tkFind) return; int c = tkDevs.size();
  if (n == K_UP) tkSel = std::max(0, tkSel - 1); if (n == K_DOWN) tkSel = std::max(0, std::min(c - 1, tkSel + 1)); if (tkSel < tkTop) tkTop = tkSel; if (tkSel > tkTop + 3) tkTop = tkSel - 3;
  if (k.ch == 'm') { tkPlace++; tkPlaceAt = millis(); } if (tkSel < c) { if (n == K_ENTER) { tkFind = true; tkDevs[tkSel].best = tkDevs[tkSel].now; } if (k.ch == 'k') tkDevs[tkSel].mine = !tkDevs[tkSel].mine; }
}
