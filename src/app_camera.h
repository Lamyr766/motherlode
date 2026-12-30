// Camera: live video from a WiFi camera, phone or Raspberry Pi, with zoom, photos to the SD card and a motion watch.
#pragma once
#include "mjpeg.h"
#ifndef MOTHERLODE_SIM
struct CmLink {
  WiFiClient c; volatile bool* quit = nullptr;
  bool open(const char* host, int port) { String h = resolveHost(host); return h.length() && !*quit && c.connect(h.c_str(), port, 1500); }
  int get(uint8_t* b, int n) { uint32_t t = millis(); while (!*quit) { int a = c.available(); if (a > 0) return c.read(b, std::min(a, n)); if (!c.connected() || millis() - t > 4000) return 0; delay(1); } return 0; }
  void put(const char* s) { c.print(s); } void shut() { c.stop(); }
};
#endif
enum { CM_LIST, CM_ADD, CM_LIVE }; struct CmCam { String name, url; int turn; }; static std::vector<CmCam> cmCams; static int cmMode = CM_LIST, cmSel = 0, cmTop = 0, cmField = 0; static bool cmAsk = false; static String cmF[2], cmMsg, cmGuest, cmGuestNet, cmGuestPass; static uint32_t cmMsgAt = 0;
static mj::Reader<CmLink>* cmR = nullptr;
// shared with the worker: it fetches and unpacks, the main side draws the rest
volatile bool cmBusy = false; static volatile bool cmQuit = false, cmDrawing = false, cmMine = true, cmFresh = false, cmShoot = false; static volatile int cmState = mj::NO_ANSWER, cmShots = 0, cmTry = -1; static volatile uint32_t cmBytes = 0, cmMs = 0, cmSaved = 0; static volatile int cmPicW = 0, cmPicH = 0; static volatile bool cmProg = false;
static char cmUrl[160], cmFound[160], cmPath[48]; static portMUX_TYPE cmMux = portMUX_INITIALIZER_UNLOCKED; static bool cmHeavy = false; static int cmKind = 0; static uint32_t cmNextAt = 0;
static int cmZoom = 1; static float cmCx = 0.5f, cmCy = 0.5f; static volatile int cmTurn = 0;  // quarter turns to the right
static bool cmInfo = true, cmPause = false, cmWatch = false, cmLit = false, cmAny = false; static mj::Motion cmMo; static uint32_t cmMoved = 0, cmMoves = 0, cmFpsAt = 0; static float cmFps = 0; static int cmSizeStep = 0;
static void cmSay(const String& s) { cmMsg = s; cmMsgAt = millis(); dirty = true; }
struct CmJpeg : lgfx::DataWrapper {  // feeds the picture unpacker straight off the network, and the SD card too when a photo is wanted
  File f; bool tee = false, bad = false; int turn = 0;
  int read(uint8_t* b, uint32_t n) override { bool top = !cmR->bytes; int k = cmR->read(b, n); if (tee && top && turn && k >= 2) {  // tell photo viewers which way is up
      uint8_t e[] = {0xFF, 0xD8, 0xFF, 0xE1, 0, 34, 'E', 'x', 'i', 'f', 0, 0, 'M', 'M', 0, 42, 0, 0, 0, 8, 0, 1, 1, 0x12, 0, 3, 0, 0, 0, 1, 0, (uint8_t)(turn == 1 ? 6 : turn == 2 ? 3 : 8), 0, 0, 0, 0, 0, 0}; if (f.write(e, sizeof e) != sizeof e || (k > 2 && f.write(b + 2, k - 2) != (size_t)k - 2)) bad = true; return k;
    }
    if (tee && k > 0 && f.write(b, k) != (size_t)k) bad = true; return k; }
  void skip(int32_t n) override { uint8_t t[64]; while (n > 0) { int k = read(t, std::min<int32_t>(n, 64)); if (k <= 0) return; n -= k; } } bool seek(uint32_t) override { return false; } void close(void) override {} int32_t tell(void) override { return cmR->bytes; }
};
static bool cmOpenIt() {  // connect, trying the usual places if only an address was given
  mj::Url u = mj::parse(cmUrl); int r;
  if (cmTry < 0) { r = cmR->open(u); if (r <= 0 && !u.hasPath && !u.https && r != -401) cmTry = 0; }
  else {
    int n = u.hasPort ? 9 : 11; std::string h = u.host; char c[160]; const char* t = u.hasPort ? mj::TRY_PORT[cmTry] : mj::TRY_ANY[cmTry]; char pt[8] = ""; if (u.hasPort) snprintf(pt, sizeof pt, ":%d", u.port);
    snprintf(c, sizeof c, "%s%s%s%s%s", u.user.c_str(), u.user.size() ? "@" : "", h.c_str(), pt, t); r = cmR->open(mj::parse(c));
    if (r > 0 || r == -401) { portENTER_CRITICAL(&cmMux); strcpy(cmFound, c); strcpy(cmUrl, c); portEXIT_CRITICAL(&cmMux); cmTry = -1; } else { cmTry = cmTry + 1 >= n ? -1 : cmTry + 1; if (cmTry > 0) return false; }
  }
  cmState = r; return r > 0;
}
static uint32_t cmStep() {  // one picture, or one try at connecting. Returns how long to rest
  uint32_t t0 = millis(); if (!cmR->kind && !cmOpenIt()) { bool more = cmTry >= 0; cmFresh = true; return more ? 5 : 1500; }
  if (!cmR->next()) { bool was = cmR->kind == mj::SINGLE; cmR->close(); if (!was) cmState = mj::NO_ANSWER; cmFresh = true; return 200; }
  bool go = false; while (!go && !cmQuit) { portENTER_CRITICAL(&cmMux); if (!cmMine && !cmQuit) go = cmDrawing = true; portEXIT_CRITICAL(&cmMux); if (!go) {
#ifdef MOTHERLODE_SIM
    cmMine = false;
#else
    delay(2);
#endif
  } } if (!go) return 0;
  CmJpeg j; if (cmShoot) { j.f = SD.open(cmPath, FILE_WRITE); j.tee = (bool)j.f; j.bad = !j.tee; } int pw = cmPicW, ph = cmPicH; bool ok;
  int turn = cmTurn, vw = turn & 1 ? H : W, vh = turn & 1 ? W : H; j.turn = turn; cv.setRotation(turn);  // turn the paper, not the picture
  if (cmZoom > 1 && pw && ph) { float s = std::min((float)vw / pw, (float)vh / ph) * cmZoom, x = cmCx, y = cmCy, cx = turn == 0 ? x : turn == 1 ? y : turn == 2 ? 1 - x : 1 - y, cy = turn == 0 ? y : turn == 1 ? 1 - x : turn == 2 ? 1 - y : x; cv.fillScreen(0); ok = cv.drawJpg(&j, lroundf(vw / 2 - cx * pw * s), lroundf(vh / 2 - cy * ph * s), 0, 0, 0, 0, s, s); }
  else { if (!pw || (int)ph * vw != (int)pw * vh) cv.fillScreen(0); ok = cv.drawJpg(&j, 0, 0, vw, vh, 0, 0, 0.0f, 0.0f, middle_center); }
  cv.setRotation(0);
  uint8_t t[128]; while (j.read(t, sizeof t) > 0) {}  // the rest of it
  bool whole = cmR->st == 8 || cmR->st == 3; if (cmShoot) { if (j.f) j.f.close(); if (j.bad || !whole) { SD.remove(cmPath); cmSaved = 0; } else cmSaved = cmR->bytes; cmShoot = false; cmShots = cmShots + 1; }
  cmPicW = cmR->w; cmPicH = cmR->h; cmProg = cmR->progressive; cmBytes = cmR->bytes; uint32_t ms = cmMs = millis() - t0; if (ok && whole) cmState = cmR->kind == mj::SINGLE ? mj::SINGLE : mj::STREAM; else if (!whole) cmState = mj::NO_ANSWER; else if (cmProg) cmState = -5;
  if (cmR->kind == mj::STREAM && (cmBytes > 45000 || ms > 280)) cmHeavy = true;  // big pictures pile up on the way here. Asking again each time gets the newest one
  bool one = cmR->kind == mj::SINGLE; if (one || cmHeavy || !whole) cmR->close();
  portENTER_CRITICAL(&cmMux); cmFresh = true; cmMine = true; cmDrawing = false; portEXIT_CRITICAL(&cmMux); return one ? (ms < 200 ? 200 - ms : 5) : whole ? 1 : 300;
}
#ifndef MOTHERLODE_SIM
static void cmTask(void*) { while (!cmQuit) { uint32_t r = cmStep(); while (r && !cmQuit) { uint32_t k = std::min<uint32_t>(r, 50); delay(k); r -= k; } while (cmPause && !cmShoot && !cmQuit) delay(20); } cmR->close(); delete cmR; cmR = nullptr; cmBusy = false; vTaskDelete(nullptr); }
#endif
static void cmStop() {
  cmQuit = true;
#ifndef MOTHERLODE_SIM
  uint32_t t = millis(); while (cmDrawing && millis() - t < 6000) delay(1);
#else
  if (cmR) { cmR->close(); delete cmR; cmR = nullptr; } cmBusy = false;
#endif
}
static bool cmGo(const String& url, int turn) {
  uint32_t t = millis(); while (cmBusy && millis() - t < 5000) delay(5); if (cmBusy) { cmSay("Still closing the last one"); return false; }
  strncpy(cmUrl, url.c_str(), sizeof cmUrl - 1); cmFound[0] = 0; cmQuit = cmDrawing = cmShoot = cmFresh = cmHeavy = cmPause = cmWatch = cmLit = cmAny = false; cmTurn = turn & 3; cmMine = true; cmState = mj::NO_CONNECT; cmTry = -1; cmPicW = cmPicH = 0; cmZoom = 1; cmCx = cmCy = 0.5f; cmFps = 0; cmMoves = 0; cmMoved = 0; cmSizeStep = 0; cmMsg = "";
  cmR = new (std::nothrow) mj::Reader<CmLink>(); if (!cmR) { cmSay("Not enough memory"); return false; }
#ifndef MOTHERLODE_SIM
  cmR->link.quit = &cmQuit; cmBusy = true; if (xTaskCreatePinnedToCore(cmTask, "camera", 10240, nullptr, 1, nullptr, 0) != pdPASS) { delete cmR; cmR = nullptr; cmBusy = false; cmSay("Not enough memory"); return false; }
#else
  cmBusy = true; cmNextAt = 0;
#endif
  cmMode = CM_LIVE; dirty = true; return true;
}
static void cmLoad() { cmCams.clear(); String s = prefs.getString("cams", ""); int a = 0; while (a < (int)s.length()) { int e = s.indexOf('\n', a); if (e < 0) e = s.length(); String l = s.substring(a, e); int b = l.indexOf('|'); if (b >= 0 && b + 1 < (int)l.length()) { String u = l.substring(b + 1); int t = 0, c = u.indexOf('|'); if (c > 0) { t = u.substring(c + 1).toInt() & 3; u = u.substring(0, c); } cmCams.push_back({l.substring(0, b), u, t}); } a = e + 1; } }
static void cmSave() { String s; for (auto& c : cmCams) s += c.name + "|" + c.url + "|" + String(c.turn) + "\n"; prefs.putString("cams", s); }
static void cmEnter() { muStop(); cmLoad(); cmMode = CM_LIST; cmSel = cmTop = 0; cmAsk = false; cmMsg = ""; if (cmGuest.length()) netStart(cmGuestNet, cmGuestPass); else if (wifiSsid.length()) netStart(wifiSsid, wifiPass); }
static void cmLeave() { cmStop(); cmGuest = ""; netStop(); M5Cardputer.Speaker.begin(); }
static String cmHost(const String& url) { mj::Url u = mj::parse(url.c_str()); String s = u.host.c_str(); if (u.hasPort) s += ":" + String(u.port); return s; }  // never shows a password
static void cmShot(bool alarm) {
  if (cmShoot) return; if (!mountSd()) { cmSay("No SD card"); return; } if (!SD.exists("/photos")) SD.mkdir("/photos"); static int no = 0;
  if (clockSet()) { time_t n = time(nullptr); struct tm t; localtime_r(&n, &t); strftime(cmPath, sizeof cmPath, "/photos/%Y%m%d-%H%M%S.jpg", &t); } else do snprintf(cmPath, sizeof cmPath, "/photos/cam_%03d.jpg", ++no); while (SD.exists(cmPath));
  cmShoot = true; if (!alarm) cmSay("Saving...");
}
static void cmLook() {  // brightness of a 16 x 9 grid
  uint8_t g[144]; for (int y = 0; y < 9; y++) for (int x = 0; x < 16; x++) { int s = 0; for (int j = 2; j < 15; j += 4) for (int i = 2; i < 15; i += 4) { auto c = cv.readPixelRGB(x * 15 + i, y * 15 + j); s += (c.r * 2 + c.g * 5 + c.b) >> 3; } g[y * 16 + x] = s / 16; }
  if (cmMo.see(g)) { if (!cmMoved || millis() - cmMoved > 5000) { cmMoved = millis(); cmMoves++; M5Cardputer.Speaker.tone(1800, 150); cmShot(true); } }
}
static const char* cmWhy(String& more) {
  int s = cmState; more = ""; if (!netUp()) { more = cmGuest.length() ? cmGuestNet : wifiSsid; return more.length() ? "Joining WiFi..." : "No WiFi saved"; } if (cmTry >= 0) { mj::Url u = mj::parse(cmUrl); more = "Looking in " + String(u.hasPort ? mj::TRY_PORT[cmTry] : mj::TRY_ANY[cmTry]); return "Finding the video"; }
  if (s == -401) { more = "Address: name:password@" + cmHost(cmUrl); return "It wants a login"; } if (s == mj::NEEDS_HTTPS) { more = "Turn off https on the camera"; return "https won't work"; } if (s == mj::NOT_A_PICTURE) { more = "That page isn't video"; return "No video there"; } if (s == -5) { more = "It sends progressive JPEG"; return "Can't read these"; }
  if (s <= -100) { more = "It answered with error " + String(-s); return "No video there"; } if (s == mj::NO_ANSWER) { more = "Trying again..."; return "Picture stopped"; } more = cmHost(cmUrl) + " isn't answering"; return s ? "Connected" : "Connecting...";
}
static void cmTickLive() {
#ifdef MOTHERLODE_SIM
  if (cmMine) cmMine = cmFresh; if ((!cmPause || cmShoot) && netUp() && (int32_t)(millis() - cmNextAt) >= 0) { uint32_t r = cmStep(); delay(60); cmNextAt = millis() + r; }
#endif
  static int shots = 0; if (cmFound[0]) { portENTER_CRITICAL(&cmMux); String f = cmFound; cmFound[0] = 0; portEXIT_CRITICAL(&cmMux); if (!cmGuest.length() && cmSel < (int)cmCams.size()) { cmCams[cmSel].url = f; cmSave(); } }
  if (cmMsg.length() && millis() - cmMsgAt > 2500) { cmMsg = ""; dirty = true; }
  bool pic = false; if (cmFresh) { cmFresh = false; pic = cmMine && cmState > 0 && cmPicW; if (pic) { uint32_t n = millis(); if (cmFpsAt) { float f = 1000.0f / std::max<uint32_t>(1, n - cmFpsAt); cmFps += (f - cmFps) * (cmFps ? 0.2f : 1); } cmFpsAt = n; cmAny = true; } else dirty = true; }
  if (shots != cmShots) { shots = cmShots; cmSay(cmSaved ? "Saved " + String((int)(cmSaved / 1024)) + " KB in /photos" : String("NOT saved. Check the SD card")); }
  if (pic) {
    if (cmWatch) cmLook(); char b[40]; cv.setFont(&fonts::Font0); auto put = [&](const String& s, int x, int y, uint16_t c) { cv.setTextColor(BG); cv.drawString(s, x + 1, y + 1); cv.setTextColor(c); cv.drawString(s, x, y); };
    if (cmInfo) { snprintf(b, sizeof b, "%.1f/s", cmFps); put(b, 2, 2, FG); snprintf(b, sizeof b, "%dx%d", (int)cmPicW, (int)cmPicH); put(b, 2, 12, 0xC618); if (cmZoom > 1) put(String(cmZoom) + "x", 2, 22, ACC); }
    if (cmWatch) put(cmMoves ? "WATCH " + String((int)cmMoves) : String("WATCH"), W - 60, 2, cmMoved && millis() - cmMoved < 3000 ? BAD : GOOD); if (cmPause) put("PAUSED", W - 40, 12, ACC); if (cmMsg.length()) put(cmMsg, 4, H - 10, ACC); push(); dirty = false; cmMine = false; return;
  }
  if (cmState > 0 && cmAny) { if (cmMine) cmMine = false; return; }  // the last picture stays up
  static uint32_t last = 0; if (!dirty && millis() - last < 500) return; bool mine; portENTER_CRITICAL(&cmMux); mine = cmMine || !cmDrawing; if (mine) cmMine = true; portEXIT_CRITICAL(&cmMux); if (!mine) return;
  dirty = false; last = millis(); String more; const char* t = cmWhy(more); header("Camera", 0x5E1F, cmGuest.length() ? "La Taupe" : cmSel < (int)cmCams.size() ? cmCams[cmSel].name.c_str() : ""); cv.setTextDatum(middle_center); cv.setFont(&fonts::Font4); cv.setTextColor(ACC); cv.drawString(t, W / 2, 54); cv.setFont(&fonts::Font0); cv.setTextColor(FG); cv.drawString(more.substring(0, 39), W / 2, 82); cv.setTextDatum(top_left); footer("` back"); push(); cmMine = false;
}
static void cmTick() {
  if (cmMode == CM_LIVE) { cmTickLive(); return; } if (cmGuest.length() && netUp()) { cmGo(cmGuest, prefs.getInt("cmrover", 0)); return; } if (cmMsg.length() && millis() - cmMsgAt > 3000) { cmMsg = ""; dirty = true; }
  if (!dirty) return; dirty = false;
  if (cmMode == CM_ADD) {
    header("Add a camera", 0x5E1F); static const char* L[] = {"Address", "Name", "SAVE"}; for (int i = 0; i < 3; i++) { int y = 20 + i * 16; if (i == cmField) cv.fillRect(0, y - 3, W, 15, i == 2 ? (uint16_t)0x0480 : SEL); cv.setTextColor(i == 2 ? GOOD : i == cmField ? ACC : DIM); cv.drawString(L[i], 6, y); if (i < 2) { cv.setTextColor(FG); String s = cmF[i] + (i == cmField ? "_" : ""); cv.drawString(s.length() > 29 ? "<" + s.substring(s.length() - 28) : s, 60, y); } }
    static const char* T[] = {"Like 10.0.0.60. It finds the video by", "itself. Or a full address, like", "10.0.0.60:8080/video", "Login: name:password@10.0.0.60"}; cv.setTextColor(DIM); for (int i = 0; i < 4; i++) cv.drawString(T[i], 6, 74 + i * 11); footer("Enter next   Fn+esc back"); push(); return;
  }
  char b[16]; snprintf(b, sizeof b, "%d saved", (int)cmCams.size()); header("Camera", 0x5E1F, b);
  if (cmGuest.length()) { cv.setTextColor(FG); cv.drawString("Joining the rover's WiFi...", 6, 40); }
  else if (cmCams.empty()) { static const char* L[] = {"Shows live video from:", "  an ESP32-CAM", "  a phone running a WiFi camera app", "  a Raspberry Pi, or La Taupe", "Same WiFi for both. Press a to add one"}; for (int i = 0; i < 5; i++) { cv.setTextColor(i == 4 ? ACC : FG); cv.drawString(L[i], 4, 24 + i * 14); } }
  body(); for (int r = 0; r < rowsFor(8, 12) && cmTop + r < (int)cmCams.size() && !cmGuest.length(); r++) { int i = cmTop + r, y = TOP + 2 + r * lineH(12); if (i == cmSel) cv.fillRect(0, y - 2, W, lineH(12), SEL); cv.setTextColor(FG); cv.drawString(fitPx(cmCams[i].name, 110), 4, y - up()); cv.setTextColor(DIM); cv.setTextDatum(top_right); cv.drawString(fitPx(cmHost(cmCams[i].url), 116), W - 4, y - up()); cv.setTextDatum(top_left); } cv.setFont(&fonts::Font0);
  if (cmAsk) { cv.fillRect(0, 100, W, 35, BAD); cv.setTextColor(FG); cv.drawString(("Remove " + cmCams[cmSel].name + "?").substring(0, 38), 4, 105); cv.drawString("y = yes   any other key = no", 4, 119); }
  else if (cmMsg.length()) { cv.setTextColor(ACC); cv.drawString(cmMsg, 4, 112); footer("Enter watch   a add   d remove   `"); } else footer("Enter watch   a add   d remove   `"); push();
}
static void cmCtl(const char* var, int val) { mj::Url u = mj::parse(cmUrl); httpGet("http://" + String(u.host.c_str()) + "/control?var=" + var + "&val=" + String(val)); }
static void cmKeyLive(const Key& k) {
  int nav = navCode(k); if (nav == K_ESC) { cmStop(); if (cmGuest.length()) { goHome(); return; } cmMode = CM_LIST; dirty = true; return; } mj::Url u = mj::parse(cmUrl); bool esp = u.port == 81;
  float s = 0.25f / cmZoom; int z = cmZoom; switch (nav) { case K_UP: cmCy -= s; break; case K_DOWN: cmCy += s; break; case K_LEFT: cmCx -= s; break; case K_RIGHT: cmCx += s; break; }
  switch (k.ch) {
    case '=': case '+': cmZoom = std::min(8, cmZoom * 2); break; case '-': cmZoom = std::max(1, cmZoom / 2); break;
    case 's': cmShot(false); break; case ' ': cmPause = !cmPause; cmSay(cmPause ? "Paused" : "Live"); break; case 'i': cmInfo = !cmInfo; break; case 'v': cmTurn = (cmTurn + 1) & 3; cmMo.reset(); if (cmGuest.length()) prefs.putInt("cmrover", cmTurn); else if (cmSel < (int)cmCams.size()) { cmCams[cmSel].turn = cmTurn; cmSave(); } cmSay("Turned right. It'll remember"); break;
    case 'm': cmWatch = !cmWatch; cmMo.reset(); cmMoved = 0; cmMoves = 0; cmSay(cmWatch ? "Beeps and saves if it moves" : "Watch off"); break;
    case 'l': cmLit = !cmLit; if (esp) cmCtl("led_intensity", cmLit ? 255 : 0); else if (u.port == 8080 && u.path == "/video") httpGet("http://" + String(u.user.size() ? (u.user + "@").c_str() : "") + u.host.c_str() + (cmLit ? ":8080/enabletorch" : ":8080/disabletorch")); else { cmSay("No light control on this one"); break; } cmSay(cmLit ? "Light on" : "Light off"); break;
    case '[': case ']': if (!esp) { cmSay("Set the size on the camera"); break; } { static const int V[] = {1, 6, 10, 11}; cmSizeStep = constrain(cmSizeStep + (k.ch == ']' ? 1 : cmSizeStep ? -1 : 0), 0, 3); cmCtl("framesize", V[cmSizeStep]); cmHeavy = false; cmSay("Picture size " + String(cmSizeStep + 1) + " of 4"); } break;
    case 'h': cmSay("= - zoom s photo m watch v turn l light"); break;
  }
  float e = 0.5f / cmZoom; cmCx = constrain(cmCx, e, 1 - e); cmCy = constrain(cmCy, e, 1 - e); if (nav || z != cmZoom) cmMo.reset();
}
static void cmKey(const Key& k) {
  if (cmMode == CM_LIVE) { cmKeyLive(k); return; } dirty = true; int nav = navCode(k);
  if (cmMode == CM_ADD) {
    if (k.code == K_ESC) { cmMode = CM_LIST; return; } if (k.code == K_UP) { cmField = (cmField + 2) % 3; return; } if (k.code == K_DOWN || k.code == K_TAB) { cmField = (cmField + 1) % 3; return; }
    if (k.code == K_ENTER) { if (cmField < 2) { cmField++; return; } for (auto& s : cmF) { s.trim(); s.replace("|", ""); } if (!cmF[0].length()) { cmField = 0; return; } if (cmF[0].startsWith("http://")) cmF[0] = cmF[0].substring(7); if (!cmF[1].length()) cmF[1] = "Camera " + String((int)cmCams.size() + 1); cmCams.push_back({cmF[1], cmF[0], 0}); cmSave(); cmSel = cmCams.size() - 1; cmMode = CM_LIST; cmGo(cmF[0], 0); return; }
    if (cmField > 1) return; String& t = cmF[cmField]; if (k.code == K_BKSP) { if (t.length()) t.remove(t.length() - 1); } else if (k.ch && !k.ctrl && t.length() < (cmField ? 20u : 120u)) t += k.ch; return;
  }
  if (cmAsk) { cmAsk = false; if (k.ch == 'y') { cmCams.erase(cmCams.begin() + cmSel); cmSave(); cmSel = std::max(0, std::min(cmSel, (int)cmCams.size() - 1)); } return; }
  if (nav == K_ESC) { goHome(); return; } int n = cmCams.size(), rows = rowsFor(8, 12); if (nav == K_UP) cmSel = std::max(0, cmSel - 1); if (nav == K_DOWN) cmSel = std::max(0, std::min(n - 1, cmSel + 1)); if (cmSel < cmTop) cmTop = cmSel; if (cmSel > cmTop + rows - 1) cmTop = cmSel - rows + 1;
  if (nav == K_ENTER && cmSel < n) { if (!wifiSsid.length()) cmSay("Open WiFi, pick your network first"); else cmGo(cmCams[cmSel].url, cmCams[cmSel].turn); } else if (k.ch == 'a') { if (n >= 12) cmSay("That's the most it can keep"); else { cmMode = CM_ADD; cmField = 0; cmF[0] = cmF[1] = ""; } } else if (k.ch == 'd' && cmSel < n) cmAsk = true;
}
// From the Rover app: straight to its camera, on its own WiFi.
static void cmRover(const String& ip, const String& net, const String& pass) { cmGuest = "http://" + ip + ":5002/stream"; cmGuestNet = net; cmGuestPass = pass; openByName(cmEnter); dirty = true; }
