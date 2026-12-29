// Music (MP3/WAV from SD) and web radio. Keeps playing while you use other apps. Plus the voice recorder.
#pragma once
static volatile int muCmd = 0;  // 1 play, 2 stop
static volatile bool muPlaying = false, muPaused = false, muEnded = false, muFailed = false;
static volatile int muLevel = 0;
static String muTarget, muTitle;
static bool muUrl = false;
static int volume = 120;
#ifndef MOTHERLODE_SIM
class OutM5 : public AudioOutput {
  int16_t buf[3][1024]; int i = 0, n = 0;
 public:
  bool begin() override { return true; }
  bool ConsumeSample(int16_t s[2]) override {
    int16_t t[2] = {s[0], s[1]}; MakeSampleStereo16(t);
    if (n >= 1024) flush();
    buf[i][n++] = t[0]; buf[i][n++] = t[1];
    return true;
  }
  void flush() override {
    if (!n) return;
    int p = 0; for (int k = 0; k < n; k += 8) p = std::max(p, abs(buf[i][k]));
    muLevel = p;
    M5Cardputer.Speaker.playRaw(buf[i], n, hertz, true, 1, 0);  // waits when two buffers are already queued
    i = (i + 1) % 3; n = 0;
  }
  bool stop() override { flush(); while (M5Cardputer.Speaker.isPlaying(0)) delay(1); return true; }
};
static char muMeta[64];
static volatile bool muMetaNew = false;
static void muMetaCb(void*, const char* type, bool, const char* s) {
  if (strcmp(type, "StreamTitle") && strcmp(type, "Title")) return;
  strlcpy(muMeta, s, sizeof muMeta); muMetaNew = true;
}
static void muTask(void*) {
  AudioGenerator* gen = nullptr; AudioFileSource *src = nullptr, *wrap = nullptr; OutM5* out = nullptr;
  auto clean = [&] {
    if (gen) { if (gen->isRunning()) gen->stop(); delete gen; gen = nullptr; }
    if (wrap) { wrap->close(); delete wrap; wrap = nullptr; }
    if (src) { src->close(); delete src; src = nullptr; }
    delete out; out = nullptr;
    muLevel = 0; muPlaying = false;
  };
  for (;;) {
    int c = muCmd;
    if (c == 2) { clean(); radioOn = false; muCmd = 0; }
    if (c == 1) {
      clean();
      bool url = muUrl; radioOn = url; muPaused = false; muFailed = false;
      String t = muTarget; String low = t; low.toLowerCase();
      out = new OutM5();
      if (url) { auto* i = new AudioFileSourceICYStream(t.c_str()); i->RegisterMetadataCB(muMetaCb, nullptr); src = i; wrap = new AudioFileSourceBuffer(src, 12288); }
      else { src = new AudioFileSourceSD(t.c_str()); if (low.endsWith(".mp3")) { auto* d = new AudioFileSourceID3(src); d->RegisterMetadataCB(muMetaCb, nullptr); wrap = d; } }
      gen = low.endsWith(".wav") && !url ? (AudioGenerator*)new AudioGeneratorWAV() : new AudioGeneratorMP3();
      bool ok = src->isOpen() && gen->begin(wrap ? wrap : src, out);
      if (!ok) { clean(); radioOn = false; muFailed = true; } else muPlaying = true;
      muCmd = 0;
    }
    if (gen && !muPaused) { if (!gen->loop()) { clean(); radioOn = false; muEnded = true; } vTaskDelay(1); }
    else vTaskDelay(20);
  }
}
static bool muBoot() { static bool up = false; if (!up) up = xTaskCreatePinnedToCore(muTask, "music", 8192, nullptr, 2, nullptr, 0) == pdPASS; return up; }
#else
static char muMeta[64]; static volatile bool muMetaNew = false;
static bool muBoot() { return true; }
#endif
static void muStop() {  // returns once the SD card and speaker are free
  if (!muPlaying && muCmd != 1) return;
  muCmd = 2;
#ifdef MOTHERLODE_SIM
  muPlaying = radioOn = false; muCmd = 0;
#endif
  uint32_t t = millis();
  while (muCmd && millis() - t < 6000) delay(5);
  muEnded = false;
}
static void muPlay(const String& target, const String& title, bool url) {
  if (!muBoot()) { muFailed = true; return; }
  muStop();
  M5Cardputer.Speaker.begin(); M5Cardputer.Speaker.setVolume(volume);
  muTarget = target; muTitle = title; muUrl = url; muEnded = false; muFailed = false; if (url) radioOn = true; muCmd = 1;
#ifdef MOTHERLODE_SIM
  muPlaying = true; radioOn = url; muCmd = 0;
#endif
}
struct Track { String path, name; };
static std::vector<Track> tracks, stations;
static int muSel = 0, muTop = 0, muNow = -1;
static bool muRadio = false, muNowRadio = false, muShuffle = false;
static String baseName(const String& p) { int s = p.lastIndexOf('/'); return p.substring(s + 1); }
static void muScan(const String& dir, int depth) {
  File d = SD.open(dir.c_str());
  if (!d || !d.isDirectory()) return;
  while (tracks.size() < 200) {
    File f = d.openNextFile();
    if (!f) break;
    String n = baseName(f.name()), full = (dir == "/" ? String("/") : dir + "/") + n, low = n; low.toLowerCase();
    if (n[0] == '.') continue;
    if (f.isDirectory()) { if (depth) muScan(full, depth - 1); }
    else if (low.endsWith(".mp3") || low.endsWith(".wav")) tracks.push_back({full, fold(n.substring(0, n.length() - 4))});
  }
}
static void muEnter() {
  tracks.clear();
  if (mountSd()) { muScan("/", 0); muScan("/music", 2); muScan("/rec", 0); }
  stations = {{"http://ice1.somafm.com/groovesalad-128-mp3", "SomaFM Groove Salad"}, {"http://ice1.somafm.com/dronezone-128-mp3", "SomaFM Drone Zone"},
              {"http://ice1.somafm.com/metal-128-mp3", "SomaFM Metal Detector"}, {"http://ice1.somafm.com/bootliquor-128-mp3", "SomaFM Boot Liquor (country)"},
              {"http://ice1.somafm.com/thetrip-128-mp3", "SomaFM The Trip"}, {"http://ice1.somafm.com/folkfwd-128-mp3", "SomaFM Folk Forward"}};
  File f = sdOk ? SD.open("/radio.txt") : File();  // your own: one "Name|http://..." per line
  while (f && f.available() && stations.size() < 60) { String s = f.readStringUntil('\n'); s.trim(); int b = s.indexOf('|'); if (b > 0) stations.insert(stations.begin(), {s.substring(b + 1), fold(s.substring(0, b))}); }
  if (muNow < 0) { muRadio = tracks.empty(); muSel = muTop = 0; }
}
static void muStart(int i) {
  auto& l = muRadio ? stations : tracks;
  if (i < 0 || i >= (int)l.size()) return;
  muNow = i; muNowRadio = muRadio; muMeta[0] = 0;
  if (muRadio) { if (!wifiSsid.length()) return; netStart(wifiSsid, wifiPass); muStop(); muPending = true; }
  else { muPending = false; muPlay(l[i].path, l[i].name, false); }
  dirty = true;
}
static void muStep(int d) {
  if (muNow < 0) return;
  int n = (muNowRadio ? stations : tracks).size();
  if (!n) return;
  bool r = muRadio; muRadio = muNowRadio;
  muStart(muShuffle && !muNowRadio ? esp_random() % n : (muNow + d + n) % n);
  muRadio = r;
}
static void setVolume(int v) { volume = constrain(v, 0, 255); M5Cardputer.Speaker.setVolume(volume); prefs.putInt("vol", volume); dirty = true; }
static void muService() {
  if (muPending && netUp()) { muPending = false; muPlay(stations[muNow].path, stations[muNow].name, true); }
  if (muEnded) { muEnded = false; if (!muNowRadio) muStep(1); else muFailed = true; }
  if (muMetaNew) { muMetaNew = false; if (muMeta[0]) dirty = true; }
}
static void muLeave() { netStop(); }  // takes effect once the radio stops
static void muTick() {
  static uint32_t last = 0;
  if (!dirty && millis() - last < 80) return;
  dirty = false; last = millis();
  auto& l = muRadio ? stations : tracks;
  header(muRadio ? "Web radio" : "Music", 0xFC9F);
  cv.fillRect(0, TOP - 2, W, 25, 0x1082);
  cv.setTextColor(ACC);
  String t = muMeta[0] ? fold(muMeta) : muNow >= 0 ? (muNowRadio ? stations : tracks)[std::min<int>(muNow, (muNowRadio ? stations : tracks).size() - 1)].name : String("Pick something and hit Enter");
  cv.drawString(t.substring(0, 39), 3, TOP + 1);
  cv.setTextColor(muFailed ? BAD : DIM);
  cv.drawString(muFailed ? "couldn't play it" : muPending ? (wifiSsid.length() ? "connecting..." : "no WiFi") : muPaused ? "paused" : muPlaying ? "playing" : "stopped", 3, TOP + 12);
  int lv = std::min(130, muLevel * 130 / 26000);
  cv.fillRect(106, TOP + 13, lv, 6, lv > 105 ? BAD : GOOD); cv.drawRect(105, TOP + 12, 132, 8, PANEL);
  if (l.empty()) { cv.setTextColor(DIM); cv.drawString("No MP3 or WAV found on the SD card.", 4, 50); cv.drawString("Put them in a folder called music.", 4, 62); cv.drawString("r = web radio", 4, 80); }
  body();
  for (int r = 0; r < rowsFor(7, 12) && muTop + r < (int)l.size(); r++) {
    int i = muTop + r, y = 41 + r * lineH(12);
    if (i == muSel) cv.fillRect(0, y - 2, W, lineH(12), SEL);
    cv.setTextColor(i == muNow && muRadio == muNowRadio ? GOOD : FG); cv.drawString(l[i].name.substring(0, 39), 4, y - up());
  }
  char b[48]; snprintf(b, sizeof b, "spc pause n next r %s -/= vol %d%%", muRadio ? "files" : "radio", volume * 100 / 255);
  footer(b);
  push();
}
static void muKey(const Key& k) {
  dirty = true;
  auto& l = muRadio ? stations : tracks;
  switch (k.ch) {
    case ' ': if (muPlaying) { if (muNowRadio) muStop(); else muPaused = !muPaused; } else if (muNow >= 0) { bool r = muRadio; muRadio = muNowRadio; muStart(muNow); muRadio = r; } return;
    case 'n': muStep(1); return;
    case 'p': muStep(-1); return;
    case 's': muShuffle = !muShuffle; return;
    case 'x': muPending = false; muStop(); return;
    case 'r': muRadio = !muRadio; muSel = muTop = 0; return;
    case '-': setVolume(volume - 15); return;
    case '=': case '+': setVolume(volume + 15); return;
  }
  switch (navCode(k)) {
    case K_ESC: goHome(); return;
    case K_UP: muSel = std::max(0, muSel - 1); break;
    case K_DOWN: muSel = std::max(0, std::min((int)l.size() - 1, muSel + 1)); break;
    case K_ENTER: muStart(muSel); return;
  }
  if (muSel < muTop) muTop = muSel;
  int last = rowsFor(7, 12) - 1;
  if (muSel > muTop + last) muTop = muSel - last;
}

// ---------- Voice recorder ----------
static const int RB = 2048, RN = 4, RRATE = 16000;
static int16_t* recBuf = nullptr;
static File recFile;
static bool recOn = false; static uint32_t recQ = 0, recW = 0, recLen = 0; static int recPeak = 0; static String recName, recMsg;
static void wavHead(uint8_t* h, uint32_t bytes) {
  auto p4 = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) h[o + i] = v >> (8 * i); };
  memcpy(h, "RIFF", 4); p4(4, bytes + 36); memcpy(h + 8, "WAVEfmt ", 8); p4(16, 16); p4(20, 1 | 1 << 16); p4(24, RRATE); p4(28, RRATE * 2); p4(32, 2 | 16 << 16); memcpy(h + 36, "data", 4); p4(40, bytes);
}
static void recStop() {
  if (!recOn) return;
  recOn = false;
  while (M5Cardputer.Mic.isRecording()) delay(1);
  while (recW < recQ) { recLen += recFile.write((uint8_t*)(recBuf + recW % RN * RB), RB * 2); recW++; }
  uint8_t h[44]; wavHead(h, recLen); recFile.seek(0); bool ok = recFile.write(h, 44) == 44; recFile.close();
  M5Cardputer.Mic.end();
  recMsg = ok && recLen ? "Saved " + recName : String("Save FAILED - check SD");
  dirty = true;
}
static void recStart(const char* path = nullptr) {
  if (!mountSd()) { recMsg = "No SD card"; return; }
  if (!SD.exists("/rec")) SD.mkdir("/rec");
  int n = 1; char b[40];
  if (path) snprintf(b, sizeof b, "%s", path);
  else do snprintf(b, sizeof b, "/rec/rec_%03d.wav", n++); while (SD.exists(b) && n < 1000);
  recName = b; recFile = SD.open(b, FILE_WRITE);
  uint8_t h[44]; wavHead(h, 0);
  if (!recFile || recFile.write(h, 44) != 44) { recMsg = "Can't write to SD"; return; }
  M5Cardputer.Speaker.end();
  if (!M5Cardputer.Mic.begin()) { recFile.close(); recMsg = "Mic didn't start"; return; }
  recQ = recW = recLen = 0; recMsg = ""; recOn = true;
}
static void recEnter() { muStop(); recMsg = ""; if (!recBuf) recBuf = (int16_t*)malloc(RB * RN * 2); if (!recBuf) recMsg = "Out of memory"; }
static void recLeave() { recStop(); free(recBuf); recBuf = nullptr; M5Cardputer.Speaker.begin(); }
static void recPump() {
    // two buffers record while the finished ones are written out
    while (recQ - recW < RN - 1 && M5Cardputer.Mic.isRecording() < 2 && M5Cardputer.Mic.record(recBuf + recQ % RN * RB, RB, RRATE)) recQ++;
    uint32_t done = recQ - std::min<uint32_t>(recQ, M5Cardputer.Mic.isRecording());
    if (recW < done) {
      int16_t* p = recBuf + recW % RN * RB; recPeak = 0;
      for (int i = 0; i < RB; i += 4) recPeak = std::max(recPeak, abs(p[i]));
      size_t n = recFile.write((uint8_t*)p, RB * 2); recLen += n; recW++;
      if (n != RB * 2) { recStop(); recMsg = "SD card full or removed"; }
    }
}
static void recTick() {
  static uint32_t last = 0;
  if (recOn) recPump();
  if (!dirty && millis() - last < 100) return;
  dirty = false; last = millis();
  header("Recorder", BAD);
  char b[32]; uint32_t s = recLen / (RRATE * 2);
  snprintf(b, sizeof b, "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
  cv.setTextDatum(middle_center); cv.setFont(&fonts::Font7); cv.setTextColor(recOn ? BAD : DIM); cv.drawString(b, W / 2, 50);
  cv.setFont(&fonts::Font0); cv.setTextColor(FG); cv.drawString(recOn ? "recording" : recMsg.length() ? recMsg : String("ready"), W / 2, 90); cv.setTextDatum(top_left);
  if (recOn) { int v = std::min(220, recPeak * 220 / 20000); cv.fillRect(10, 104, v, 8, v > 180 ? BAD : GOOD); }
  footer("Enter = start / stop   plays in Music");
  push();
}
static void recKey(const Key& k) { dirty = true; if (k.code == K_ENTER) { if (recOn) recStop(); else if (recBuf) recStart(); } else if (navCode(k) == K_ESC) goHome(); }
