// File browser with text and picture viewer, and Share: move files to and from a phone or PC over WiFi.
#pragma once
struct Ent { String name; bool dir; uint32_t size; };
static std::vector<Ent> ents; static String fDir = "/"; static int fSel = 0, fTop = 0, fMode = 0;  // 0 list 1 text 2 image 3 confirm delete
static std::vector<String> fLines; static int fLine = 0; static String fMsg;
static String fPath(const String& n) { return (fDir == "/" ? String("/") : fDir + "/") + n; }
static String sizeStr(uint32_t n) { char b[16]; if (n < 1024) snprintf(b, sizeof b, "%lu B", (unsigned long)n); else if (n < 1048576) snprintf(b, sizeof b, "%lu K", (unsigned long)(n / 1024)); else snprintf(b, sizeof b, "%.1f M", n / 1048576.0); return b; }
static void fList() {
  ents.clear(); fSel = fTop = 0; fMsg = "";
  if (!mountSd()) { fMsg = "No SD card (FAT32)"; return; }
  File d = SD.open(fDir.c_str());
  while (d && ents.size() < 300) { File f = d.openNextFile(); if (!f) break; ents.push_back({baseName(f.name()), f.isDirectory(), (uint32_t)f.size()}); }
  std::sort(ents.begin(), ents.end(), [](const Ent& a, const Ent& b) { return a.dir != b.dir ? a.dir : strcasecmp(a.name.c_str(), b.name.c_str()) < 0; });
}
static void fEnter() { fMode = 0; fList(); }
static bool isExt(const String& n, std::initializer_list<const char*> l) { String s = n; s.toLowerCase(); for (auto e : l) if (s.endsWith(e)) return true; return false; }
static void openByName(void (*enter)());
static void irEnter(); static void muEnter();
static void fOpen() {
  if (fSel >= (int)ents.size()) return;
  Ent e = ents[fSel]; String p = fPath(e.name);
  if (e.dir) { fDir = p; fList(); return; }
  if (isExt(e.name, {".mp3", ".wav"})) { muNow = -1; muPlay(p, fold(e.name), false); fMsg = "Playing " + fold(e.name); }
  else if (isExt(e.name, {".ir"})) { if (irLoad(p)) openByName(irEnter); else fMsg = "No buttons in that file"; }
  else if (isExt(e.name, {".jpg", ".jpeg", ".png", ".bmp"})) {
    fMode = 2; cv.fillScreen(BG); bool ok = false;
#ifndef MOTHERLODE_SIM
    if (isExt(e.name, {".png"})) ok = cv.drawPngFile(SD, p.c_str(), 0, 0, W, H, 0, 0, 0.0f, 0.0f, middle_center);
    else if (isExt(e.name, {".bmp"})) ok = cv.drawBmpFile(SD, p.c_str(), 0, 0, W, H, 0, 0, 0.0f, 0.0f, middle_center);
    else ok = cv.drawJpgFile(SD, p.c_str(), 0, 0, W, H, 0, 0, 0.0f, 0.0f, middle_center);
#endif
    if (!ok) { fMode = 0; fMsg = "Can't show that picture"; } else push();
  } else {
    File f = SD.open(p.c_str()); fLines.clear(); fLine = 0;
    if (!f) { fMsg = "Can't open it"; return; }
    size_t left = 24576;  // first 24 KB
    while (f.available() && left && fLines.size() < 1200) { String s = f.readStringUntil('\n'); left -= std::min(left, s.length() + 1); s = fold(s); if (!s.length()) fLines.push_back(""); else wrapText(fLines, s, 40); }
    if (f.available()) fLines.push_back("--- (rest not shown) ---");
    fMode = 1;
  }
}
static void fTick() {
  if (!dirty) return;
  dirty = false;
  if (fMode == 2) return;
  header(fMode == 1 ? ents[fSel].name.substring(0, 30).c_str() : fDir.substring(std::max(0, (int)fDir.length() - 30)).c_str(), 0xFFE0);
  cv.setTextColor(FG);
  if (fMode == 1) { body(); for (int r = 0; r < rowsFor(12, 9) && fLine + r < (int)fLines.size(); r++) cv.drawString(fLines[fLine + r], 0, TOP + r * lineH(9)); footer(";/. line   ,// page   ` back"); push(); return; }
  if (ents.empty() && !fMsg.length()) { cv.setTextColor(DIM); cv.drawString("(empty)", 6, 40); }
  body();
  for (int r = 0; r < rowsFor(8, 12) && fTop + r < (int)ents.size(); r++) {
    const Ent& e = ents[fTop + r]; int y = TOP + 2 + r * lineH(12);
    if (fTop + r == fSel) cv.fillRect(0, y - 2, W, lineH(12), SEL);
    cv.setTextColor(e.dir ? ACC : FG); cv.drawString(fitPx(fold(e.name).substring(0, 36), 184) + (e.dir ? "/" : ""), 4, y - up());
    if (!e.dir) { cv.setTextColor(DIM); cv.setTextDatum(top_right); cv.drawString(sizeStr(e.size), W - 4, y - up()); cv.setTextDatum(top_left); }
  }
  cv.setFont(&fonts::Font0);
  if (fMode == 3) { cv.fillRect(0, 108, W, 27, BAD); cv.setTextColor(FG); cv.drawString(("Delete " + fold(ents[fSel].name) + "?").substring(0, 38), 4, 111); cv.drawString("y = yes, for good   any key = no", 4, 123); }
  else { if (fMsg.length()) { cv.setTextColor(ACC); cv.drawString(fMsg.substring(0, 39), 4, 113); } footer("Enter open   d delete   ` up"); }
  push();
}
static void fKey(const Key& k) {
  dirty = true; int nav = navCode(k);
  if (fMode == 2) { fMode = 0; return; }
  if (fMode == 1) { int page = rowsFor(12, 9), m = std::max(0, (int)fLines.size() - page); if (nav == K_ESC) { fMode = 0; fLines.clear(); } if (nav == K_UP) fLine--; if (nav == K_DOWN) fLine++; if (nav == K_LEFT) fLine -= page - 1; if (nav == K_RIGHT) fLine += page - 1; fLine = constrain(fLine, 0, m); return; }
  if (fMode == 3) {
    fMode = 0;
    if (k.ch == 'y') { String p = fPath(ents[fSel].name); if (p == muTarget) muStop(); bool ok = ents[fSel].dir ? SD.rmdir(p.c_str()) : SD.remove(p.c_str()); int s = fSel; bool d = ents[fSel].dir; if (ok) { fList(); fSel = std::max(0, std::min(s, (int)ents.size() - 1)); } fMsg = ok ? "Deleted" : d ? "Folder must be empty" : "Couldn't delete"; }
  } else switch (nav) {
    case K_ESC: if (fDir == "/") { goHome(); return; } else { fDir = fDir.substring(0, std::max(1, fDir.lastIndexOf('/'))); fList(); } break;
    case K_UP: fSel = std::max(0, fSel - 1); fMsg = ""; break;
    case K_DOWN: fSel = std::max(0, std::min((int)ents.size() - 1, fSel + 1)); fMsg = ""; break;
    case K_ENTER: fOpen(); break;
    default: if (k.ch == 'd' && ents.size()) fMode = 3;
  }
  if (fSel < fTop) fTop = fSel;
  int last = rowsFor(8, 12) - 1;
  if (fSel > fTop + last) fTop = fSel - last;
}

// ---------- Share ----------
static String shPin; static uint32_t shCount = 0; static bool shUp = false;
static String htmlEsc(const String& s) { String o; for (size_t i = 0; i < s.length(); i++) { char c = s[i]; if (c == '<') o += "&lt;"; else if (c == '&') o += "&amp;"; else if (c == '"') o += "&quot;"; else if (c == '>') o += "&gt;"; else if (c == '\'') o += "&#39;"; else o += c; } return o; }
static String urlEnc(const String& s) { String o; char b[4]; for (size_t i = 0; i < s.length(); i++) { uint8_t c = s[i]; if (isalnum(c) || strchr("/-_.", c)) o += (char)c; else { snprintf(b, sizeof b, "%%%02X", c); o += b; } } return o; }
static bool cleanPath(const String& p) { return p.length() && p[0] == '/' && p.indexOf("..") < 0; }
#ifndef MOTHERLODE_SIM
static WebServer* web = nullptr; static File shFile; static bool shFail = false; static int shBad = 0; static uint32_t shLock = 0;
static bool shAuth() {
  if (shBad >= 8 && millis() - shLock < 60000) { web->send(429, "text/plain", "Too many tries, wait a minute"); return false; }
  if (web->authenticate("miner", shPin.c_str())) { shBad = 0; return true; }
  if (web->hasHeader("Authorization")) { if (shBad >= 8) shBad = 0; shBad++; shLock = millis(); }
  web->requestAuthentication(BASIC_AUTH, "Motherlode"); return false;
}
static void shRoot() {
  if (!shAuth()) return;
  String d = web->hasArg("d") ? web->arg("d") : String("/");
  if (!cleanPath(d)) { web->send(400, "text/plain", "bad path"); return; }
  web->setContentLength(CONTENT_LENGTH_UNKNOWN); web->send(200, "text/html; charset=utf-8", "");
  web->sendContent("<!doctype html><meta name=viewport content='width=device-width'><title>Motherlode</title><style>body{font:17px system-ui;background:#111;color:#eee;max-width:640px;margin:auto;padding:16px}a{color:#fd8;display:block;padding:9px 0;text-decoration:none;border-bottom:1px solid #333}small{color:#999}</style><h2>Motherlode " + htmlEsc(d) + "</h2>");
  web->sendContent("<form method=post enctype=multipart/form-data action='/up?d=" + urlEnc(d) + "'><input type=file name=f multiple> <button>Send to Cardputer</button></form>");
  if (d != "/") { String u = d.substring(0, std::max(1, d.lastIndexOf('/'))); web->sendContent("<a href='/?d=" + urlEnc(u) + "'>.. up</a>"); }
  File dir = SD.open(d); int n = 0;
  while (dir && n++ < 400) { File f = dir.openNextFile(); if (!f) break; String nm = baseName(f.name()), p = (d == "/" ? d : d + "/") + nm; web->sendContent(f.isDirectory() ? "<a href='/?d=" + urlEnc(p) + "'>" + htmlEsc(nm) + "/</a>" : "<a href='/get?p=" + urlEnc(p) + "'>" + htmlEsc(nm) + " <small>" + sizeStr(f.size()) + "</small></a>"); }
  web->sendContent("");
}
static void shGet() {
  if (!shAuth()) return;
  String p = web->arg("p"); File f = cleanPath(p) ? SD.open(p) : File();
  if (!f || f.isDirectory()) { web->send(404, "text/plain", "not found"); return; }
  web->sendHeader("Content-Disposition", "attachment; filename*=UTF-8''" + urlEnc(baseName(p))); web->streamFile(f, "application/octet-stream"); shCount++; dirty = true;
}
static bool shOkUp = false;
static void shPut() {
  HTTPUpload& u = web->upload();
  if (u.status == UPLOAD_FILE_START) {
    shOkUp = web->authenticate("miner", shPin.c_str()); shFail = !shOkUp;
    String n = baseName(u.filename), d = web->hasArg("d") ? web->arg("d") : String("/");
    if (!shOkUp || !cleanPath(d) || !n.length() || n == ".." || n.indexOf('\\') >= 0) { shFail = true; return; }
    shFile = SD.open((d == "/" ? d : d + "/") + n, FILE_WRITE); if (!shFile) shFail = true;
  } else if (u.status == UPLOAD_FILE_WRITE && shFile) { if (shFile.write(u.buf, u.currentSize) != u.currentSize) shFail = true; }
  else if (shFile) { shFile.close(); shCount++; dirty = true; }
}
static void shStart() {
  if (mountSd()) for (const char* d : {"/ir", "/library", "/maps", "/music"}) if (!SD.exists(d)) SD.mkdir(d);  // so there's always somewhere to send things
  web = new WebServer(80); const char* h[] = {"Authorization"}; web->collectHeaders(h, 1);
  web->on("/", HTTP_GET, shRoot); web->on("/get", HTTP_GET, shGet);
  web->on("/up", HTTP_POST, [] { if (!shAuth()) return; if (shFail) { web->send(500, "text/plain", "Upload failed. Is the SD card full?"); return; } web->sendHeader("Location", "/?d=" + urlEnc(web->hasArg("d") ? web->arg("d") : String("/"))); web->send(303); }, shPut);
  web->begin(); MDNS.begin("motherlode");
}
static void shPoll() { if (web) web->handleClient(); }
static void shStop() { if (web) { web->stop(); delete web; web = nullptr; } if (shFile) shFile.close(); }
#else
static void shStart() {} static void shPoll() {} static void shStop() {}
#endif
static void shEnter() { char b[12]; snprintf(b, sizeof b, "%06lu", (unsigned long)(esp_random() % 1000000)); shPin = b; shCount = 0; shUp = false; mountSd(); if (wifiSsid.length()) netStart(wifiSsid, wifiPass); }
static void shLeave() { shStop(); shUp = false; netStop(); }
static void shTick() {
  if (!shUp && netUp() && sdOk) { shStart(); shUp = true; dirty = true; }
  if (shUp) shPoll();
  static uint32_t last = 0; if (!dirty && millis() - last < 1000) return;
  dirty = false; last = millis();
  header("Share files", 0x5E1F); cv.setTextColor(FG);
  if (!wifiSsid.length()) cv.drawString("Open WiFi and join your network first", 6, 40);
  else if (!sdOk) cv.drawString("No SD card", 6, 40);
  else if (!shUp) cv.drawString("Connecting...", 6, 40);
  else {
    cv.drawString("On a phone or PC on the same WiFi, open:", 0, 20);
    cv.setFont(&fonts::Font4); cv.setTextColor(ACC); cv.drawString(WiFi.localIP().toString(), 6, 34); cv.setFont(&fonts::Font0);
    cv.setTextColor(FG); cv.drawString("User: miner", 6, 66); cv.drawString("PIN:", 6, 84); cv.setFont(&fonts::Font4); cv.setTextColor(GOOD); cv.drawString(shPin, 36, 77); cv.setFont(&fonts::Font0);
    char b[32]; snprintf(b, sizeof b, "%lu files moved", (unsigned long)shCount); cv.setTextColor(DIM); cv.drawString(b, 6, 106);
  }
  footer("Stops when you leave   ` back"); push();
}
static void shKey(const Key& k) { if (navCode(k) == K_ESC) goHome(); }
