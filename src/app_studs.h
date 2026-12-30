// Studs: find what's behind drywall. Knock mode listens to a row of knocks and works out where the studs are; magnet mode finds the screws, with a cheap compass module on the Grove port.
#pragma once
#include "studs.h"
static const float SD_STEP = 2; static const int SD_MOST = 49;  // inches between spots, 8 feet
static int sdMode = 0; static bool sdStart = true, sdMic = false; static String sdMsg; static uint32_t sdMsgAt = 0, sdMute = 0, sdQ = 0, sdW = 0, sdDrawn = 0;  // mode 0 knock, 1 magnet
static int16_t *sdBuf = nullptr, *sdKnock = nullptr; static int sdFill = 0, sdLoud = 0; static float sdFloor = 600; static uint32_t sdCalm = 0;
static std::vector<float> sdSpots, sdHere; static studs::Fit sdFit; static float sdLast = 0;
static const int SN = 512, SBUF = 4;
static void sdSay(const String& s) { sdMsg = s; sdMsgAt = millis(); dirty = true; }
static void sdMicOff() { if (sdMic) { while (M5Cardputer.Mic.isRecording()) delay(1); M5Cardputer.Mic.end(); sdMic = false; } }
static bool sdMicOn() {
  if (!sdBuf) sdBuf = (int16_t*)malloc(SN * SBUF * 2); if (!sdKnock) sdKnock = (int16_t*)malloc(studs::N * 2); if (!sdBuf || !sdKnock) return false;
  M5Cardputer.Speaker.end(); if (!M5Cardputer.Mic.begin()) return false; sdMic = true; sdQ = sdW = 0; sdFill = 0; sdFloor = 600; sdMute = millis() + 500; sdCalm = 0; return true;
}
static void sdHeard(float p) {  // one good knock
  sdLast = p; sdHere.push_back(p); dirty = true; int n = sdHere.size(); if (n < 2) return;
  if (n == 2 && fabsf(sdHere[0] - sdHere[1]) > 0.5f) { sdSay("Those two differ. One more here"); return; }  // a bad knock: let a third decide
  std::vector<float> v = sdHere; std::sort(v.begin(), v.end()); sdSpots.push_back(n == 2 ? (v[0] + v[1]) / 2 : v[1]); sdHere.clear(); sdFit = studs::fit(sdSpots, SD_STEP);
}
static void sdPump() {
  while (sdQ - sdW < SBUF && M5Cardputer.Mic.isRecording() < 2 && M5Cardputer.Mic.record(sdBuf + sdQ % SBUF * SN, SN, studs::RATE)) sdQ++;
  uint32_t done = sdQ - std::min<uint32_t>(sdQ, M5Cardputer.Mic.isRecording());
  for (; sdW < done; sdW++) {
    int16_t* p = sdBuf + sdW % SBUF * SN; if ((int32_t)(sdMute - millis()) > 0 || M5Cardputer.Keyboard.keyList().size()) { sdFill = 0; sdCalm = 0; continue; }  // the keys click too
    for (int i = 0; i < SN; i += 64) {
      auto mm = std::minmax_element(p + i, p + i + 64); int pk = *mm.second - *mm.first;
      if (sdFill) { int k = std::min(64, studs::N - sdFill); memcpy(sdKnock + sdFill, p + i, k * 2); for (int j = i; j < i + k; j++) sdLoud = std::max(sdLoud, abs(p[j])); sdFill += k;
        if (sdFill >= studs::N) { sdFill = 0; sdCalm = 0; if (sdLoud > 32000) sdSay("Too loud, knock softer"); else { float o = studs::pitch(sdKnock); if (o >= 0 && (int)sdSpots.size() < SD_MOST) sdHeard(o); } } }
      else if (sdCalm > 20 && pk > std::max(1800.0f, sdFloor * 4)) { memcpy(sdKnock, p + i, 128); sdFill = 64; sdLoud = 0; }
      else { sdFloor += (pk - sdFloor) * (pk > sdFloor ? 0.02f : 0.1f); sdCalm = pk < std::max(1200.0f, sdFloor * 2.5f) ? sdCalm + 1 : 0; }  // wait for the last knock to die away
    }
  }
}
// --- magnet mode: a tiny I2C reader of its own, so either way round of the two wires works
static int sdChip = -1, sdSda = GROVE_TX, sdScl = GROVE_RX, sdMiss = 0; static bool sdBusy = false, sdSound = true; static float sdNow = 0, sdZero = 0, sdTop = 0, sdHist[116]; static uint32_t sdLook = 0, sdRead = 0, sdBeep = 0; static int sdSeen = 0;
#ifndef MOTHERLODE_SIM
static void i2Lo(int p) { digitalWrite(p, LOW); pinMode(p, OUTPUT_OPEN_DRAIN); delayMicroseconds(4); } static void i2Hi(int p) { pinMode(p, INPUT_PULLUP); delayMicroseconds(4); }
static void i2Up() { i2Hi(sdScl); for (int i = 0; i < 200 && !digitalRead(sdScl); i++) delayMicroseconds(2); }
static void i2Start() { i2Hi(sdSda); i2Up(); i2Lo(sdSda); i2Lo(sdScl); } static void i2Stop() { i2Lo(sdSda); i2Up(); i2Hi(sdSda); }
static bool i2Put(uint8_t v) { for (int i = 7; i >= 0; i--) { if (v >> i & 1) i2Hi(sdSda); else i2Lo(sdSda); i2Up(); i2Lo(sdScl); } i2Hi(sdSda); i2Up(); bool ok = !digitalRead(sdSda); i2Lo(sdScl); return ok; }
static uint8_t i2Get(bool more) { uint8_t v = 0; i2Hi(sdSda); for (int i = 0; i < 8; i++) { i2Up(); v = v << 1 | digitalRead(sdSda); i2Lo(sdScl); } if (more) i2Lo(sdSda); i2Up(); i2Lo(sdScl); i2Hi(sdSda); return v; }
static bool i2Write(uint8_t a, uint8_t r, uint8_t v) { i2Start(); bool ok = i2Put(a << 1) && i2Put(r) && i2Put(v); i2Stop(); return ok; }
static bool i2Read(uint8_t a, uint8_t r, uint8_t* d, int n) { i2Start(); bool ok = i2Put(a << 1) && i2Put(r); if (ok) { i2Start(); ok = i2Put(a << 1 | 1); for (int i = 0; ok && i < n; i++) d[i] = i2Get(i < n - 1); } i2Stop(); return ok; }
static void i2Free() { pinMode(GROVE_RX, INPUT); pinMode(GROVE_TX, INPUT); }
#else
static int simChip = -1; static uint8_t simMag[6]; static bool i2Write(uint8_t a, uint8_t, uint8_t) { return simChip >= 0 && a == studs::CHIPS[simChip].addr && sdSda == GROVE_RX; } static bool i2Read(uint8_t a, uint8_t r, uint8_t* d, int n) { if (!i2Write(a, 0, 0)) return false; if (n == 1) *d = 0x80; else memcpy(d, simMag, n); return true; } static void i2Free() {}
#endif
static bool sdFind() {
  for (int swap = 0; swap < 2; swap++) {
    sdSda = swap ? GROVE_RX : GROVE_TX; sdScl = swap ? GROVE_TX : GROVE_RX; uint8_t id = 0;
    if (i2Write(0x0D, 0x0B, 0x01) && i2Write(0x0D, 0x09, 0x1D)) { sdChip = 0; return true; }
    if (i2Read(0x2C, 0x00, &id, 1) && id == 0x80 && i2Write(0x2C, 0x0B, 0x08) && i2Write(0x2C, 0x0A, 0x0F)) { sdChip = 1; return true; }
    if (i2Write(0x1E, 0x00, 0x78) && i2Write(0x1E, 0x01, 0x20) && i2Write(0x1E, 0x02, 0x00)) { sdChip = 2; return true; }
  }
  sdChip = -1; return false;
}
static void sdMagOn() { sdBusy = rTrack || rPort; sdChip = -1; sdLook = 0; sdSeen = 0; sdMiss = 0; sdTop = 0; std::fill(sdHist, sdHist + 116, 0.0f); M5Cardputer.Speaker.begin(); M5Cardputer.Speaker.setVolume(volume); }
static void sdMagTick() {
  if (sdBusy) return; uint32_t t = millis();
  if (sdChip < 0) { if (!sdLook || t - sdLook > 1000) { sdLook = t; if (sdFind()) { sdSeen = 0; sdMiss = 0; dirty = true; } } return; }
  if (t - sdRead < 20) return; sdRead = t; static const uint8_t AT[] = {0x00, 0x01, 0x03}; uint8_t d[6]; float f = i2Read(studs::CHIPS[sdChip].addr, AT[sdChip], d, 6) ? studs::field(sdChip, d) : -1;
  if (f < 0) { if (++sdMiss > 20) { sdChip = -1; dirty = true; } return; } sdMiss = 0;
  if (sdSeen < 25) { sdNow = sdSeen ? sdNow + (f - sdNow) * 0.2f : f; if (++sdSeen == 25) { sdZero = sdNow; sdTop = 0; } return; }  // settle, then call this zero
  sdNow += (f - sdNow) * 0.35f; float off = fabsf(sdNow - sdZero); static uint32_t h = 0; if (t - h > 60) { h = t; memmove(sdHist, sdHist + 1, 115 * sizeof(float)); sdHist[115] = off; dirty = true; } sdTop = std::max(sdTop, off);
  if (sdSound && volume && off > 3 && t - sdBeep > std::max(60.0f, 420 - off * 9)) { sdBeep = t; M5Cardputer.Speaker.tone(500 + std::min(off, 60.0f) * 30, 40); }
}
static void sdGo(int m) { sdMicOff(); i2Free(); sdMode = m; sdStart = m == 0 && sdSpots.empty(); sdHere.clear(); sdMsg = ""; if (m) sdMagOn(); else if (!sdStart && !sdMicOn()) { sdStart = true; sdSay("Mic didn't start"); } dirty = true; }
static void sdEnter() { muStop(); sdSpots.clear(); sdFit = studs::Fit(); sdLast = 0; sdGo(0); }
static void sdLeave() { sdMicOff(); i2Free(); free(sdBuf); free(sdKnock); sdBuf = sdKnock = nullptr; M5Cardputer.Speaker.begin(); }
static String sdMarks() { String s; int n = 0; float span = ((int)sdSpots.size() - 1) * SD_STEP; for (float x = sdFit.first; x <= span + 0.5f; x += sdFit.every) { s += (n++ ? ", " : "") + String((int)x) + "\""; } return s; }
static void sdDrawKnock() {
  char b[48]; int n = sdSpots.size(); snprintf(b, sizeof b, "at %d in", (int)(n * SD_STEP)); header("Studs: knock", 0xC48C, b);
  if (sdStart) {
    static const char* L[] = {"Mark the wall. Knock there first.", "Hold this flat on the wall, a hand", "away from your knuckle.", "Knock twice, move 2 inches right,", "knock twice, and so on for 3 feet.", "Same height, same force each time."}; cv.setTextColor(FG); for (int i = 0; i < 6; i++) cv.drawString(L[i], 6, 19 + i * 12);
    cv.setTextColor(BAD); cv.drawString("It can't see wires or pipes.", 6, 95); if (sdMsg.length()) { cv.setTextColor(ACC); cv.drawString(sdMsg, 6, 108); } footer("Enter start   Tab magnet   ` back"); push(); return;
  }
  int show = std::max(20, n + 1); float bw = 232.0f / show, lo = 99, hi = 0; for (float v : sdSpots) { lo = std::min(lo, v); hi = std::max(hi, v); } float r = std::max(0.8f, hi - lo); int y0 = 78;
  if (sdFit.sure) for (float x = sdFit.first; x <= (show - 1) * SD_STEP; x += sdFit.every) { int px = 4 + (x / SD_STEP + 0.5f) * bw; cv.fillRect(px - 1, 16, 3, y0 - 16, x <= (n - 1) * SD_STEP + 0.5f ? (uint16_t)0x03E0 : (uint16_t)0x0180); }
  for (int i = 0; i < n; i++) { float k = (sdSpots[i] - lo) / r; int h = 5 + k * 50; cv.fillRect(4 + i * bw, y0 - h, std::max(2, (int)bw - 1), h, k > 0.65f ? ACC : (uint16_t)0x5ACB); }
  cv.drawRect(4 + n * bw, y0 - 58, std::max(3, (int)bw - 1), 58, DIM); if (sdHere.size()) cv.fillRect(4 + n * bw, y0 - 10, std::max(3, (int)bw - 1), 10, GOOD);
  cv.setTextColor(DIM); for (int x = 0; x < show * SD_STEP; x += show > 34 ? 16 : 8) { int px = 4 + (x / SD_STEP + 0.5f) * bw; cv.drawFastVLine(px, y0, 3, DIM); cv.drawNumber(x, px - (x > 9 ? 6 : 3), y0 + 4); }
  cv.setTextColor(FG); if (n >= SD_MOST) cv.drawString("That's 8 feet. n = new row", 4, 94); else { snprintf(b, sizeof b, sdFill ? "Listening..." : sdHere.empty() ? "Knock twice at %d inches" : "Once more at %d inches", (int)(n * SD_STEP)); cv.drawString(b, 4, 94); } if (sdLast > 0) { cv.setTextColor(DIM); cv.setTextDatum(top_right); snprintf(b, sizeof b, "%.0f Hz", studs::hz(sdLast)); cv.drawString(b, W - 4, 94); cv.setTextDatum(top_left); }
  if (sdMsg.length()) { cv.setTextColor(BAD); cv.drawString(sdMsg, 4, 107); }
  else if (sdFit.sure) { cv.setTextColor(GOOD); cv.setFont(&fonts::FreeSansBold9pt7b); cv.drawString(fitPx("Studs: " + sdMarks(), W - 8), 4, 105); cv.setFont(&fonts::Font0); }
  else { cv.setTextColor(DIM); cv.drawString(n < 10 ? "Tall bar = higher knock = likely stud" : n < 18 ? "Not clear yet, keep going right" : "No clear pattern. Trust the tall bars?", 4, 107); }
  footer("bksp redo  n new  Tab magnet  ` back"); push();
}
static void sdDrawMag() {
  char b[48]; header("Studs: magnet", 0xC48C, sdChip >= 0 ? studs::CHIPS[sdChip].name : "");
  if (sdChip < 0) {
    static const char* L[] = {"Finds the screws in the studs. Needs a", "compass module (GY-271, QMC5883L) on", "the Grove port:", "  black GND    red VCC", "  yellow SDA   white SCL", "If the port has a 5V switch, set OUT."}; cv.setTextColor(FG); for (int i = 0; i < 6; i++) cv.drawString(L[i], 4, 20 + i * 12); cv.setTextColor(sdBusy ? BAD : ACC); cv.drawString(sdBusy ? "Rad map is using the Grove port" : "Looking for it...", 4, 98); footer("Tab knock   ` back"); push(); return;
  }
  float off = sdSeen < 25 ? 0 : fabsf(sdNow - sdZero); uint16_t c = off > 12 ? BAD : off > 4 ? ACC : GOOD; cv.setFont(&fonts::Font4); cv.setTextColor(c); cv.drawString(sdSeen < 25 ? "Hold still" : off > 12 ? "METAL" : off > 4 ? "Something" : "Nothing", 4, 20); snprintf(b, sizeof b, "%.0f", off); cv.setTextDatum(top_right); cv.drawString(b, W - 4, 20); cv.setTextDatum(top_left); cv.setFont(&fonts::Font0);
  float top = std::max(20.0f, sdTop); for (int i = 0; i < 116; i++) { int h = std::min(56.0f, sdHist[i] / top * 56); cv.fillRect(4 + i * 2, 104 - h, 2, h, sdHist[i] > 12 ? BAD : sdHist[i] > 4 ? ACC : (uint16_t)0x3C8B); }
  cv.setTextColor(DIM); cv.drawString("Slide slowly, without tilting it", 4, 108); footer(sdSound ? "Enter zero  b beep on   Tab knock  `" : "Enter zero  b beep off  Tab knock  `"); push();
}
static void sdTick() {
  if (sdMode == 0 && !sdStart) sdPump(); if (sdMode == 1) sdMagTick();
  if (sdMsg.length() && millis() - sdMsgAt > 2500) { sdMsg = ""; dirty = true; } static bool was = false; if (was != (sdFill > 0)) { was = sdFill > 0; dirty = true; }
  if (!dirty || millis() - sdDrawn < 50) return; dirty = false; sdDrawn = millis(); if (sdMode) sdDrawMag(); else sdDrawKnock();
}
static void sdKey(const Key& k) {
  dirty = true; int nav = navCode(k); sdMute = millis() + 350; sdFill = 0;
  if (nav == K_ESC) { goHome(); return; } if (k.code == K_TAB) { sdGo(!sdMode); return; }
  if (sdMode) { if (nav == K_ENTER) { sdZero = sdNow; sdTop = 0; std::fill(sdHist, sdHist + 116, 0.0f); } if (k.ch == 'b') sdSound = !sdSound; return; }
  if (sdStart) { if (nav == K_ENTER) { if (sdMicOn()) sdStart = false; else sdSay("Mic didn't start"); } return; }
  if (nav == K_BKSP) { if (sdHere.size()) sdHere.clear(); else if (sdSpots.size()) { sdSpots.pop_back(); sdFit = studs::fit(sdSpots, SD_STEP); } }
  else if (k.ch == 'n') { sdSpots.clear(); sdHere.clear(); sdFit = studs::Fit(); sdLast = 0; }
}
