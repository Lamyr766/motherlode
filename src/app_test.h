// Self Test: a two-minute walk through the hardware, with a report on the SD card. Plus crash notes.
#pragma once
static const char* CRASH_FILE = "/motherlode/crash.txt"; static const char* TEST_FILE = "/motherlode/selftest.txt";
// ---------- crash notes: this block survives a restart, not a power-off ----------
struct LastRun { uint32_t magic, uptime, heap, low; char app[14]; };
#ifndef MOTHERLODE_SIM
#include <esp_core_dump.h>
static RTC_NOINIT_ATTR LastRun lastRun;
#else
static LastRun lastRun;
#endif
static String crashNote;
static void crashTrack() {  // once a second: what's running now
  static uint32_t at = 0; if (millis() - at < 1000 && at) return; at = millis();
  lastRun.uptime = millis() / 1000; lastRun.heap = ESP.getFreeHeap(); lastRun.low = ESP.getMinFreeHeap(); strncpy(lastRun.app, current < 0 ? "Menu" : APPS[current].name, sizeof lastRun.app - 1); lastRun.app[sizeof lastRun.app - 1] = 0; lastRun.magic = 0x4D4C3038;
}
static void crashReport(int why) {
  char b[160]; crashNote = String("Motherlode ") + MOTHERLODE_VERSION + " crashed";
  if (lastRun.magic == 0x4D4C3038) { snprintf(b, sizeof b, " in %s after %lu s. Free memory %lu, lowest %lu", lastRun.app, (unsigned long)lastRun.uptime, (unsigned long)lastRun.heap, (unsigned long)lastRun.low); crashNote += b; }
  snprintf(b, sizeof b, ". Reason %d.", why); crashNote += b;
#ifndef MOTHERLODE_SIM
  if (esp_core_dump_image_check() == ESP_OK) {
    esp_core_dump_summary_t* s = (esp_core_dump_summary_t*)malloc(sizeof(esp_core_dump_summary_t));
    if (s && esp_core_dump_get_summary(s) == ESP_OK) { snprintf(b, sizeof b, " Task %s, cause %lu, address %08lx, trace", s->exc_task, (unsigned long)s->ex_info.exc_cause, (unsigned long)s->exc_pc); crashNote += b; for (uint32_t i = 0; i < s->exc_bt_info.depth && i < 16; i++) { snprintf(b, sizeof b, " %08lx", (unsigned long)s->exc_bt_info.bt[i]); crashNote += b; } }
    free(s); esp_core_dump_image_erase();
  }
#endif
  prefs.putString("crash", crashNote);
  if (sdOk) { File f = SD.open(CRASH_FILE, FILE_APPEND); if (f) { f.println(crashNote); f.close(); } }
}
// ---------- the test ----------
enum { ST_INTRO, ST_SCREEN, ST_KEYS, ST_SOUND, ST_MIC, ST_FLAT, ST_EDGE, ST_TOP, ST_AUTO, ST_IR, ST_DONE };
struct StLine { String name, say; int ok; };  // 1 good, 0 bad, 2 skipped or just information
static std::vector<StLine> stOut; static int stStep = 0, stTop = 0, stAuto = 0; static uint32_t stAt = 0; static uint8_t stKeys[4][14]; static float stAcc[3]; static bool stSaved = false, stWifiWas = false; static uint32_t stEnterAt = 0; static int stPeak = 0, stQuiet = 0; static String stMsg;
static void stAdd(const char* n, int ok, const String& s) { for (auto& l : stOut) if (l.name == n) { l.ok = ok; l.say = s; return; } stOut.push_back({n, s, ok}); }
static int stKeyCount() { int n = 0; for (auto& r : stKeys) for (uint8_t k : r) n += k; return n; }
static bool stSound = false;
static void stGo(int s) { if (stStep == ST_MIC) { while (M5Cardputer.Mic.isRecording()) delay(1); M5Cardputer.Mic.end(); M5Cardputer.Speaker.begin(); } if (stStep == ST_SOUND) M5Cardputer.Speaker.setVolume(volume); stStep = s; stAt = millis(); dirty = true; stMsg = ""; stSound = false; if (s == ST_KEYS) { memset(stKeys, 0, sizeof stKeys); stEnterAt = 0; } if (s == ST_MIC) { M5Cardputer.Speaker.end(); stPeak = 0; stQuiet = 0; if (!M5Cardputer.Mic.begin()) { stAdd("Microphone", 0, "didn't start"); M5Cardputer.Speaker.begin(); stStep = ST_FLAT; } } if (s == ST_AUTO) stAuto = 0; }
static bool stLevel(float* a) { float s[3] = {0, 0, 0}; int n = 0; for (int i = 0; i < 25; i++) { float x, y, z; if (M5.Imu.getAccel(&x, &y, &z)) { s[0] += x; s[1] += y; s[2] += z; n++; } delay(12); } if (!n) return false; for (int i = 0; i < 3; i++) a[i] = s[i] / n; return true; }
static void stTilt(const char* name, int want) {  // want: which axis should carry gravity. The raw numbers go in the report
  float a[3]; if (!stLevel(a)) { stAdd(name, 0, "motion sensor didn't answer"); return; }
  char b[60]; snprintf(b, sizeof b, "x %+.2f  y %+.2f  z %+.2f", a[0], a[1], a[2]); float g = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  if (want == 2) memcpy(stAcc, a, sizeof stAcc);
  float along = want == 2 ? fabsf(a[2]) : sqrtf(a[0] * a[0] + a[1] * a[1]); stAdd(name, g > 0.85f && g < 1.15f && along > 0.8f, b);
}
static String stReport() {
  char b[80]; String o = "Motherlode " MOTHERLODE_VERSION " self test\n"; if (clockSet()) { time_t n = time(nullptr); struct tm t; localtime_r(&n, &t); strftime(b, sizeof b, "%Y-%m-%d %H:%M\n", &t); o += b; }
  for (auto& l : stOut) o += String(l.ok == 1 ? "[ok]   " : l.ok ? "[info] " : "[BAD]  ") + l.name + ": " + l.say + "\n"; String c = prefs.getString("crash", ""); if (c.length()) o += "Last crash: " + c + "\n"; return o;
}
static void stSave() { File f = mountSd() ? SD.open(TEST_FILE, FILE_WRITE) : File(); String r = stReport(); stSaved = f && f.print(r) == r.length(); if (f) f.close(); if (stSaved) prefs.putString("crash", ""); }
static void stSd() {
  if (!mountSd()) { stAdd("SD card", 0, "not found (FAT32?)"); return; }
  const char* p = "/motherlode/test.tmp"; const int KB = 128; std::vector<uint8_t> b(4096); char s[60]; for (size_t i = 0; i < b.size(); i++) b[i] = i * 37 + (i >> 8);
  uint32_t t = millis(); File f = SD.open(p, FILE_WRITE); bool ok = !!f; for (int i = 0; ok && i < KB / 4; i++) { b[0] = i; ok = f.write(b.data(), b.size()) == b.size(); } if (f) f.close(); uint32_t w = std::max<uint32_t>(1, millis() - t); t = millis();
  f = SD.open(p); for (int i = 0; ok && i < KB / 4; i++) { std::vector<uint8_t> r(4096); ok = f.read(r.data(), r.size()) == (int)r.size() && r[0] == (uint8_t)i && !memcmp(r.data() + 1, b.data() + 1, r.size() - 1); } if (f) f.close(); uint32_t rd = std::max<uint32_t>(1, millis() - t); SD.remove(p);
  snprintf(s, sizeof s, "%lu MB, write %lu KB/s, read %lu KB/s", (unsigned long)(SD.cardSize() >> 20), KB * 1000UL / w, KB * 1000UL / rd); stAdd("SD card", ok, ok ? String(s) : String("what I read back was wrong"));
}
static void stEnter() { stOut.clear(); stStep = ST_INTRO; stTop = 0; stSaved = false; stAt = millis(); stMsg = ""; gpsStart(); }
static void stLeave() { M5Cardputer.Speaker.setVolume(volume); if (stStep == ST_MIC) { while (M5Cardputer.Mic.isRecording()) delay(1); M5Cardputer.Mic.end(); M5Cardputer.Speaker.begin(); } bleStop(); netStop(); }
static void stAutoStep() {  // one check per call, so the screen keeps moving
  char b[90]; auto next = [&] { stAuto++; stAt = millis(); dirty = true; };
  switch (stAuto) {
    case 0: snprintf(b, sizeof b, "%.2f V, %d%%", M5Cardputer.Power.getBatteryVoltage() / 1000.0f, (int)M5Cardputer.Power.getBatteryLevel()); { bool low = M5Cardputer.Power.getBatteryLevel() < 15; if (low) strncat(b, ", low. Charge with the switch ON", sizeof b - strlen(b) - 1); stAdd("Battery", M5Cardputer.Power.getBatteryVoltage() < 3000 ? 0 : low ? 2 : 1, b); } snprintf(b, sizeof b, "%u KB free, lowest %u", (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMinFreeHeap() / 1024)); stAdd("Memory", ESP.getFreeHeap() > 60000, b); next(); break;
    case 1: stSd(); next(); break;
    case 2: if (wifiSsid.length()) netStart(wifiSsid, wifiPass); else WiFi.mode(WIFI_STA); WiFi.scanDelete(); if (!wifiSsid.length()) WiFi.scanNetworks(true, true); next(); break;
    case 3: {
      if (wifiSsid.length()) { if (netUp()) { snprintf(b, sizeof b, "joined in %.1f s, signal %d", (millis() - stAt) / 1000.0f, (int)WiFi.RSSI()); stAdd("WiFi", 1, b); snprintf(b, sizeof b, "%u KB free", (unsigned)(ESP.getFreeHeap() / 1024)); stAdd("Memory with WiFi", ESP.getFreeHeap() > 40000, b); next(); } else if (millis() - stAt > 15000) { stAdd("WiFi", 0, "couldn't join your network"); next(); } }
      else { int n = WiFi.scanComplete(); if (n >= 0) { snprintf(b, sizeof b, "%d networks heard", n); stAdd("WiFi", n > 0, b); WiFi.scanDelete(); next(); } else if (millis() - stAt > 15000) { stAdd("WiFi", 0, "scan didn't finish"); next(); } } break; }
    case 4: netStop(); if (!netInUse()) next(); break;
    case 5: if (!netOff && !netInUse()) { bleRoom(); bleScanStart(); next(); } else if (millis() - stAt > 8000) { stAdd("Bluetooth", 2, "skipped, WiFi is busy"); stAuto = 7; dirty = true; } break;
    case 6: if (bleScanDone()) { snprintf(b, sizeof b, "%d devices, %u KB free while on", (int)bleDevs.size(), (unsigned)(ESP.getFreeHeap() / 1024)); stAdd("Bluetooth", 1, b); bleStop(); next(); } else if (millis() - stAt > 15000) { stAdd("Bluetooth", 0, "scan didn't finish"); bleStop(); next(); } break;
    case 7: { bool cap = M5.In_I2C.scanID(0x43); stAdd("LoRa cap", cap ? 1 : 2, cap ? "found" : "not attached"); if (cap) stAdd("GPS", gps.charsProcessed() > 50, gps.charsProcessed() > 50 ? String((unsigned long)gps.charsProcessed()) + " letters heard, " + (gpsFix() ? "has a fix" : "no fix yet") : String("silent")); next(); break; }
    default: stGo(ST_IR);
  }
}
static void stTick() {
  if (stStep == ST_KEYS) {
    bool ent = false; for (auto& p : M5Cardputer.Keyboard.keyList()) { if (p.y >= 0 && p.y < 4 && p.x >= 0 && p.x < 14) { if (!stKeys[p.y][p.x]) dirty = true; stKeys[p.y][p.x] = 1; } if (p.y == 2 && p.x == 13) ent = true; }
    if (!ent) stEnterAt = 0; else if (!stEnterAt) stEnterAt = millis(); int n = stKeyCount();
    if (n == 56 || (stEnterAt && millis() - stEnterAt > 2000)) { String miss; for (int y = 0; y < 4; y++) for (int x = 0; x < 14; x++) if (!stKeys[y][x]) { char b[12]; snprintf(b, sizeof b, " r%dc%d", y + 1, x + 1); miss += b; } stAdd("Keys", n == 56, n == 56 ? String("all 56 work") : String(n) + " of 56, missing" + miss.substring(0, 60)); stGo(ST_SOUND); }
  }
  if (stStep == ST_SOUND && !stSound) { stSound = true; M5Cardputer.Speaker.setVolume(220); M5Cardputer.Speaker.tone(1000, 1200, 3); }  // loud on purpose, whatever the volume setting
  if (stStep == ST_MIC) {
    static int16_t pcm[256]; if (M5Cardputer.Mic.record(pcm, 256, 16000)) { while (M5Cardputer.Mic.isRecording()) delay(1); int32_t mean = 0; for (int16_t s : pcm) mean += s; mean /= 256; int pk = 0; for (int16_t s : pcm) pk = std::max(pk, abs(s - (int)mean)); uint32_t t = millis() - stAt; if (t > 300 && t < 1300) stQuiet = std::max(stQuiet, pk); else if (t >= 1300) stPeak = std::max(stPeak, pk); static uint32_t d = 0; if (millis() - d > 80) { d = millis(); dirty = true; } }
    if (stPeak > constrain(stQuiet * 5, 1500, 12000)) { char b[50]; snprintf(b, sizeof b, "quiet %d, clap %d", stQuiet, stPeak); stAdd("Microphone", 1, b); stGo(ST_FLAT); }
    else if (millis() - stAt > 15000) { char b[50]; snprintf(b, sizeof b, "no clap heard. quiet %d, loudest %d", stQuiet, stPeak); stAdd("Microphone", 0, b); stGo(ST_FLAT); }
  }
  if (stStep == ST_AUTO) stAutoStep();
  static uint32_t last = 0; if (!dirty && millis() - last < 500) return; dirty = false; last = millis(); char b[56];
  if (stStep == ST_SCREEN) { static const uint16_t C[] = {0xF800, 0x07E0, 0x001F, 0xFFFF, 0xFFE0, 0x07FF, 0xF81F, 0x0000}; for (int i = 0; i < 8; i++) cv.fillRect(i * 30, 0, 30, 90, C[i]); for (int i = 0; i < 240; i++) cv.drawFastVLine(i, 90, 20, cv.color565(i, i, i)); cv.fillRect(0, 110, W, 25, BG); cv.drawRect(0, 0, W, H, FG); cv.setFont(&fonts::Font0); cv.setTextColor(FG); cv.drawString("Colours OK, white line all round?", 2, 112); cv.setTextColor(GOOD); cv.drawString("y = yes   n = no", 6, 123); push(); return; }
  snprintf(b, sizeof b, "%d of %d", std::min(stStep, (int)ST_DONE - 1), ST_DONE - 1); header("Self Test", GOOD, stStep == ST_INTRO || stStep == ST_DONE ? nullptr : b); cv.setTextColor(FG);
  auto big = [&](const char* t) { cv.setFont(&fonts::Font4); cv.setTextColor(ACC); cv.drawString(t, 6, 24); cv.setFont(&fonts::Font0); cv.setTextColor(FG); };
  switch (stStep) {
    case ST_INTRO: cv.drawString("Checks the screen, keys, sound, mic,", 6, 24); cv.drawString("motion, SD card, WiFi and Bluetooth.", 6, 35); cv.drawString("Takes about 2 minutes and saves a", 6, 51); cv.drawString("report on the SD card.", 6, 62); if (prefs.getString("crash", "").length()) { cv.setTextColor(BAD); cv.drawString("There's a crash note. It goes in too.", 6, 80); } footer("Enter start   ` back"); break;
    case ST_KEYS: snprintf(b, sizeof b, "Press every key  %d/56", stKeyCount()); cv.drawString(b, 6, 18); for (int y = 0; y < 4; y++) for (int x = 0; x < 14; x++) { cv.fillRoundRect(2 + x * 17, 32 + y * 19, 14, 16, 3, stKeys[y][x] ? GOOD : PANEL); } cv.setTextColor(DIM); footer("One won't work? Hold Enter 2 seconds"); break;
    case ST_SOUND: big("Hear the beep?"); cv.drawString("It's loud, and lasts about a second.", 6, 60); if (volume < 40) { cv.setTextColor(ACC); snprintf(b, sizeof b, "Your volume is only %d%%. Raise it in", volume * 100 / 255); cv.drawString(b, 6, 80); cv.drawString("System with the up key.", 6, 91); } footer("y yes   n no   space = again"); break;
    case ST_MIC: big(millis() - stAt < 1300 ? "Quiet please..." : "Now clap!"); cv.drawRect(6, 70, 228, 10, DIM); cv.fillRect(6, 70, std::min(228, stPeak / 60), 10, GOOD); footer("Waits 15 seconds"); break;
    case ST_FLAT: big("Lay it flat"); cv.drawString("On a table, screen up. Then Enter.", 6, 60); break;
    case ST_EDGE: big("On its side"); cv.drawString("Stand it on its RIGHT end, so the left", 6, 60); cv.drawString("end points at the ceiling. Enter.", 6, 71); break;
    case ST_TOP: big("Upright"); cv.drawString("Stand it on its bottom long edge, screen", 0, 60); cv.drawString("facing you, like a picture. Enter.", 6, 71); break;
    case ST_AUTO: { static const char* N[] = {"battery", "SD card", "WiFi", "WiFi", "WiFi", "Bluetooth", "Bluetooth", "LoRa cap", ""}; big("Checking..."); cv.drawString(N[std::min(stAuto, 8)], 6, 60); break; }
    case ST_IR: big("Remote light"); cv.drawString("Point the end with the infrared light at", 0, 58); cv.drawString("your phone's selfie camera. Space sends.", 0, 69); cv.drawString("Does it flash purple on the phone?", 0, 85); footer("space send   y yes   n no   Enter skip"); break;
    case ST_DONE: {
      int rows = 8; stTop = constrain(stTop, 0, std::max(0, (int)stOut.size() - rows)); for (int r = 0; r < rows && stTop + r < (int)stOut.size(); r++) { auto& l = stOut[stTop + r]; int y = 16 + r * 12; cv.setTextColor(l.ok == 1 ? GOOD : l.ok ? DIM : BAD); cv.drawString(l.ok == 1 ? "ok" : l.ok ? "--" : "BAD", 4, y); cv.setTextColor(FG); cv.drawString((l.name + ": " + l.say).substring(0, 35), 26, y); }
      cv.setTextColor(stSaved ? ACC : BAD); cv.drawString(stSaved ? "Saved: motherlode/selftest.txt" : "Not saved: no SD card", 4, 114); footer("; . scroll   r again   ` back"); }
  }
  push();
}
static void stKey(const Key& k) {
  if (stStep == ST_KEYS || stStep == ST_AUTO) return; dirty = true; int nav = navCode(k); bool yes = k.ch == 'y', no = k.ch == 'n';
  if (nav == K_ESC) { goHome(); return; }
  switch (stStep) {
    case ST_INTRO: if (nav == K_ENTER) stGo(ST_SCREEN); break;
    case ST_SCREEN: if (yes || no) { stAdd("Screen", yes, yes ? "looks right" : "colours or edges look wrong"); stGo(ST_KEYS); } break;
    case ST_SOUND: if (k.ch == ' ') stSound = false; if (yes || no) { { char v[56]; snprintf(v, sizeof v, "%s, volume is set to %d%%", yes ? "heard" : "not heard at full test volume", volume * 100 / 255); stAdd("Speaker", yes, v); } stGo(ST_MIC); } break;
    case ST_FLAT: if (nav == K_ENTER) { stTilt("Flat", 2); stGo(ST_EDGE); } break;
    case ST_EDGE: if (nav == K_ENTER) { stTilt("Right end", 0); stGo(ST_TOP); } break;
    case ST_TOP: if (nav == K_ENTER) { stTilt("Upright", 1); stGo(ST_AUTO); } break;
    case ST_IR: if (k.ch == ' ') { ir::Signal s; if (ir::encode("NEC", 4, 8, s)) irSend(s); } if (yes || no || nav == K_ENTER) { stAdd("Infrared", yes ? 1 : no ? 0 : 2, yes ? "seen" : no ? "not seen" : "skipped"); stStep = ST_DONE; stSave(); } break;
    case ST_DONE: if (nav == K_UP) stTop--; if (nav == K_DOWN) stTop++; if (k.ch == 'r') stEnter(); break;
  }
}
