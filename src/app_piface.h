// Pi Face: talk through the Bidule face running on a Raspberry Pi (tools/face_ai.py, port 8765).
#pragma once
static String pfHost, pfPin, pfDraft, pfText, pfName, pfNote; static std::vector<String> pfLines; static int pfMode = 0, pfTop = 0, pfJob = 0, pfMood = MO_NEUTRAL; static bool pfOk = false, pfBusy = false; static uint32_t pfAskAt = 0, pfTextAt = 0; static String pfQueue, pfQueuePath;
enum { PF_FIND, PF_PIN, PF_TALK, PF_ADDR };  // what the screen is doing
static void pfPut(const String& s) { if (s == pfText) return; pfText = s; pfLines.clear(); wrapText(pfLines, fold(s), 39); pfTop = 0; pfTextAt = millis(); dirty = true; }
static String pfUrl(const char* p) { return "http://" + pfHost + ":8765" + p; }
static bool pfSay = false;  // false = ask it something, true = make it say exactly this
#ifndef MOTHERLODE_SIM
static WiFiUDP pfUdp;
static void pfShout() { pfUdp.beginPacket(IPAddress(255, 255, 255, 255), 8765); pfUdp.print("motherlode?"); pfUdp.endPacket(); }
static String pfHear() { if (pfUdp.parsePacket() <= 0) return ""; char b[80]; int n = pfUdp.read(b, sizeof b - 1); b[std::max(0, n)] = 0; return strncmp(b, "face!", 5) ? String("") : pfUdp.remoteIP().toString(); }
static void pfUdpOn(bool on) { if (on) pfUdp.begin(8766); else pfUdp.stop(); }
#else
static String simFace; static void pfShout() {} static String pfHear() { String s = simFace; simFace = ""; return s; } static void pfUdpOn(bool) {}
#endif
static bool pfUdpUp = false;
static void pfEnter() { pfHost = prefs.getString("pfhost", ""); pfPin = prefs.getString("pfpin", ""); pfMode = pfHost.length() ? PF_TALK : PF_FIND; pfOk = false; pfNote = ""; pfDraft = ""; pfQueue = ""; pfQueuePath = ""; pfJob = 0; pfAskAt = 0; pfText = ""; pfLines.clear(); pfMood = MO_NEUTRAL; if (wifiSsid.length()) netStart(wifiSsid, wifiPass); }
static void pfLeave() { if (pfUdpUp) pfUdpOn(false); pfUdpUp = false; pfJob = 0; netStop(); }
static void pfAnswer() {  // something came back
  int job = pfJob; pfJob = 0; dirty = true;
  if (httpCode == 401) { pfOk = false; pfMode = PF_PIN; pfDraft = ""; pfNote = pfPin.length() ? "That's not it. Look at its screen" : ""; return; }
  if (httpCode == 429) { pfNote = "Too many wrong PINs. Wait a minute"; return; }
  if (httpCode != 200) { pfOk = false; pfNote = httpCode == 404 ? "Update face_ai.py on the Pi" : "Can't reach it. Is the face running?"; return; }
  pfOk = true; pfNote = ""; JsonDocument d; if (deserializeJson(d, httpBody)) return;
  String m = d["mood"] | "neutral"; pfMood = MO_NEUTRAL; for (int i = 0; i < MO_COUNT; i++) if (m == MOODS[i]) pfMood = i; if (m == "listening") pfMood = MO_HAPPY;
  pfBusy = d["busy"] | false; pfName = String(d["name"] | "Pi Face"); String t = d["text"] | ""; if (t.length()) pfPut(t);
  if (job == 2) pfAskAt = 0;
}
static void pfTick() {
  if (!wifiSsid.length()) { if (!dirty) return; dirty = false; header("Pi Face", 0x07FF); cv.setTextColor(FG); cv.drawString("Open WiFi and join your network first", 6, 40); footer("` back"); push(); return; }
  if (netUp()) {
    if (pfMode == PF_FIND) {
      if (!pfUdpUp) { pfUdpOn(true); pfUdpUp = true; } if (!pfAskAt || millis() - pfAskAt > 1000) { pfAskAt = millis(); pfShout(); dirty = true; }
      String ip = pfHear(); if (ip.length()) { pfHost = ip; prefs.putString("pfhost", ip); pfMode = PF_TALK; pfAskAt = 0; dirty = true; }
    }
    if (pfJob && httpDone) { httpDone = false; pfAnswer(); }
    if (pfMode == PF_TALK && !pfJob && !httpBusy) {
      if (pfQueuePath.length()) { if (httpPost(pfUrl(pfQueuePath.c_str()), pfQueue, pfPin)) { pfJob = 2; pfQueuePath = ""; } }
      else if (!pfAskAt || millis() - pfAskAt > (pfBusy ? 700 : pfOk ? 2000 : 4000)) { pfAskAt = millis(); if (httpGet(pfUrl("/state"), pfPin)) pfJob = 1; }
    }
  }
  static uint32_t last = 0; if (!dirty && millis() - last < (pfMode == PF_TALK ? 60u : 500u)) return;
  dirty = false; last = millis();
  if (pfMode == PF_FIND) { header("Pi Face", 0x07FF, netUp() ? "looking" : "WiFi..."); cv.setTextColor(FG); cv.drawString("Looking for a face on this WiFi", 6, 30); cv.setTextColor(DIM); cv.drawString("The Pi needs the newer face_ai.py,", 6, 48); cv.drawString("and it has to be running.", 6, 59); cv.drawString("a = type its address instead", 6, 77); footer("` back"); push(); return; }
  if (pfMode == PF_PIN) { header("Pi Face", 0x07FF); cv.setTextColor(FG); cv.drawString("The PIN is on the face's own screen.", 6, 34); cv.setTextColor(BAD); cv.drawString(pfNote, 6, 52); cv.setTextColor(DIM); cv.drawString("Type it here, then Enter", 6, 70); inputBar(pfDraft); push(); return; }
  if (pfMode == PF_ADDR) { header("Pi Face", 0x07FF); cv.setTextColor(FG); cv.drawString("Address of the Pi, like 10.0.0.50", 6, 34); cv.setTextColor(DIM); cv.drawString("Leave empty to search again", 6, 50); inputBar(pfDraft); push(); return; }
  header(pfName.length() ? fold(pfName).c_str() : "Pi Face", 0x07FF, pfOk ? pfBusy ? "thinking" : pfSay ? "say this" : "ask" : "not linked");
  // borrow the face drawing from the Bidule app
  int m = biMood, j = biJob; uint32_t at = biAt; biMood = pfMood; biJob = pfBusy ? 1 : 0; biAt = pfTextAt; biFace(millis()); biMood = m; biJob = j; biAt = at;
  int rows = bigText ? 3 : 5; body(); cv.setTextColor(pfNote.length() ? BAD : FG); if (pfNote.length()) cv.drawString(fitPx(pfNote, W - 6), 3, 74); else for (int i = 0; i < rows && pfTop + i < (int)pfLines.size(); i++) cv.drawString(pfLines[pfTop + i], 3, bigText ? 69 + i * 16 : 74 + i * 9);
  cv.setFont(&fonts::Font0); if (!pfNote.length() && pfTop + rows < (int)pfLines.size()) { cv.setTextColor(ACC); cv.drawString("v", W - 8, bigText ? 107 : 110); }
  if (pfDraft.length()) inputBar(pfDraft); else footer(pfSay ? "Tab ask  Ctrl+1-8 mood  Ctrl+p poke" : "Tab say  Ctrl+1-8 mood  Ctrl+p poke");
  push();
}
static void pfSend(const char* path, JsonDocument& d) { if (pfQueuePath.length()) return; String s; serializeJson(d, s); pfQueue = s; pfQueuePath = path; dirty = true; }
static void pfKey(const Key& k) {
  dirty = true; if (k.code == K_ESC || (k.ch == '`' && !pfDraft.length())) { goHome(); return; }
  if (pfMode == PF_FIND) { if (k.ch == 'a') { pfMode = PF_ADDR; pfDraft = ""; } return; }
  if (k.code == K_BKSP) { if (pfDraft.length()) pfDraft.remove(pfDraft.length() - 1); return; }
  if (pfMode == PF_PIN) { if (k.code == K_ENTER && pfDraft.length()) { pfPin = pfDraft; prefs.putString("pfpin", pfPin); pfDraft = ""; pfNote = ""; pfMode = PF_TALK; pfAskAt = 0; } else if (k.ch >= '0' && k.ch <= '9' && pfDraft.length() < 8) pfDraft += k.ch; return; }
  if (pfMode == PF_ADDR) { if (k.code == K_ENTER) { pfDraft.trim(); pfHost = pfDraft; pfDraft = ""; prefs.putString("pfhost", pfHost); pfMode = pfHost.length() ? PF_TALK : PF_FIND; pfAskAt = 0; pfNote = ""; } else if (k.ch && !k.ctrl && pfDraft.length() < 60) pfDraft += k.ch; return; }
  JsonDocument d;
  if (k.code == K_UP) pfTop = std::max(0, pfTop - 1); else if (k.code == K_DOWN) pfTop = std::max(0, std::min((int)pfLines.size() - (bigText ? 3 : 5), pfTop + 1));
  else if (k.code == K_TAB) pfSay = !pfSay;
  else if (k.ctrl && k.ch >= '1' && k.ch <= '8') { d["mood"] = MOODS[k.ch - '1']; pfSend("/mood", d); }
  else if (k.ctrl && k.ch == 'p') { d["poke"] = true; pfSend("/poke", d); }
  else if (k.ctrl && k.ch == 'a') { pfMode = PF_ADDR; pfDraft = pfHost; }
  else if (k.code == K_ENTER) { pfDraft.trim(); if (!pfDraft.length()) return; if (pfQueuePath.length() || (pfBusy && !pfSay)) { pfNote = "Hang on, it's still thinking"; return; } d["text"] = pfDraft; pfSend(pfSay ? "/say" : "/ask", d); if (!pfSay) pfBusy = true; pfDraft = ""; }
  else if (k.ch && !k.ctrl && pfDraft.length() < 300) pfDraft += k.ch;
}
