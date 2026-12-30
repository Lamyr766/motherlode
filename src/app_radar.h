// Radar side of the Person app. With an LD2450 people radar on the Grove port it shows where people are. Without one, you turn around once and it works out which way phones, watches and tags are.
#pragma once
#include "radar.h"
enum { RQ_START, RQ_WAIT, RQ_STILL, RQ_TURN, RQ_SHOW }; static int rqState = RQ_START; static bool rqOn = false, rqPort = false, rqFlip = false, rqBusy = false, rqBeep = false; static String rqMsg;
static radar::Parser rqP; static uint32_t rqSeen = 0, rqAt = 0, rqDrawn = 0, rqImuAt = 0, rqDone = 0;
struct RqTrail { int8_t x, y; }; static RqTrail rqTrail[48]; static int rqTrailN = 0; static int rqWas = 0;
struct RqDev { uint64_t a; char name[20]; uint8_t kind; float now; uint32_t seen; radar::Sweep s; float dir, amp; bool sure; };  // kind 0 unknown, 1 phone or watch, 2 tag, 3 other gadget
static std::vector<RqDev> rqDevs; static int rqSel = 0; static float rqHead = 0, rqTurned = 0, rqRate = 0, rqBias[3]; static int rqBiasN = 0; static bool rqJerk = false;
struct RqHit { uint64_t a; int8_t rssi; uint8_t kind; char name[20]; bool away; }; static RqHit rqQ[32]; static volatile uint32_t rqQh = 0; static uint32_t rqQt = 0; static portMUX_TYPE rqMux = portMUX_INITIALIZER_UNLOCKED;
static void rqPush(const RqHit& h) { portENTER_CRITICAL(&rqMux); rqQ[rqQh % 32] = h; rqQh = rqQh + 1; portEXIT_CRITICAL(&rqMux); }
// What a Bluetooth advert says about itself: the maker's number, and for Apple the kind of message.
static uint8_t rqKind(int maker, int first, int service, const char*& label) {
  label = "";
  if (maker == 0x004C) { if (first == 0x12) { label = "Apple tag/Find My"; return 2; } if (first == 0x07) { label = "AirPods"; return 1; } if (first == 0x02) { label = "Beacon"; return 3; } label = "Apple device"; return 1; }
  if (service == 0xFD5A) { label = "Samsung tag"; return 2; } if (service == 0xFEED || service == 0xFEEC) { label = "Tile tag"; return 2; } if (service == 0xFCB2) { label = "Tracker tag"; return 2; } if (service == 0xFEAA) { label = "Google network tag"; return 2; } if (service == 0xFE33) { label = "Chipolo tag"; return 2; } if (service == 0xFA25) { label = "Pebblebee tag"; return 2; }
  if (service == 0xFEF3 || service == 0xFCF1 || service == 0xFE2C) { label = "Android/Google"; return 1; }
  if (maker == 0x0075) { label = "Samsung"; return 1; } if (maker == 0x0087) { label = "Garmin"; return 1; } if (maker == 0x00E0) { label = "Google"; return 1; } if (maker == 0x0006) { label = "Windows PC"; return 3; } return 0;
}
#ifndef MOTHERLODE_SIM
struct RqCb : NimBLEScanCallbacks {
  static void fill(const NimBLEAdvertisedDevice* d, bool strength) {
    RqHit h = {}; h.a = (uint64_t)d->getAddress(); h.rssi = strength ? d->getRSSI() : 0; int maker = -1, first = -1, svc = -1; const char* l;
    if (d->haveManufacturerData()) { std::string m = d->getManufacturerData(); if (m.size() >= 4 && maker < 0 && (uint8_t)m[0] == 0x4C && !m[1] && m[2] == 0x12) h.away = (uint8_t)m[3] == 0x19;  // the long form: its owner isn't around
      if (m.size() >= 3) { maker = (uint8_t)m[0] | (uint8_t)m[1] << 8; first = (uint8_t)m[2]; } }
    for (uint16_t v : {0xFD5A, 0xFEED, 0xFEEC, 0xFE33, 0xFA25, 0xFEF3, 0xFCF1, 0xFE2C, 0xFCB2}) if (d->isAdvertisingService(NimBLEUUID(v)) || d->getServiceData(NimBLEUUID(v)).size()) svc = v;
    std::string g = d->getServiceData(NimBLEUUID((uint16_t)0xFEAA)); if (g.size() && ((uint8_t)g[0] & 0xFE) == 0x40) { svc = 0xFEAA; h.away = g[0] & 1; } if (svc == 0xFCB2) { std::string q = d->getServiceData(NimBLEUUID((uint16_t)0xFCB2)); if (q.size() > 1) h.away = !(q[1] & 1); }
    h.kind = rqKind(maker, first, svc, l); std::string n = d->haveName() ? d->getName() : ""; strncpy(h.name, n.size() ? n.c_str() : l, 19); if (strength || n.size()) rqPush(h);
  }
  void onDiscovered(const NimBLEAdvertisedDevice* d) override { fill(d, true); }  // every packet
  void onResult(const NimBLEAdvertisedDevice* d) override { fill(d, false); }     // the name often comes in the reply
};
static RqCb rqCb;
static void rqScan() { NimBLEDevice::init(""); bleOn = true; NimBLEScan* s = NimBLEDevice::getScan(); s->setScanCallbacks(&rqCb, true); s->setActiveScan(true); s->setMaxResults(0); s->setInterval(100); s->setWindow(99); s->start(0, false); }
static void rqScanStop() { if (!bleOn) return; NimBLEDevice::getScan()->stop(); NimBLEDevice::getScan()->setScanCallbacks(nullptr, false); bleStop(); }
#else
static void rqScan() { bleOn = true; } static void rqScanStop() { bleStop(); }
#endif
static void rqPortOn() { if (rTrack || rPort) { rqBusy = true; return; } rqBusy = false; Serial1.setRxBufferSize(1024); Serial1.begin(256000, SERIAL_8N1, GROVE_RX, -1); rqPort = true; rqP = radar::Parser(); }
static void rqPortOff() { if (rqPort) { Serial1.end(); rqPort = false; } }
static void rqEnter() { rqOn = true; rqState = RQ_START; rqMsg = ""; rqSeen = 0; rqTrailN = rqWas = 0; rqFlip = prefs.getBool("rvflip", false); rqBeep = prefs.getBool("pbeep", false); rqPortOn(); dirty = true; }
static void rqLeave() { rqScanStop(); rqPortOff(); rqDevs.clear(); rqDevs.shrink_to_fit(); rqOn = false; }
static bool rqLive() { return rqSeen && millis() - rqSeen < 1500; }
static void rqImu() {  // how far you've turned, measured around straight up, so any way of holding it works
  uint32_t t = millis(); float g[3], a[3]; if (t - rqImuAt < 5 || !M5.Imu.getAccel(a, a + 1, a + 2) || !M5.Imu.getGyro(g, g + 1, g + 2)) return; float dt = (t - rqImuAt) / 1000.0f; rqImuAt = t; if (dt > 0.3f) return;
  if (rqState == RQ_STILL) { for (int i = 0; i < 3; i++) { if (fabsf(g[i]) > 15) rqJerk = true; rqBias[i] += g[i]; } rqBiasN++; return; }
  static float up[3] = {0, 0, 1}; for (int i = 0; i < 3; i++) up[i] += (a[i] - up[i]) * std::min(1.0f, dt * 4); float L = sqrtf(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]); if (L < 0.3f) return;
  float r = 0; for (int i = 0; i < 3; i++) r -= (g[i] - rqBias[i]) * up[i] / L; rqRate += (r - rqRate) * 0.1f; rqHead += r * dt; rqTurned += r * dt;
}
static RqDev* rqFind(uint64_t a) { for (auto& d : rqDevs) if (d.a == a) return &d; return nullptr; }
static void rqDrain() {
  while (rqQt != rqQh) {
    RqHit h; portENTER_CRITICAL(&rqMux); if (rqQh - rqQt > 32) rqQt = rqQh - 32; h = rqQ[rqQt % 32]; rqQt++; portEXIT_CRITICAL(&rqMux);
    RqDev* d = rqFind(h.a); if (!d) { if (rqState != RQ_TURN || !h.rssi || rqDevs.size() >= 48) continue; RqDev n = {}; n.a = h.a; n.now = h.rssi; n.s.clear(); rqDevs.push_back(n); d = &rqDevs.back(); }
    if (h.name[0] && (!d->name[0] || !h.rssi)) { String f = fold(String(h.name)); strncpy(d->name, f.c_str(), 19); } if (h.kind) d->kind = h.kind; if (!h.rssi) continue;
    d->now += (h.rssi - d->now) * 0.25f; d->seen = millis(); if (rqState == RQ_TURN) d->s.add(rqHead, h.rssi);
  }
}
static void rqBegin() { rqDevs.clear(); if (!M5.Imu.isEnabled()) { rqMsg = "Motion sensor not found"; return; } rqMsg = ""; if (bleOn) { rqState = RQ_STILL; rqAt = millis(); } else { bleRoom(); rqState = RQ_WAIT; } for (float& b : rqBias) b = 0; rqBiasN = 0; rqJerk = false; }
static void rqFinish() {
  for (auto& d : rqDevs) d.sure = d.s.solve(d.dir, d.amp);
  rqDevs.erase(std::remove_if(rqDevs.begin(), rqDevs.end(), [](const RqDev& d) { return d.s.total < 3; }), rqDevs.end());
  std::sort(rqDevs.begin(), rqDevs.end(), [](const RqDev& a, const RqDev& b) { int ka = a.kind == 1 ? 0 : a.kind == 0 ? 1 : 2, kb = b.kind == 1 ? 0 : b.kind == 0 ? 1 : 2; if (a.sure != b.sure) return a.sure; if (ka != kb) return ka < kb; return a.now > b.now; });
  rqState = RQ_SHOW; rqSel = 0; rqDone = millis(); if (volume) M5Cardputer.Speaker.tone(1500, 120);
}
static int rqClock(float d) { int h = (int)(fmodf(d + 375, 360) / 30); return h ? h : 12; }
static void rqDrawModule() {
  int cx = W / 2, cy = 122; float k = 100 / 6000.0f; char b[48]; cv.setTextColor(DIM); for (int m = 2; m <= 6; m += 2) { cv.drawArc(cx, cy, m * 1000 * k, m * 1000 * k, 210, 330, 0x03A0); cv.drawNumber(m, cx + 3, cy - m * 1000 * k - 3 + (m == 6 ? 5 : 0)); }
  cv.drawLine(cx, cy, cx - 87, cy - 50, 0x03A0); cv.drawLine(cx, cy, cx + 87, cy - 50, 0x03A0); cv.fillTriangle(cx, cy - 6, cx - 4, cy, cx + 4, cy, FG);
  for (int i = 0; i < std::min(rqTrailN, 48); i++) cv.fillRect(cx + rqTrail[i].x, cy + rqTrail[i].y, 2, 2, 0x5140);
  for (int i = 0; i < rqP.count; i++) { auto& t = rqP.t[i]; int x = cx + (rqFlip ? -t.x : t.x) * k, y = cy - t.y * k; cv.fillCircle(x, y, 5, BAD); cv.drawCircle(x, y, 7, FG); float m = sqrtf((float)t.x * t.x + (float)t.y * t.y) / 1000; snprintf(b, sizeof b, "%.1f m", m); cv.setTextColor(FG); int tx = x > cx ? W - 62 : 4, ty = 18 + i * 20; cv.drawString(b, tx, ty); cv.setTextColor(DIM); cv.drawString(abs(t.speed) < 8 ? "still" : "moving", tx, ty + 9); cv.drawLine(x > cx ? tx - 3 : tx + 34, ty + 4, x, y, DIM); }
  if (!rqP.count) { cv.setTextColor(GOOD); cv.setTextDatum(top_center); cv.drawString("Nobody in view", cx, 60); cv.setTextDatum(top_left); }
}
static void rqDrawSweep() {
  int cx = 60, cy = 68, R = 50; char b[48]; cv.fillCircle(cx, cy, R, 0x0120); cv.drawCircle(cx, cy, R, 0x03A0); cv.drawCircle(cx, cy, 34, 0x03A0); cv.drawCircle(cx, cy, 18, 0x03A0); cv.drawFastHLine(cx - R, cy, 2 * R, 0x0240); cv.drawFastVLine(cx, cy - R, 2 * R, 0x0240);
  if (rqState == RQ_TURN) {
    float a = fabsf(rqTurned); cv.fillArc(cx, cy, 45, 49, 270, 270 + std::min(359.0f, a), GOOD); cv.setTextDatum(middle_center); cv.setFont(&fonts::Font4); cv.setTextColor(FG); cv.drawString(String((int)std::min(100.0f, a / 3.6f)) + "%", cx, cy); cv.setFont(&fonts::Font0); cv.setTextDatum(top_left);
    bool fast = fabsf(rqRate) > 32, slow = fabsf(rqRate) < 4; cv.setTextColor(fast ? BAD : FG); cv.setFont(&fonts::FreeSansBold9pt7b); cv.drawString(fast ? "Slower!" : slow ? "Turn..." : "Good", 122, 24); cv.setFont(&fonts::Font0); cv.setTextColor(DIM); cv.drawString("One full circle,", 122, 50); cv.drawString("about 20 seconds.", 122, 61); cv.drawString("Keep it against", 122, 76); cv.drawString("your chest.", 122, 87); snprintf(b, sizeof b, "%d heard", (int)rqDevs.size()); cv.setTextColor(ACC); cv.drawString(b, 122, 106); return;
  }
  cv.fillTriangle(cx, cy - 5, cx - 4, cy + 4, cx + 4, cy + 4, FG); int sure = 0;
  for (int i = (int)rqDevs.size() - 1; i >= 0; i--) { auto& d = rqDevs[i]; if (!d.sure) continue; sure++; float a = (d.dir - rqHead - 90) * 0.0174533f, r = constrain(10 + (-45 - d.now) * 0.85f, 10.0f, 46.0f); int x = cx + cosf(a) * r, y = cy + sinf(a) * r; uint16_t c = millis() - d.seen > 15000 ? DIM : d.kind == 1 ? BAD : d.kind == 2 ? ACC : 0x5E1F; cv.fillCircle(x, y, i == rqSel ? 5 : 3, c); if (i == rqSel) { cv.drawCircle(x, y, 7, FG); } }
  cv.setTextColor(DIM); snprintf(b, sizeof b, "%d placed, %d unsure", sure, (int)rqDevs.size() - sure); cv.drawString(b, 116, 17);
  int rows = 4, top = std::max(0, std::min(rqSel - 1, (int)rqDevs.size() - rows));
  for (int r = 0; r < rows && top + r < (int)rqDevs.size(); r++) { auto& d = rqDevs[top + r]; int y = 30 + r * 21; if (top + r == rqSel) cv.fillRect(114, y - 2, W - 114, 20, SEL); cv.setTextColor(d.kind == 1 ? 0xFC0E : d.kind == 2 ? ACC : FG); snprintf(b, sizeof b, "Unknown %04X", (unsigned)(d.a & 0xFFFF)); cv.drawString(String(d.name[0] ? d.name : b).substring(0, 20), 116, y); cv.setTextColor(FG); const char* n = d.now > -60 ? "near" : d.now > -78 ? "mid" : "far"; if (d.sure) snprintf(b, sizeof b, "%d o'clock, %s", rqClock(d.dir - rqHead), n); else snprintf(b, sizeof b, "way unclear, %s", n); cv.setTextColor(DIM); cv.drawString(b, 116, y + 9); }
  if (rqDevs.empty()) { cv.setTextColor(DIM); cv.drawString("No Bluetooth heard", 116, 50); }
  if (millis() - rqDone > 120000) { cv.setTextColor(ACC); cv.drawString("Old. Enter = redo", 116, 114); }
}
static void rqTick() {
  while (rqPort && Serial1.available()) if (rqP.feed(Serial1.read())) {
    rqSeen = millis(); static uint32_t lt = 0; if (millis() - lt > 200) { lt = millis(); for (int i = 0; i < rqP.count; i++) { memmove(rqTrail + 1, rqTrail, sizeof(RqTrail) * 47); rqTrail[0] = {(int8_t)constrain((rqFlip ? -rqP.t[i].x : rqP.t[i].x) / 60, -110, 110), (int8_t)constrain(-rqP.t[i].y / 60, -108, 0)}; rqTrailN++; } if (!rqP.count && rqTrailN) rqTrailN = std::min(rqTrailN, 48) - 1; }
    if (rqP.count > rqWas && rqBeep) M5Cardputer.Speaker.tone(2200, 90); rqWas = rqP.count;
  }
  if (rqState == RQ_WAIT && !netInUse() && !netOff) { rqScan(); rqState = RQ_STILL; rqAt = millis(); dirty = true; }
  if (rqState >= RQ_STILL) rqImu(); if (rqState >= RQ_STILL) rqDrain();
  if (rqState == RQ_STILL && millis() - rqAt > 1500) { if (rqJerk || !rqBiasN) { rqAt = millis(); rqJerk = false; rqBiasN = 0; for (float& b : rqBias) b = 0; } else { for (float& b : rqBias) b /= rqBiasN; rqHead = rqTurned = rqRate = 0; rqState = RQ_TURN; rqAt = millis(); rqDevs.clear(); } }
  if (rqState == RQ_TURN) { if (fabsf(rqTurned) >= 360) rqFinish(); else if (millis() - rqAt > 90000) { rqState = RQ_START; rqScanStop(); rqMsg = "Took too long, try again"; } }
  if (!dirty && millis() - rqDrawn < 80) return; dirty = false; rqDrawn = millis();
  bool mod = rqLive(); header(mod ? "People radar" : "Radar", 0xFB56, mod ? (rqP.count == 1 ? "1 person" : (String(rqP.count) + " people").c_str()) : rqState == RQ_SHOW ? "phones & tags" : "");
  if (mod) { rqDrawModule(); footer("b beep  f flip sides  Tab movement  `"); }
  else if (rqState == RQ_TURN || rqState == RQ_SHOW) { rqDrawSweep(); footer(rqState == RQ_TURN ? "Enter = stop here    ` back" : "Enter again   ;/. pick   Tab movement"); }
  else if (rqState == RQ_WAIT || rqState == RQ_STILL) { cv.setTextDatum(middle_center); cv.setFont(&fonts::Font4); cv.setTextColor(ACC); cv.drawString(rqState == RQ_WAIT ? "Starting..." : "Hold still", W / 2, 54); cv.setFont(&fonts::Font0); cv.setTextColor(FG); cv.drawString("Hold it against your chest", W / 2, 84); cv.setTextDatum(top_left); footer("` back"); }
  else {
    static const char* L[] = {"Enter: hold it to your chest and turn", "around once. Shows which way phones,", "watches and tags are. Rough direction,", "and only people carrying one.", "", "To see people themselves: plug an", "LD2450 radar into the Grove port."}; for (int i = 0; i < 7; i++) { cv.setTextColor(i < 4 ? FG : DIM); cv.drawString(L[i], 6, 20 + i * 12); }
    if (rqMsg.length() || rqBusy) { cv.setTextColor(BAD); cv.drawString(rqMsg.length() ? rqMsg.c_str() : "Rad map is using the Grove port", 6, 108); } footer("Enter start   Tab movement   ` back");
  }
  push();
}
static void rqKey(const Key& k) {
  dirty = true; int n = navCode(k);
  if (n == K_ESC) { goHome(); return; }
  if (rqLive()) { if (k.ch == 'f') { rqFlip = !rqFlip; prefs.putBool("rvflip", rqFlip); rqTrailN = 0; } if (k.ch == 'b') { rqBeep = !rqBeep; prefs.putBool("pbeep", rqBeep); } return; }
  if (n == K_ENTER) { if (rqState == RQ_START || rqState == RQ_SHOW) rqBegin(); else if (rqState == RQ_TURN) { if (fabsf(rqTurned) > 270) rqFinish(); else { rqState = RQ_START; rqScanStop(); rqMsg = "Stopped before a full circle"; } } }
  if (rqState == RQ_SHOW) { if (n == K_UP) rqSel = std::max(0, rqSel - 1); if (n == K_DOWN) rqSel = std::max(0, std::min((int)rqDevs.size() - 1, rqSel + 1)); }
}
// The Person app is two views: movement through the WiFi signal, and the radar.
static void finEnter() { if (prefs.getBool("pradar", false)) rqEnter(); else { rqOn = false; personEnter(); } }
static void finLeave() { if (rqOn) rqLeave(); else personLeave(); }
static void finTick() { if (rqOn) rqTick(); else personTick(); }
static void finKey(const Key& k) { if (k.code == K_TAB) { bool r = !rqOn; finLeave(); prefs.putBool("pradar", r); if (r) rqEnter(); else personEnter(); dirty = true; } else if (rqOn) rqKey(k); else personKey(k); }
