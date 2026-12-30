// Motherlode - custom firmware for the M5Stack Cardputer ADV
// Add an app: write enter/tick/key/leave functions, then add one line to APPS[].
#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <M5Cardputer.h>  // after SD.h, so it can draw pictures from the card
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <RadioLib.h>
#include <Preferences.h>
#include <TinyGPSPlus.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <sys/time.h>
#include <time.h>
#ifndef MOTHERLODE_SIM
#include <AudioFileSourceBuffer.h>
#include <AudioFileSourceICYStream.h>
#include <AudioFileSourceID3.h>
#include <AudioFileSourceSD.h>
#include <AudioGeneratorMP3.h>
#include <AudioGeneratorWAV.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include <WebServer.h>
#include <WiFiUdp.h>
#include <driver/rmt.h>
#include <fcntl.h>
#include <freertos/stream_buffer.h>
#include <libssh_esp32.h>
#include <libssh/libssh.h>
#include <lwip/etharp.h>
#include <lwip/netif.h>
#include <lwip/sockets.h>
#include <lwip/tcpip.h>
#include <ping/ping_sock.h>
#endif
#include <math.h>
#include <algorithm>
#include <vector>
#include "text.h"

#define MOTHERLODE_VERSION "0.9.7"

// ---------- pins (Cardputer ADV) ----------
static const int SD_SCK = 40, SD_MISO = 39, SD_MOSI = 14, SD_CS = 12;
static const int GROVE_RX = 1, GROVE_TX = 2;  // Pi TXD -> G1, Pi RXD -> G2
static const uint32_t PI_BAUD = 115200;

// ---------- look ----------
static const uint16_t BG = 0x0000, PANEL = 0x18E3, FG = 0xFFFF, DIM = 0x8C71, GOOD = 0x47E8, BAD = 0xF9E7;
static uint16_t ACC = 0xFD20, SEL = 0x2145;  // accent colour and the highlighted row, chosen in Settings
static const int W = 240, H = 135, TOP = 14;

M5Canvas cv(&M5Cardputer.Display);
Preferences prefs;
static int brightness = 140;
static bool sdOk = false;
static bool dirty = true;  // set when the screen needs redrawing

// ---------- keyboard: turns the raw matrix into single key events ----------
enum { K_UP = 1, K_DOWN, K_LEFT, K_RIGHT, K_ESC, K_ENTER, K_BKSP, K_DEL, K_TAB };
struct Key {
  uint8_t code;  // one of K_*, or 0 for a plain character
  char ch;       // the character, 0 if none
  bool ctrl;
};

struct App {
  const char* name;
  uint8_t group;  // which menu group it lives in, see GROUPS
  uint16_t color;
  bool keepAwake;
  void (*enter)();
  void (*tick)();   // called every loop; draws when it needs to
  void (*key)(const Key&);
  void (*leave)();
};
extern const App APPS[];
extern const int APP_COUNT;
static int current = -1;  // -1 = menu
static int selected = 0;
static void goHome();
static bool wake();
static bool clockSet();
static bool holding = false;  // a key is being held for auto-repeat

static bool samePos(const Point2D_t& a, const Point2D_t& b) { return a.x == b.x && a.y == b.y; }

static bool translate(const Point2D_t& p, bool fn, bool shift, bool ctrl, Key& out) {
  KeyValue_t v = M5Cardputer.Keyboard.getKeyValue(p);
  uint8_t base = (uint8_t)v.value_first;
  out = {0, 0, ctrl};
  // modifiers do nothing alone
  if (p.y == 2 && p.x <= 1) return false;  // fn, shift
  if (p.y == 3 && p.x <= 2) return false;  // ctrl, opt, alt
  if (p.y == 0 && p.x == 13) { out.code = fn ? K_DEL : K_BKSP; return true; }
  if (p.y == 1 && p.x == 0) { out.code = K_TAB; return true; }
  if (p.y == 2 && p.x == 13) { out.code = K_ENTER; return true; }
  if (fn) {
    switch (base) {
      case '`': out.code = K_ESC; return true;
      case ';': out.code = K_UP; return true;
      case '.': out.code = K_DOWN; return true;
      case ',': out.code = K_LEFT; return true;
      case '/': out.code = K_RIGHT; return true;
    }
  }
  out.ch = shift ? v.value_second : v.value_first;
  return true;
}

// In apps that don't take typing, the arrow-labelled keys work without Fn.
static uint8_t navCode(const Key& k) {
  if (k.code) return k.code;
  switch (k.ch) {
    case ';': return K_UP;
    case '.': return K_DOWN;
    case ',': return K_LEFT;
    case '/': return K_RIGHT;
    case '`': return K_ESC;
  }
  return 0;
}

// ---------- drawing helpers ----------
static void header(const char* title, uint16_t color, const char* right = nullptr) {
  cv.fillScreen(BG);
  cv.fillRect(0, 0, W, TOP - 2, PANEL);
  cv.fillRect(0, 0, 4, TOP - 2, color);
  cv.setFont(&fonts::Font0);
  cv.setTextSize(1);
  cv.setTextDatum(top_left);
  cv.setTextColor(FG);
  cv.drawString(title, 9, 2);
  char buf[24];
  if (!right) {
    int n = 0;
    if (clockSet()) { time_t now = time(nullptr); struct tm t; localtime_r(&now, &t); n = strftime(buf, sizeof buf, "%H:%M  ", &t); }
    snprintf(buf + n, sizeof buf - n, "%d%%", (int)M5Cardputer.Power.getBatteryLevel());
    right = buf;
  }
  cv.setTextDatum(top_right);
  cv.setTextColor(DIM);
  cv.drawString(right, W - 4, 2);
  cv.setTextDatum(top_left);
}
static void footer(const char* text) {
  cv.setFont(&fonts::Font0);
  cv.setTextDatum(top_left);
  cv.setTextColor(DIM);
  cv.drawString(text, 4, H - 9);
}
static uint32_t lastInput = 0;
static int saverNote = 0;  // unread mesh messages, shown on the screen saver
#include "look.h"

static void muStop();
static bool mountSd() {
  if (sdOk) { File f = SD.open("/"); if (f) return true; }  // don't pull the card out from under the music
  muStop();
  SD.end();
  sdOk = SD.begin(SD_CS, SPI, 20000000) && SD.cardType() != CARD_NONE;
  if (sdOk && !SD.exists("/motherlode")) SD.mkdir("/motherlode");
  return sdOk;
}
// Some apps need the 32 KB that a lower-colour screen buffer frees up.
static bool cvLite = false, cvWantFull = false;
static void canvasLite(bool lite) {
  cvWantFull = false;
  if (lite == cvLite) return;
  cv.deleteSprite();
  cv.setColorDepth(lite ? 8 : 16);
  cvLite = lite;
  if (!cv.createSprite(W, H)) {
    cv.setColorDepth(8); cvLite = true;
    if (!cv.createSprite(W, H)) ESP.restart();
  }
  dirty = true;
}

// ================= the rest of the OS =================
#include "setup.h"
#include "net.h"
#include "app_mesh.h"
#include "app_person.h"
#include "app_bidule.h"
#include "app_music.h"

// ================= WiFi: scan, and pick your home network =================
struct Net { String ssid; int rssi, ch; bool open; };
static std::vector<Net> nets;
static int wifiTop = 0, wifiSel = 0;
enum { W_LIST, W_PASS, W_JOIN, W_DONE, W_FAIL };
static int wifiMode = W_LIST;
static bool wifiBusy = false, wifiFail = false;
static String joinSsid, joinPass;
static uint32_t joinAt = 0;
static void wifiScan() {
  wifiMode = W_LIST;
  WiFi.scanDelete();
  wifiFail = WiFi.scanNetworks(true, true) == WIFI_SCAN_FAILED;
  wifiBusy = !wifiFail;
  dirty = true;
}
static void wifiEnter() { netOff = false; nets.clear(); wifiTop = wifiSel = 0; WiFi.mode(WIFI_STA); WiFi.disconnect(); wifiScan(); }
static void wifiLeave() { WiFi.scanDelete(); joinPass = ""; wifiBusy = false; netStop(); }
static void wifiJoin() { netStart(joinSsid, joinPass); joinAt = millis(); wifiMode = W_JOIN; }
static void wifiTick() {
  if (wifiBusy) {
    int n = WiFi.scanComplete();
    if (n >= 0) {
      nets.clear();
      for (int i = 0; i < n; i++)
        nets.push_back({WiFi.SSID(i), (int)WiFi.RSSI(i), (int)WiFi.channel(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN});
      std::sort(nets.begin(), nets.end(), [](const Net& a, const Net& b) { return a.rssi > b.rssi; });
      wifiTop = wifiSel = 0;
      wifiBusy = false;
      dirty = true;
    } else if (n == WIFI_SCAN_FAILED) { wifiBusy = false; wifiFail = true; dirty = true; }
  }
  if (wifiMode == W_JOIN) {
    if (netUp()) {
      wifiSsid = joinSsid; wifiPass = joinPass;  // only saved once it works
      prefs.putString("ssid", wifiSsid); prefs.putString("pass", wifiPass);
      wifiMode = W_DONE; dirty = true;
    } else if (millis() - joinAt > 15000) { WiFi.disconnect(); wifiMode = W_FAIL; dirty = true; }
  }
  if (!dirty) return;
  dirty = false;
  char b[48];
  snprintf(b, sizeof b, wifiBusy ? "scanning..." : "%d found", (int)nets.size());
  header("WiFi (2.4 GHz)", 0x05FF, b);
  if (wifiMode != W_LIST) {
    cv.setTextColor(ACC); cv.drawString(fold(joinSsid).substring(0, 38), 6, 30);
    cv.setTextColor(FG);
    if (wifiMode == W_PASS) { cv.drawString("Type the password, then Enter", 6, 50); cv.setTextColor(DIM); cv.drawString("Fn+esc = cancel", 6, 64); inputBar(joinPass); }
    if (wifiMode == W_JOIN) cv.drawString("Connecting...", 6, 50);
    if (wifiMode == W_DONE) { cv.setTextColor(GOOD); cv.drawString("Connected and saved.", 6, 50); cv.setTextColor(FG); cv.drawString(WiFi.localIP().toString(), 6, 64); footer("Person and Bidule will use it   ` list"); }
    if (wifiMode == W_FAIL) { cv.setTextColor(BAD); cv.drawString("Couldn't connect. Wrong password?", 6, 50); footer("Enter = try again   ` list"); }
    push();
    return;
  }
  if (wifiFail) { cv.setTextColor(BAD); cv.drawString("Scan failed. Press r to retry.", 4, 40); }
  body();
  for (int r = 0; r < rowsFor(9, 12) && wifiTop + r < (int)nets.size(); r++) {
    const Net& n = nets[wifiTop + r];
    int y = TOP + 2 + r * lineH(12);
    if (wifiTop + r == wifiSel) cv.fillRect(0, y - 2, W, lineH(12), SEL);
    int len = constrain(map(n.rssi, -95, -35, 2, 36), 2, 36);
    cv.fillRect(4, y + 1, len, 6, n.rssi > -60 ? GOOD : n.rssi > -78 ? ACC : BAD);
    bool saved = n.ssid.length() && n.ssid == wifiSsid;
    cv.setTextColor(saved ? GOOD : n.ssid.length() ? FG : DIM);
    cv.drawString(n.ssid.length() ? bigText ? fitPx(fold(n.ssid), 140) : fold(n.ssid).substring(0, 16) : String("(hidden)"), 46, y - up());
    if (bigText) snprintf(b, sizeof b, "%s", n.open ? "OPEN" : ""); else snprintf(b, sizeof b, "%s ch%-2d %d", n.open ? "OPEN" : "    ", n.ch, n.rssi);
    cv.setTextDatum(top_right);
    cv.setTextColor(n.open ? BAD : DIM);
    cv.drawString(b, W - 4, y - up());
    cv.setTextDatum(top_left);
  }
  footer("Enter = join yours   r rescan   ` back");
  push();
}
static void wifiKey(const Key& k) {
  dirty = true;
  if (wifiMode == W_PASS) {
    if (k.code == K_ESC) wifiMode = W_LIST;
    else if (k.code == K_BKSP) { if (joinPass.length()) joinPass.remove(joinPass.length() - 1); }
    else if (k.code == K_ENTER) { if (joinPass.length() >= 8) wifiJoin(); }
    else if (k.ch && !k.ctrl && joinPass.length() < 63) joinPass += k.ch;
    return;
  }
  if (wifiMode != W_LIST) {
    if (navCode(k) == K_ESC) wifiMode = W_LIST;
    else if (wifiMode == W_FAIL && k.code == K_ENTER) wifiMode = W_PASS;
    return;
  }
  if (k.ch == 'r') { if (!wifiBusy) { WiFi.disconnect(); wifiScan(); } return; }
  switch (navCode(k)) {
    case K_ESC: goHome(); return;
    case K_ENTER:
      if (wifiBusy || wifiSel >= (int)nets.size() || !nets[wifiSel].ssid.length()) return;
      joinSsid = nets[wifiSel].ssid; joinPass = "";
      if (nets[wifiSel].open) wifiJoin(); else wifiMode = W_PASS;
      return;
    case K_UP: wifiSel = std::max(0, wifiSel - 1); break;
    case K_DOWN: wifiSel = std::max(0, std::min((int)nets.size() - 1, wifiSel + 1)); break;
  }
  if (wifiSel < wifiTop) wifiTop = wifiSel;
  int last = rowsFor(9, 12) - 1;
  if (wifiSel > wifiTop + last) wifiTop = wifiSel - last;
}

// ================= Pi terminal (serial over the Grove port) =================
static const int TC = 40, TR = 15;
static char term[TR][TC];
static int tx = 0, ty = 0, sx = 0, sy = 0;
static bool wrapNext = false;
static int escState = 0;  // 0 text, 1 after ESC, 2 CSI, 3 OSC, 4 skip one byte
static int par[8], npar = 0;
static uint32_t termDrawn = 0;
static void termSerial(const char* d, size_t n) { Serial1.write((const uint8_t*)d, n); }
static void (*termOut)(const char*, size_t) = termSerial;  // where typed keys go: the wire, or SSH
static void termSay(const char* s) { termOut(s, strlen(s)); }
static void termSay(char c) { termOut(&c, 1); }
static void termClear() { memset(term, ' ', sizeof term); tx = ty = 0; wrapNext = false; }
static void termScroll() {
  memmove(term[0], term[1], TC * (TR - 1));
  memset(term[TR - 1], ' ', TC);
}
static void termLF() { if (ty == TR - 1) termScroll(); else ty++; }
static void termCsi(char c) {
  int a = npar > 0 ? par[0] : 0, b = npar > 1 ? par[1] : 0, n = std::max(1, a);
  wrapNext = false;
  switch (c) {
    case 'A': ty = std::max(0, ty - n); break;
    case 'B': ty = std::min(TR - 1, ty + n); break;
    case 'C': tx = std::min(TC - 1, tx + n); break;
    case 'D': tx = std::max(0, tx - n); break;
    case 'G': tx = constrain(n - 1, 0, TC - 1); break;
    case 'd': ty = constrain(n - 1, 0, TR - 1); break;
    case 'H': case 'f':
      ty = constrain(n - 1, 0, TR - 1); tx = constrain(std::max(1, b) - 1, 0, TC - 1); break;
    case 'J':
      if (a == 0) { memset(&term[ty][tx], ' ', TC - tx); for (int r = ty + 1; r < TR; r++) memset(term[r], ' ', TC); }
      else if (a == 1) { for (int r = 0; r < ty; r++) memset(term[r], ' ', TC); memset(term[ty], ' ', tx + 1); }
      else memset(term, ' ', sizeof term);
      break;
    case 'K':
      if (a == 0) memset(&term[ty][tx], ' ', TC - tx);
      else if (a == 1) memset(term[ty], ' ', tx + 1);
      else memset(term[ty], ' ', TC);
      break;
    case 'P': {
      n = std::min(n, TC - tx);
      memmove(&term[ty][tx], &term[ty][tx + n], TC - tx - n);
      memset(&term[ty][TC - n], ' ', n);
      break;
    }
    case '@': {
      n = std::min(n, TC - tx);
      memmove(&term[ty][tx + n], &term[ty][tx], TC - tx - n);
      memset(&term[ty][tx], ' ', n);
      break;
    }
    case 's': sx = tx; sy = ty; break;
    case 'u': tx = sx; ty = sy; break;
  }
}
static void termPut(uint8_t c) {
  switch (escState) {
    case 1:
      escState = 0;
      if (c == '[') { escState = 2; npar = 0; memset(par, 0, sizeof par); }
      else if (c == ']') escState = 3;
      else if (c == '(' || c == ')') escState = 4;
      else if (c == '7') { sx = tx; sy = ty; }
      else if (c == '8') { tx = sx; ty = sy; }
      else if (c == 'c') termClear();
      return;
    case 2:
      if (c >= '0' && c <= '9') { if (!npar) npar = 1; if (par[npar - 1] < 1000) par[npar - 1] = par[npar - 1] * 10 + c - '0'; }
      else if (c == ';') { if (!npar) npar = 1; if (npar < 8) npar++; }
      else if (c >= 0x40 && c <= 0x7E) { escState = 0; termCsi(c); }
      return;
    case 3: if (c == 7) escState = 0; else if (c == 27) escState = 4; return;
    case 4: escState = 0; return;
  }
  if (c == 27) { escState = 1; return; }
  if (c == '\r') { tx = 0; wrapNext = false; return; }
  if (c == '\n') { wrapNext = false; termLF(); return; }
  if (c == 8) { if (tx) tx--; wrapNext = false; return; }
  if (c == 9) { tx = std::min(TC - 1, (tx / 8 + 1) * 8); return; }
  if (c < 32 || c == 127) return;
  if (c >= 0x80) { if (c < 0xC0) return; c = '?'; }  // one mark per non-ASCII char
  if (wrapNext) { tx = 0; termLF(); wrapNext = false; }
  term[ty][tx] = c;
  if (tx == TC - 1) wrapNext = true; else tx++;
}
static void rGiveUpPort();
static void termEnter() {
  rGiveUpPort();  // the Geiger counter uses the same socket
  termOut = termSerial;
  {
    termClear();
    for (const char* p = "Pi serial console, 115200 baud\r\nPress Enter to wake the login.\r\nOnce in: stty cols 40 rows 15\r\nG0 button = home\r\n\r\n"; *p; p++) termPut(*p);
  }
  Serial1.setRxBufferSize(4096);
  Serial1.begin(PI_BAUD, SERIAL_8N1, GROVE_RX, GROVE_TX);
}
static void termLeave() { Serial1.end(); }
static void termDraw(const char* title, const char* right);
static void termTick() {
  int budget = 2048;
  while (budget-- && Serial1.available()) { termPut(Serial1.read()); dirty = true; }
  termDraw("Pi terminal", "G0 = home");
}
static void termDraw(const char* title, const char* right) {
  if (!dirty || millis() - termDrawn < 30) return;
  dirty = false;
  termDrawn = millis();
  header(title, GOOD, right);
  cv.setTextColor(0xD7FA);
  for (int r = 0; r < TR; r++)
    for (int c = 0; c < TC; c++)
      if (term[r][c] != ' ') cv.drawChar(term[r][c], c * 6, TOP + r * 8);
  cv.fillRect(tx * 6, TOP + ty * 8 + 7, 6, 1, ACC);
  push();
}
static void termKey(const Key& k) {
  switch (k.code) {
    case K_UP: termSay("\x1b[A"); return;
    case K_DOWN: termSay("\x1b[B"); return;
    case K_RIGHT: termSay("\x1b[C"); return;
    case K_LEFT: termSay("\x1b[D"); return;
    case K_ESC: termSay((char)27); return;
    case K_ENTER: termSay('\r'); return;
    case K_BKSP: termSay((char)127); return;
    case K_DEL: termSay("\x1b[3~"); return;
    case K_TAB: termSay('\t'); return;
  }
  if (!k.ch) return;
  if (k.ctrl && isalpha((uint8_t)k.ch)) termSay((char)(k.ch & 0x1F));
  else termSay(k.ch);
}

#include "app_ssh.h"
#include "app_gps.h"
#include "app_remote.h"
#include "app_files.h"
#include "app_handy.h"
#include "app_ble.h"
#include "app_games.h"
#include "app_field.h"
#include "app_cave.h"
#include "app_rad.h"
#include "app_radar.h"
#include "app_studs.h"
#include "app_camera.h"
#include "app_sky.h"
#include "app_tracker.h"
#include "app_library.h"
#include "app_desk.h"
#include "app_codes.h"
#include "app_studio.h"
#include "app_map.h"
#include "app_minerals.h"
#include "app_rover.h"
#include "app_piface.h"
#include "app_phone.h"
#include "app_update.h"
#include "app_test.h"

// ================= Notes (saved to /motherlode/notes.txt) =================
static const char* NOTES = "/motherlode/notes.txt";
static std::vector<String> notes;
static String draft;  // survives leaving the app
static int noteBack = 0;
static const char* noteMsg = "";
static void noteAddLine(const String& s) {
  wrapText(notes, "> " + s, 39);
  while (notes.size() > 200) notes.erase(notes.begin());
}
static void noteLoad() {
  notes.clear();
  noteBack = 0;
  noteMsg = "";
  if (!mountSd()) { noteMsg = "No SD card (FAT32)"; return; }
  File f = SD.open(NOTES, FILE_READ);
  if (!f) return;
  bool partial = f.size() > 4096;
  if (partial) { f.seek(f.size() - 4096); f.readStringUntil('\n'); }
  while (f.available()) { String s = f.readStringUntil('\n'); s.trim(); if (s.length()) noteAddLine(s); }
  f.close();
}
static bool noteSave() {
  if (!sdOk && !mountSd()) return false;
  File f = SD.open(NOTES, FILE_APPEND);
  if (!f) { sdOk = false; return false; }
  size_t n = f.println(draft);
  f.close();
  return n == draft.length() + 2;
}
static void noteTick() {
  if (!dirty) return;
  dirty = false;
  header("Notes", 0xFFE0, *noteMsg ? noteMsg : nullptr);
  int rows = rowsFor(11, 9), end = (int)notes.size() - noteBack, start = std::max(0, end - rows);
  cv.setTextColor(FG);
  body();
  for (int i = start; i < end; i++) cv.drawString(notes[i], 0, TOP + (i - start) * lineH(9));
  cv.setFont(&fonts::Font0);
  if (notes.empty()) { cv.setTextColor(DIM); cv.drawString("Type a line, Enter saves it to SD.", 4, 40); cv.drawString("Fn+up/down scroll   Fn+esc back", 4, 54); }
  inputBar(draft);
  push();
}
static void noteKey(const Key& k) {
  dirty = true;
  switch (k.code) {
    case K_ESC: goHome(); return;
    case K_UP: noteBack = std::min(noteBack + 1, std::max(0, (int)notes.size() - rowsFor(11, 9))); return;
    case K_DOWN: noteBack = std::max(0, noteBack - 1); return;
    case K_BKSP: if (draft.length()) draft.remove(draft.length() - 1); return;
    case K_ENTER:
      if (!draft.length()) return;
      if (noteSave()) { noteAddLine(draft); draft = ""; noteBack = 0; noteMsg = "saved"; }
      else noteMsg = "NOT SAVED - check SD";  // keep the draft so nothing is lost
      return;
  }
  if (k.ch && !k.ctrl && draft.length() < 400) { draft += k.ch; noteMsg = ""; }
}

// ================= Level =================
static float lx = 0, ly = 0, zx = 0, zy = 0;
static bool flipX, flipY, swapXY, imuOk, lvlFirst;
static uint32_t lvlLast = 0;
static void lvlEnter() {
  imuOk = M5.Imu.isEnabled();
  lvlFirst = true;
  flipX = prefs.getBool("lfx", false); flipY = prefs.getBool("lfy2", false); swapXY = prefs.getBool("lsw", false);
  zx = prefs.getFloat("lzx", 0); zy = prefs.getFloat("lzy", 0);
}
static void lvlTick() {
  if (millis() - lvlLast < 33) return;
  lvlLast = millis();
  if (!imuOk) {
    if (dirty) { dirty = false; header("Level", 0xF81F); cv.setTextColor(BAD); cv.drawString("Motion sensor not found", 4, 40); footer("` back"); push(); }
    return;
  }
  float ax, ay, az;
  if (!M5.Imu.getAccel(&ax, &ay, &az)) return;
  float px = atan2f(ax, sqrtf(ay * ay + az * az)) * 57.2958f;
  float py = atan2f(ay, sqrtf(ax * ax + az * az)) * 57.2958f;
  float s = lvlFirst ? 1.0f : 0.15f;  // smoothing
  lvlFirst = false;
  lx += (px - lx) * s; ly += (py - ly) * s;
  float x = lx - zx, y = zy - ly;  // measured on a real ADV: +x points right, +y to the top edge. The bubble goes to the high side
  if (swapXY) std::swap(x, y);
  if (flipX) x = -x;
  if (flipY) y = -y;
  bool ok = fabsf(x) < 0.3f && fabsf(y) < 0.3f;
  header("Level", 0xF81F);
  int cx = 64, cy = 68, R = 48;
  cv.drawCircle(cx, cy, R, DIM); cv.drawCircle(cx, cy, 13, ok ? GOOD : DIM);
  cv.drawFastHLine(cx - R, cy, 2 * R, PANEL); cv.drawFastVLine(cx, cy - R, 2 * R, PANEL);
  float bx = x * 4, by = y * 4, d = sqrtf(bx * bx + by * by);
  if (d > R - 10) { bx *= (R - 10) / d; by *= (R - 10) / d; }
  cv.fillCircle(cx + (int)bx, cy + (int)by, 9, ok ? GOOD : ACC);
  char b[24];
  cv.setFont(&fonts::Font4);
  cv.setTextColor(ok ? GOOD : FG);
  snprintf(b, sizeof b, "X %+.1f", x); cv.drawString(b, 130, 34);
  snprintf(b, sizeof b, "Y %+.1f", y); cv.drawString(b, 130, 66);
  cv.setFont(&fonts::Font0);
  cv.setTextColor(DIM);
  cv.drawString("degrees", 130, 94);
  footer("Enter zero  r reset  x/y flip  s swap");
  push();
}
static void lvlKey(const Key& k) {
  if (navCode(k) == K_ESC) { goHome(); return; }
  if (k.code == K_ENTER) { zx = lx; zy = ly; }
  else if (k.ch == 'r') zx = zy = 0;
  else if (k.ch == 'x') flipX = !flipX;
  else if (k.ch == 'y') flipY = !flipY;
  else if (k.ch == 's') swapXY = !swapXY;
  else return;
  prefs.putBool("lfx", flipX); prefs.putBool("lfy2", flipY); prefs.putBool("lsw", swapXY);
  prefs.putFloat("lzx", zx); prefs.putFloat("lzy", zy);
}

// ================= Spectrum =================
static const int FN = 512, BARS = 30;
static int16_t pcm[FN];
static float re[FN], im[FN], barv[BARS], peakv[BARS];
static int gain = 0;  // dB
static bool micOk = false;
static void fft() {
  for (int i = 1, j = 0; i < FN; i++) {
    int bit = FN >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
  }
  for (int len = 2; len <= FN; len <<= 1) {
    float a = -2 * (float)M_PI / len, wr = cosf(a), wi = sinf(a);
    for (int i = 0; i < FN; i += len) {
      float cr = 1, ci = 0;
      for (int k = 0; k < len / 2; k++) {
        int p = i + k, q = p + len / 2;
        float tr = re[q] * cr - im[q] * ci, ti = re[q] * ci + im[q] * cr;
        re[q] = re[p] - tr; im[q] = im[p] - ti; re[p] += tr; im[p] += ti;
        float n = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = n;
      }
    }
  }
}
static void specEnter() {
  memset(barv, 0, sizeof barv); memset(peakv, 0, sizeof peakv);
  muStop();
  M5Cardputer.Speaker.end();  // speaker and mic share the audio chip
  micOk = M5Cardputer.Mic.begin();
}
static void specLeave() { while (M5Cardputer.Mic.isRecording()) delay(1); M5Cardputer.Mic.end(); M5Cardputer.Speaker.begin(); }
static void specTick() {
  if (!micOk) {
    if (dirty) { dirty = false; header("Spectrum", BAD); cv.setTextColor(BAD); cv.drawString("Mic didn't start", 4, 40); footer("` back"); push(); }
    return;
  }
  if (!M5Cardputer.Mic.record(pcm, FN, 16000)) return;
  while (M5Cardputer.Mic.isRecording()) delay(1);
  float mean = 0;
  for (int i = 0; i < FN; i++) mean += pcm[i];
  mean /= FN;
  for (int i = 0; i < FN; i++) { re[i] = (pcm[i] - mean) / 32768.0f * (0.5f - 0.5f * cosf(2 * (float)M_PI * i / (FN - 1))); im[i] = 0; }
  fft();
  header("Spectrum", BAD);
  int lo = 2;
  for (int b = 0; b < BARS; b++) {
    int hi = std::max(lo + 1, (int)(2 * powf(FN / 4.0f, (b + 1) / (float)BARS)));
    float m = 0;
    for (int i = lo; i < hi && i < FN / 2; i++) m = std::max(m, re[i] * re[i] + im[i] * im[i]);
    lo = hi;
    float db = 10 * log10f(m / (FN * FN / 16.0f) + 1e-12f) + gain;  // 0 dB = full-scale tone
    float v = constrain((db + 80) / 70.0f, 0.0f, 1.0f);
    barv[b] = v > barv[b] ? v : std::max(v, barv[b] - 0.06f);
    peakv[b] = std::max(barv[b], peakv[b] - 0.012f);
    int h = barv[b] * 104, x = b * 8, y0 = H - 12;
    cv.fillRect(x, y0 - h, 7, h, cv.color565(60 + 195 * barv[b], 220 - 160 * barv[b], 255 - 90 * b / BARS));
    cv.fillRect(x, y0 - (int)(peakv[b] * 104) - 2, 7, 1, FG);
  }
  char t[48];
  snprintf(t, sizeof t, ";/. gain %+d dB   ` back", gain);
  footer(t);
  push();
}
static void specKey(const Key& k) {
  switch (navCode(k)) {
    case K_ESC: goHome(); return;
    case K_UP: gain = std::min(40, gain + 5); break;
    case K_DOWN: gain = std::max(-20, gain - 5); break;
  }
}

// ================= System =================
static uint32_t sysLast = 0;
static bool crashed = false;  // did the last run end in a crash?
static int setPage = 0, setSel = 0;
static void sysEnter() { mountSd(); sysLast = 0; }
static void setupTick() {
  header("Settings: setup", ACC, "2/2");
  String v[] = {region < 0 ? String("not chosen") : String(REGIONS[region].name), ZONES[zone].name, declination == DECL_UNSET ? String("not set") : declStr(declination)};
  static const char* L[] = {"Radio region", "Time zone", "Compass error"};
  static const char* T[][2] = {{"Sets the legal frequency for Mesh.", "Restart after changing it."}, {"Used by the clock and your logs.", ""}, {"Look up \"magnetic declination\" for your", "area. Cave maps use it. W = west."}};
  for (int i = 0; i < 3; i++) {
    int y = 22 + i * 18; if (i == setSel) cv.fillRect(0, y - 4, W, 16, SEL);
    cv.setTextColor(i == setSel ? ACC : DIM); cv.drawString(L[i], 6, y); cv.setTextColor(FG); cv.drawString("< " + v[i] + " >", 100, y);
  }
  cv.setTextColor(DIM); cv.drawString(T[setSel][0], 6, 84); cv.drawString(T[setSel][1], 6, 95);
  footer("; . pick  , / change  Tab look  ` back");
  push();
}
static void setupKey(const Key& k) {
  int n = navCode(k), d = n == K_RIGHT ? 1 : n == K_LEFT ? -1 : 0;
  if (n == K_UP) setSel = (setSel + 2) % 3;
  if (n == K_DOWN) setSel = (setSel + 1) % 3;
  if (!d) return;
  if (setSel == 0) { region = region < 0 ? 0 : (region + d + REGION_N) % REGION_N; prefs.putInt("region", region); }
  if (setSel == 1) { zone = (zone + d + ZONE_N) % ZONE_N; prefs.putInt("zone", zone); zoneApply(); }
  if (setSel == 2) { declination = declination == DECL_UNSET ? 0 : constrain(declination + d, -90, 90); prefs.putInt("decl", declination); }
}
static void setTick() { if (!dirty) return; dirty = false; if (setPage) setupTick(); else lookTick(); }
static void setKey(const Key& k) {
  dirty = true;
  if (k.code == K_TAB) setPage ^= 1;
  else if (navCode(k) == K_ESC) goHome();
  else if (setPage) setupKey(k); else lookKey(k);
}
static void sysTick() {
  if (!dirty && millis() - sysLast < 1000) return;
  dirty = false;
  sysLast = millis();
  header("System", DIM);
  char b[64];
  int y = TOP + 1;
  auto line = [&](const char* k, const char* v) {
    cv.setTextColor(DIM); cv.drawString(k, 6, y);
    cv.setTextColor(FG); cv.drawString(v, 84, y);
    y += 12;
  };
  line("Firmware", crashed ? "Motherlode " MOTHERLODE_VERSION " (restarted: crash)" : "Motherlode " MOTHERLODE_VERSION);
  snprintf(b, sizeof b, "%d%%  %.2f V", (int)M5Cardputer.Power.getBatteryLevel(), M5Cardputer.Power.getBatteryVoltage() / 1000.0f);
  line("Battery", b);
  snprintf(b, sizeof b, "%u KB, lowest %u", (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMinFreeHeap() / 1024)); line("Memory", b);
  if (sdOk) snprintf(b, sizeof b, "%u MB", (unsigned)(SD.cardSize() >> 20)); else snprintf(b, sizeof b, "none");
  line("SD card", b);
  line("Motion", M5.Imu.isEnabled() ? "OK" : "not found");
  uint32_t s = millis() / 1000;
  snprintf(b, sizeof b, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
  line("Uptime", b);
  cv.setTextColor(DIM); cv.drawString("Brightness", 6, y);
  cv.drawRect(84, y, 130, 8, DIM); cv.fillRect(84, y, 130 * brightness / 255, 8, ACC);
  y += 13;
  cv.setTextColor(DIM); cv.drawString("Volume", 6, y - 1);
  cv.drawRect(84, y - 1, 130, 8, DIM); cv.fillRect(84, y - 1, 130 * volume / 255, 8, GOOD);
  footer(", / light   ; . volume   ` back");
  push();
}
static void sysKey(const Key& k) {
  int step = 0;
  switch (navCode(k)) {
    case K_ESC: goHome(); return;
    case K_UP: setVolume(volume + 15); M5Cardputer.Speaker.tone(880, 80, 3); return;  // so you hear what you're changing
    case K_DOWN: setVolume(volume - 15); M5Cardputer.Speaker.tone(880, 80, 3); return;
    case K_LEFT: step = -20; break;
    case K_RIGHT: step = 20; break;
    default: return;
  }
  brightness = constrain(brightness + step, 20, 255);
  M5Cardputer.Display.setBrightness(brightness);
  prefs.putInt("bright", brightness);
  dirty = true;
}

// ================= app list =================
static void nop() {}
const App APPS[] = {
    {"Mesh", 3, 0x07F9, false, meshEnter, meshTick, meshKey, meshLeave},
    {"SSH", 3, GOOD, true, sshEnter, sshTick, sshKey, sshLeave},
    {"Bidule", 6, 0x07FF, true, biEnter, biTick, biKey, biLeave},
    {"Map", 1, 0x97E0, true, mpEnter, mpTick, mpKey, mpLeave},
    {"GPS", 1, 0x97E0, true, gpsEnter, gpsTick, gpsKey, nop},
    {"Prospect", 1, 0xDD24, true, plEnter, plTick, plKey, plLeave},
    {"Shaft", 1, 0x9CD3, true, dpEnter, dpTick, dpKey, dpLeave},
    {"Cave", 1, 0xA534, false, cvEnter, cvTick, cvKey, nop},
    {"Rad map", 1, 0xFFE0, true, radEnter, radTick, radKey, radLeave},
    {"Minerals", 1, 0xDD24, false, mnEnter, mnTick, mnKey, nop},
    {"Camera", 6, 0x5E1F, true, cmEnter, cmTick, cmKey, cmLeave},
    {"Rover", 6, 0xC618, true, rvEnter, rvTick, rvKey, rvLeave},
    {"Phone map", 1, 0x7E5F, true, phEnter, phTick, phKey, phLeave},
    {"Music", 5, 0xFC9F, false, muEnter, muTick, muKey, muLeave},
    {"Remote", 6, 0xFBE0, false, irEnter, irTick, irKey, irLeave},
    {"Notes", 4, 0xFFE0, false, noteLoad, noteTick, noteKey, nop},
    {"Calc", 4, 0xFD20, false, nop, caTick, caKey, nop},
    {"Pi Face", 6, 0x07FF, true, pfEnter, pfTick, pfKey, pfLeave},
    {"Weather", 1, 0x5E1F, false, wxEnter, wxTick, wxKey, wxLeave},
    {"Person", 2, 0xFB56, true, finEnter, finTick, finKey, finLeave},
    {"BT Keys", 6, 0x5E1F, true, kbEnter, kbTick, kbKey, kbLeave},
    {"Pi Term", 3, GOOD, true, termEnter, termTick, termKey, termLeave},
    {"Network", 3, 0x05FF, false, lanEnter, lanTick, lanKey, lanLeave},
    {"Files", 4, 0xFFE0, false, fEnter, fTick, fKey, nop},
    {"Share", 3, 0x5E1F, true, shEnter, shTick, shKey, shLeave},
    {"Clock", 4, FG, true, clEnter, clTick, clKey, clLeave},
    {"Record", 5, BAD, true, recEnter, recTick, recKey, recLeave},
    {"Games", 5, 0xA81F, true, gmEnter, gmTick, gmKey, gmLeave},
    {"Library", 1, 0x9E7F, false, lbEnter, lbTick, lbKey, lbLeave},
    {"Sun and moon", 1, 0xFE8C, true, skEnter, skTick, skKeyDown, nop},
    {"Tracker check", 2, 0xF9A6, true, tkEnter, tkTick, tkKey, tkLeave},
    {"To-do", 4, 0xFFE0, false, tdEnter, tdTick, tdKey, nop},
    {"Calendar", 4, 0xF9A6, false, cdEnter, cdTick, cdKey, cdLeave},
    {"Contacts", 4, 0x97E0, false, ctEnter, ctTick, ctKey, ctLeave},
    {"QR code", 4, FG, true, qrEnter, qrTick, qrKey, nop},
    {"Units", 4, 0xFD20, false, nop, ucTick, ucKey, nop},
    {"Login codes", 4, GOOD, false, otEnter, otTick, otKey, otLeave},
    {"Tuner", 5, 0xFC9F, true, tnEnter, tnTick, tnKey, tnLeave},
    {"Sketch", 4, 0xF81F, true, drEnter, drTick, drKey, drLeave},
    {"Studs", 2, 0xC48C, true, sdEnter, sdTick, sdKey, sdLeave},
    {"Level", 2, 0xF81F, true, lvlEnter, lvlTick, lvlKey, nop},
    {"Spectrum", 2, BAD, true, specEnter, specTick, specKey, specLeave},
    {"Torch", 1, FG, true, toEnter, toTick, toKey, toLeave},
    {"BT Scan", 2, 0x5E1F, false, bsEnter, bsTick, bsKey, bsLeave},
    {"WiFi", 3, 0x05FF, false, wifiEnter, wifiTick, wifiKey, wifiLeave},
    {"Settings", 7, 0xFD20, false, nop, setTick, setKey, nop},
    {"Update", 7, GOOD, true, upEnter, upTick, upKey, upLeave},
    {"Self Test", 7, GOOD, true, stEnter, stTick, stKey, stLeave},
    {"System", 7, DIM, false, sysEnter, sysTick, sysKey, nop},
};
const int APP_COUNT = sizeof(APPS) / sizeof(APPS[0]);

static uint8_t ord[sizeof(APPS) / sizeof(APPS[0])];  // menu position -> app
static void ordLoad() {  // saved by name, so an update that adds apps doesn't scramble it
  String s = prefs.getString("order", ""); int n = 0; bool used[sizeof(APPS) / sizeof(APPS[0])] = {false};
  while (s.length()) { int c = s.indexOf(','); if (c < 0) break; String nm = s.substring(0, c); s = s.substring(c + 1); for (int i = 0; i < APP_COUNT; i++) if (!used[i] && nm == APPS[i].name) { ord[n++] = i; used[i] = true; break; } }
  for (int i = 0; i < APP_COUNT; i++) if (!used[i]) ord[n++] = i;
}
static void ordSave() { String s; for (uint8_t i : ord) s += String(APPS[i].name) + ","; prefs.putString("order", s); }
// The menu opens on groups. 0 is the apps you used last and the end one is everything.
static const struct { const char* name; uint16_t color; } GROUPS[] = {{"Recent", 0xFFFF}, {"Outdoors", 0x97E0}, {"Find", 0xFB56}, {"Connect", 0x07F9}, {"Desk", 0xFFE0}, {"Media", 0xFC9F}, {"Gadgets", 0x5E1F}, {"System", 0xFD20}, {"All apps", 0x8C71}};
static const int GRP_N = sizeof(GROUPS) / sizeof(GROUPS[0]); static int mGrp = -1, mGrpSel = 1; static String mRecent;  // mGrp -1 = showing the groups
static std::vector<uint8_t> menuList(int g) {  // positions in ord
  std::vector<uint8_t> v; if (g) { for (int i = 0; i < APP_COUNT; i++) if (g == GRP_N - 1 || APPS[ord[i]].group == g) v.push_back(i); return v; }
  String s = mRecent; while (s.length()) { int c = s.indexOf(','); if (c < 0) break; String nm = s.substring(0, c); s = s.substring(c + 1); for (int i = 0; i < APP_COUNT; i++) if (nm == APPS[ord[i]].name) v.push_back(i); } return v;
}
static void menuUsed(int i) { String nm = String(APPS[i].name) + ",", o = nm, s = mRecent; for (int n = 1; n < 9 && s.length();) { int c = s.indexOf(','); if (c < 0) break; String t = s.substring(0, c + 1); s = s.substring(c + 1); if (t != nm) { o += t; n++; } } if (o != mRecent) { mRecent = o; prefs.putString("recent", o); } }
static void openApp(int i) { menuUsed(i); current = i; dirty = true; holding = false; APPS[i].enter(); }
static void openByName(void (*enter)()) { goHome(); for (int i = 0; i < APP_COUNT; i++) if (APPS[ord[i]].enter == enter) { selected = i; openApp(ord[i]); return; } }
static void openSsh() { openByName(sshEnter); }
static void goHome() {
  if (current >= 0) APPS[current].leave();
  current = -1;
  cvWantFull = cvLite;
  holding = false;
  dirty = true;
}

// ================= menu =================
static void menuTile(int c, int r, const char* name, uint16_t color, bool sel, int badge) {
  int tw = bigText ? 116 : 76, x = 3 + c * (tw + 3), y = TOP + 1 + r * 36, tx = x + (bigText ? 14 : 26), room = x + tw - 1 - tx; String a = name, b;
  cv.fillRoundRect(x, y, tw, 33, 6, sel ? color : PANEL);
  if (bigText) { cv.fillRoundRect(x + 4, y + 6, 5, 21, 2, sel ? BG : color); cv.setFont(&fonts::DejaVu18); }
  else { cv.setTextDatum(middle_center); cv.setTextColor(sel ? BG : color); cv.setFont(&fonts::Font4); cv.drawString(a.substring(0, 1), x + 13, y + 18); cv.setFont(&fonts::Font0); }
  int sp = a.lastIndexOf(' '); if (cv.textWidth(a.c_str()) > room && sp > 0) { b = a.substring(sp + 1); a = a.substring(0, sp); if (bigText) cv.setFont(&fonts::DejaVu12); }
  cv.setTextColor(sel ? BG : FG); cv.setTextDatum(middle_left); int d = b.length() ? bigText ? 7 : 5 : 0; cv.drawString(fitPx(a, room), tx, y + 17 - d); if (d) cv.drawString(fitPx(b, room), tx, y + 17 + d); cv.setFont(&fonts::Font0);
  if (badge) { char t[8]; snprintf(t, sizeof t, "%d", std::min(99, badge)); cv.fillCircle(x + tw - 9, y + 8, 7, BAD); cv.setTextColor(FG); cv.setTextDatum(middle_center); cv.drawString(t, x + tw - 8, y + 9); } cv.setTextDatum(top_left);
}
static void menuTick() {
  static uint32_t last = 0;
  if (!dirty && millis() - last < 5000) return;
  dirty = false; last = millis(); int cols = bigText ? 2 : 3, page = cols * 3; char b[48];
  if (mGrp < 0) {
    header(muPlaying ? "Motherlode  >" : "Motherlode", ACC); int top = mGrpSel / page * page; for (int p = top; p < GRP_N && p < top + page; p++) menuTile((p - top) % cols, (p - top) / cols, GROUPS[p].name, GROUPS[p].color, p == mGrpSel, p == 3 ? meshUnread : 0);
    if (bigText) { snprintf(b, sizeof b, "Enter open, or type an app's name  %d/%d", mGrpSel / page + 1, (GRP_N + page - 1) / page); footer(b); } else footer("Enter open, or type an app's name"); push(); return;
  }
  header((String(GROUPS[mGrp].name) + (muPlaying ? "  >" : "")).c_str(), GROUPS[mGrp].color); auto v = menuList(mGrp); int at = 0; for (int i = 0; i < (int)v.size(); i++) if (v[i] == selected) at = i; int top = at / page * page;
  for (int p = top; p < (int)v.size() && p < top + page; p++) { const App& a = APPS[ord[v[p]]]; menuTile((p - top) % cols, (p - top) / cols, a.name, a.color, p == at, a.enter == meshEnter ? meshUnread : 0); }
  if (v.empty()) { cv.setTextColor(DIM); cv.drawString("The apps you use last show up here.", 6, 50); } int pages = ((int)v.size() + page - 1) / page; if (pages > 1) snprintf(b, sizeof b, "Enter open   ` groups            %d/%d", at / page + 1, pages); else strcpy(b, "Enter open   ` groups"); footer(b); push();
}
static void menuGo(int g) { mGrp = mGrpSel = g; auto v = menuList(g); if (v.size() && std::find(v.begin(), v.end(), (uint8_t)selected) == v.end()) selected = v[0]; if (!g && v.size()) selected = v[0]; }
static void menuKey(const Key& k) {
  dirty = true; int cols = bigText ? 2 : 3, page = cols * 3;
  static String typed; static uint32_t typedAt = 0;  // type the first letters of an app to jump to it, from anywhere in the menu
  bool more = typed.length() && millis() - typedAt < 1200;
  if (isalpha((uint8_t)k.ch) || (more && (k.ch == ' ' || k.ch == '-'))) {
    if (!more) typed = "";
    typedAt = millis(); typed += (char)tolower(k.ch);
    for (int t = 0; t < 2; t++) {
      for (int i = 0; i < APP_COUNT; i++) if (!strncasecmp(APPS[ord[i]].name, typed.c_str(), typed.length())) { selected = i; if (mGrp != GRP_N - 1) mGrp = mGrpSel = APPS[ord[i]].group; return; }
      typed = String((char)tolower(k.ch));
    }
    typed = ""; return;
  }
  typed = ""; int n = navCode(k), step = n == K_LEFT ? -1 : n == K_RIGHT ? 1 : n == K_UP ? -cols : n == K_DOWN ? cols : 0, num = k.ch >= '1' && k.ch <= '9' ? k.ch - '1' : -1;
  if (mGrp < 0) { int g = mGrpSel + step; if (num >= 0 && num < page) { int p = mGrpSel / page * page + num; if (p < GRP_N) menuGo(p); return; } if (g >= 0 && g < GRP_N) mGrpSel = g; if (n == K_ENTER) menuGo(mGrpSel); return; }
  if (n == K_ESC || n == K_BKSP) { mGrp = -1; return; } auto v = menuList(mGrp); if (v.empty()) return; int at = 0; for (int i = 0; i < (int)v.size(); i++) if (v[i] == selected) at = i;
  if (num >= 0) { int p = at / page * page + num; if (num < page && p < (int)v.size()) { selected = v[p]; openApp(ord[selected]); } return; } if (n == K_ENTER) { selected = v[at]; openApp(ord[selected]); return; }
  int to = at + step; if (!step || to < 0 || to >= (int)v.size()) return; int from = v[at], dst = v[to];
  if (k.ctrl && mGrp) { uint8_t a = ord[from]; int d = dst > from ? 1 : -1; for (int i = from; i != dst; i += d) ord[i] = ord[i + d]; ord[dst] = a; ordSave(); }  // Ctrl + arrows carries the app along
  selected = dst;
}

// ================= main =================
static bool wake() {  // returns true if this input only woke the screen
  lastInput = millis();
  if (!dimmed) return false;
  dimmed = screenOff = false;
  M5Cardputer.Display.setBrightness(brightness);
  if (fMode == 2) fMode = 0;  // the saver drew over the picture
  dirty = true;
  return true;
}
static void sendKey(const Key& k) {
  if (tmRing) { tmRing = false; noteBar = ""; dirty = true; return; }  // any key silences the timer
  if (current < 0) menuKey(k); else APPS[current].key(k);
}

static void pollKeys() {
  static std::vector<Point2D_t> prev;
  static Point2D_t held;
  static uint32_t repeatAt = 0;
  std::vector<Point2D_t> now = M5Cardputer.Keyboard.keyList();
  bool fn = false, shift = false, ctrl = false, heldDown = false;
  for (auto& p : now) {
    if (p.y == 2 && p.x == 0) fn = true;
    if (p.y == 2 && p.x == 1) shift = true;
    if (p.y == 3 && p.x == 0) ctrl = true;
    if (holding && samePos(p, held)) heldDown = true;
  }
  if (current >= 0 && APPS[current].enter == stEnter && stStep == ST_KEYS) { if (now.size() != prev.size()) wake(); prev = now; holding = false; return; }  // every key is just a key here
  if (current >= 0 && APPS[current].enter == kbEnter) {  // the Bluetooth keyboard wants every press and release
    if (now.size() != prev.size()) wake();
    kbRaw(now); prev = now; holding = false;
    return;
  }
  // opt: tap it to turn the magnifier on or off, hold it with the arrows to look around
  static bool optDown = false, optUsed = false;
  bool opt = false;
  for (auto& p : now) if (p.y == 3 && p.x == 1) opt = true;
  if (opt && !optDown) optUsed = wake() || now.size() > 1;
  if (!opt && optDown && !optUsed) { zoomOn = !zoomOn; push(); }
  optDown = opt;
  if (!heldDown) holding = false;
  Key k;
  for (auto& p : now) {
    bool isNew = true;
    for (auto& q : prev) if (samePos(p, q)) isNew = false;
    if (!isNew || (p.y == 3 && p.x == 1)) continue;
    if (wake()) { optUsed = true; continue; }
    if (opt) {
      optUsed = true;
      char c = M5Cardputer.Keyboard.getKeyValue(p).value_first; int ox = zoomX, oy = zoomY;
      if (c == ',') zoomX -= 40; if (c == '/') zoomX += 40; if (c == ';') zoomY -= 34; if (c == '.') zoomY += 34;
      zoomX = constrain(zoomX, 0, W / 2); zoomY = constrain(zoomY, 0, H - H / 2 - 1);
      if (zoomOn && (ox != zoomX || oy != zoomY)) push();
      if (zoomOn && strchr(",/;.", c)) continue;
    }
    if (translate(p, fn, shift, ctrl, k)) { held = p; holding = true; repeatAt = millis() + 450; sendKey(k); }  // sendKey may cancel the hold
  }
  prev = now;
  if (holding && (int32_t)(millis() - repeatAt) >= 0) {
    repeatAt = millis() + 60;
    lastInput = millis();
    // Enter never auto-repeats, so holding it can't open and re-trigger things
    if (translate(held, fn, shift, ctrl, k) && k.code != K_ENTER && k.code != K_ESC && k.ch != '`') sendKey(k);
  }
}

void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  Serial.begin(115200);
#ifndef MOTHERLODE_SIM
  esp_reset_reason_t why = esp_reset_reason();
  crashed = why == ESP_RST_PANIC || why == ESP_RST_TASK_WDT || why == ESP_RST_INT_WDT || why == ESP_RST_WDT;
#endif
  prefs.begin("motherlode", false);
  brightness = constrain(prefs.getInt("bright", 140), 20, 255);
  M5Cardputer.Display.setRotation(0);  // newer M5GFX is already landscape at 0; older versions need 1
  if (M5Cardputer.Display.width() < M5Cardputer.Display.height()) M5Cardputer.Display.setRotation(1);
  M5Cardputer.Display.setBrightness(brightness);
  volume = constrain((int)prefs.getInt("vol", 120), 0, 255);
  M5Cardputer.Speaker.setVolume(volume);
  setupLoad();
  lookLoad();
  ordLoad(); mRecent = prefs.getString("recent", "");
  cv.setColorDepth(16);
  if (!cv.createSprite(W, H)) {
    M5Cardputer.Display.print("Out of memory");
    while (true) delay(1000);
  }
  pinMode(LORA_CS, OUTPUT);  // the cap shares the SD card's wires: keep it off the bus
  digitalWrite(LORA_CS, HIGH);
  wifiSsid = prefs.getString("ssid", ""); wifiPass = prefs.getString("pass", "");
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  mountSd();
#ifndef MOTHERLODE_SIM
  if (crashed) crashReport(why);
#endif
  upBooted();
  bool pic = false;  // your own boot picture, if there is one
#ifndef MOTHERLODE_SIM
  cv.fillScreen(BG);
  if (sdOk && SD.exists("/motherlode/boot.png")) pic = cv.drawPngFile(SD, "/motherlode/boot.png", 0, 0, W, H, 0, 0, 0.0f, 0.0f, middle_center);
  else if (sdOk && SD.exists("/motherlode/boot.jpg")) pic = cv.drawJpgFile(SD, "/motherlode/boot.jpg", 0, 0, W, H, 0, 0, 0.0f, 0.0f, middle_center);
#endif
  if (pic) { push(); delay(1800); }
  cv.fillScreen(BG);
  cv.setTextDatum(middle_center);
  cv.setFont(&fonts::Font4);
  cv.setTextColor(ACC);
  cv.drawString("MOTHERLODE", W / 2, 54);
  cv.drawFastHLine(W / 2 - 50, 70, 100, DIM);
  cv.setFont(&fonts::Font0);
  cv.setTextColor(DIM);
  cv.drawString("v" MOTHERLODE_VERSION "   by Jay & Claude", W / 2, 84);
  if (upMsg.length()) { cv.setTextColor(GOOD); cv.drawString(upMsg, W / 2, 104); }
  push();
  delay(upMsg.length() ? 2500 : 900);
  upMsg = "";
  lastInput = millis();
}

void loop() {
  M5Cardputer.update();
  if (M5Cardputer.BtnA.wasPressed() && !wake()) { tmRing = false; noteBar = ""; if (current < 0) mGrp = -1; goHome(); }
  pollKeys();
  meshService();
  gpsService();
  radService();
  muService();
  clockService();
  cdService();
  netTick();
  crashTrack();
  upSettled();
  if (cvWantFull && !sshBusy && !bleOn) canvasLite(false);
  if (dimmed && saver) { saverNote = meshUnread; if (!screenOff) saverTick(); }
  else if (current < 0) menuTick(); else APPS[current].tick();
  bool awake = current >= 0 && APPS[current].keepAwake;
  if (awake && !dimmed) lastInput = millis();
  uint32_t idle = millis() - lastInput, wait = SAVE_MIN[saveIdx] * 60000UL, off = OFF_MIN[offIdx] * 60000UL;
  bool preview = idle >= 3600000UL && !dimmed && current >= 0 && APPS[current].tick == setTick;
  if (!dimmed && ((wait && idle > wait) || preview)) {
    dimmed = true;
    lastInput = millis() - wait;  // count the time to screen-off from here
    if (saver) saverStart();
    M5Cardputer.Display.setBrightness(saver ? std::max(20, brightness / 2) : 8);
  }
  if (dimmed && off && !screenOff && idle > wait + off && !preview) { screenOff = true; M5Cardputer.Display.setBrightness(0); }
  delay(2);
}
