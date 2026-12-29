// Infrared remote: built-in TV brands, plus Flipper-style .ir files from the SD card (/ir folder).
#pragma once
#include "ir.h"
static int irBrand = 0, irMode = 0, irSel = 0, irTop = 0;  // mode 0 brand, 1 file list, 2 buttons in a file
static String irMsg, irPath; static uint32_t irMsgAt = 0;
struct IrBtn { String name; uint32_t pos; };
static std::vector<IrBtn> irBtns; static std::vector<String> irFiles;
#ifndef MOTHERLODE_SIM
static bool irSend(const ir::Signal& s) {
  rmt_config_t c = RMT_DEFAULT_CONFIG_TX(GPIO_NUM_44, RMT_CHANNEL_0);
  c.tx_config.carrier_en = true; c.tx_config.carrier_freq_hz = s.khz * 1000; c.tx_config.carrier_duty_percent = 33; c.tx_config.carrier_level = RMT_CARRIER_LEVEL_HIGH;
  c.tx_config.idle_output_en = true; c.tx_config.idle_level = RMT_IDLE_LEVEL_LOW;
  if (rmt_config(&c) != ESP_OK || rmt_driver_install(RMT_CHANNEL_0, 0, 0) != ESP_OK) return false;
  std::vector<std::pair<uint32_t, bool>> p;  // hardware takes at most 32767 us per step
  for (int r = 0; r < s.repeat; r++) for (size_t i = 0; i < s.t.size(); i++) for (uint32_t u = s.t[i]; u;) { uint32_t n = std::min<uint32_t>(u, 32000); p.push_back({n, i % 2 == 0}); u -= n; }
  if (p.size() % 2) p.push_back({100, false});
  std::vector<rmt_item32_t> it(p.size() / 2);
  for (size_t i = 0; i < it.size(); i++) { it[i].duration0 = p[2 * i].first; it[i].level0 = p[2 * i].second; it[i].duration1 = p[2 * i + 1].first; it[i].level1 = p[2 * i + 1].second; }
  esp_err_t e = rmt_write_items(RMT_CHANNEL_0, it.data(), it.size(), true);
  rmt_driver_uninstall(RMT_CHANNEL_0);
  return e == ESP_OK;
}
#else
static ir::Signal simIr;
static bool irSend(const ir::Signal& s) { simIr = s; return true; }
#endif
static void irSay(const String& s) { irMsg = s; irMsgAt = millis(); dirty = true; }
static uint32_t irHex(const String& s) { uint32_t v = 0; int sh = 0; const char* p = s.c_str(); char* e; while (sh < 32) { unsigned long b = strtoul(p, &e, 16); if (e == p) break; v |= (uint32_t)(b & 255) << sh; sh += 8; p = e; } return v; }
static bool irLoad(const String& path) {
  irBtns.clear();
  File f = SD.open(path.c_str());
  if (!f) return false;
  while (f.available() && irBtns.size() < 150) { String s = f.readStringUntil('\n'); s.trim(); if (s.startsWith("name:")) { String n = s.substring(5); n.trim(); irBtns.push_back({fold(n), (uint32_t)f.position()}); } }
  irPath = path; irMode = 2; irSel = irTop = 0;
  return irBtns.size() > 0;
}
static bool irFromFile(int i, ir::Signal& s) {
  File f = SD.open(irPath.c_str());
  if (!f || !f.seek(irBtns[i].pos)) return false;
  String proto; uint32_t a = 0, c = 0; s = ir::Signal(); bool raw = false;
  while (f.available()) {
    String l = f.readStringUntil('\n'); l.trim();
    if (l.startsWith("name:") || l.startsWith("#")) break;
    int k = l.indexOf(':'); if (k < 0) continue;
    String key = l.substring(0, k), v = l.substring(k + 1); v.trim();
    if (key == "type") raw = v == "raw";
    else if (key == "protocol") proto = v;
    else if (key == "address") a = irHex(v);
    else if (key == "command") c = irHex(v);
    else if (key == "frequency") s.khz = constrain(v.toInt() / 1000, 30, 60);
    else if (key == "data") { const char* p = v.c_str(); char* e; while (s.t.size() < 1200) { unsigned long u = strtoul(p, &e, 10); if (e == p) break; s.t.push_back(std::min(u, 200000UL)); p = e; } }
  }
  if (raw) { if (s.t.empty()) return false; if (s.t.size() % 2) s.t.push_back(20000); return true; }
  return ir::encode(std::string(proto.c_str()), a, c, s);
}
static void irEnter() { irBrand = constrain(prefs.getInt("irbrand", 0), 0, (int)(sizeof ir::BRANDS / sizeof ir::BRANDS[0]) - 1); irMsg = ""; if (irMode == 1) irMode = 0; }
static void irTick() {
  if (irMsg.length() && millis() - irMsgAt > 900) { irMsg = ""; dirty = true; }
  if (!dirty) return;
  dirty = false;
  header("Remote", 0xFBE0, irMode ? baseName(irPath).substring(0, 12).c_str() : ir::BRANDS[irBrand].name);
  cv.setTextColor(FG);
  if (irMode == 0) {
    static const char* L[] = {"p  power", "= - volume", "m  mute", "] [ channel", "arrows + Enter", "h  home", "bksp  back", "i  input"};
    for (int i = 0; i < 8; i++) cv.drawString(L[i], i % 2 ? 126 : 8, 24 + i / 2 * 15);
    cv.setTextColor(DIM); cv.drawString("Point the top edge at the TV", 8, 90);
    footer("Tab brand   f remotes from SD   ` back");
  } else {
    size_t n = irMode == 1 ? irFiles.size() : irBtns.size();
    if (!n) { cv.setTextColor(DIM); cv.drawString("Put .ir files in a folder called ir", 4, 40); cv.drawString("on the SD card (Flipper format).", 4, 52); }
    body();
    for (int r = 0; r < rowsFor(9, 12) && irTop + r < (int)n; r++) { int i = irTop + r, y = TOP + 2 + r * lineH(12); if (i == irSel) cv.fillRect(0, y - 2, W, lineH(12), SEL); cv.drawString(fitPx(irMode == 1 ? fold(baseName(irFiles[i])) : irBtns[i].name, W - 8), 4, y - up()); }
    cv.setFont(&fonts::Font0);
    footer(irMode == 1 ? "Enter open   ` back" : "Enter send   ` back");
  }
  if (irMsg.length()) { cv.fillRoundRect(60, 104, 120, 18, 4, ACC); cv.setTextColor(BG); cv.setTextDatum(middle_center); cv.drawString(irMsg, 120, 113); cv.setTextDatum(top_left); }
  push();
}
static void irFind(const String& dir, int depth) {
  File d = SD.open(dir.c_str()); if (!d || !d.isDirectory()) return;
  while (irFiles.size() < 200) { File f = d.openNextFile(); if (!f) break; String n = baseName(f.name()), p = dir + "/" + n; if (n[0] == '.') continue; if (f.isDirectory()) { if (depth) irFind(p, depth - 1); } else if (n.endsWith(".ir")) irFiles.push_back(p); }
}
static void irKey(const Key& k) {
  dirty = true;
  int nav = navCode(k);
  if (irMode) {
    int n = irMode == 1 ? irFiles.size() : irBtns.size();
    if (nav == K_ESC) { irMode = 0; return; }
    if (nav == K_UP) irSel = std::max(0, irSel - 1);
    if (nav == K_DOWN) irSel = std::max(0, std::min(n - 1, irSel + 1));
    if (irSel < irTop) irTop = irSel;
    int last = rowsFor(9, 12) - 1;
    if (irSel > irTop + last) irTop = irSel - last;
    if (nav == K_ENTER && irSel < n) {
      if (irMode == 1) { String p = irFiles[irSel]; if (!irLoad(p)) irSay("nothing in it"); }
      else { ir::Signal s; irSay(irFromFile(irSel, s) ? (irSend(s) ? "sent" : "IR error") : "can't send this"); }
    }
    return;
  }
  const ir::Brand& b = ir::BRANDS[irBrand]; uint32_t c = ir::NA; bool known = true;
  switch (k.ch) { case 'p': c = b.power; break; case '=': case '+': c = b.volUp; break; case '-': c = b.volDn; break; case 'm': c = b.mute; break; case ']': c = b.chUp; break; case '[': c = b.chDn; break; case 'h': c = b.home; break; case 'i': c = b.input; break; default: known = false; }
  if (!known) { known = true; switch (nav) { case K_UP: c = b.up; break; case K_DOWN: c = b.down; break; case K_LEFT: c = b.left; break; case K_RIGHT: c = b.right; break; case K_ENTER: c = b.ok; break; case K_BKSP: c = b.back; break; default: known = false; } }
  if (known) { ir::Signal s; if (c == ir::NA) irSay("not on this TV"); else if (ir::encode(b.proto, b.addr, c, s)) irSay(irSend(s) ? "sent" : "IR error"); return; }
  if (k.code == K_TAB) { irBrand = (irBrand + 1) % (sizeof ir::BRANDS / sizeof ir::BRANDS[0]); prefs.putInt("irbrand", irBrand); }
  else if (k.ch == 'f') { irFiles.clear(); if (mountSd()) irFind("/ir", 2); std::sort(irFiles.begin(), irFiles.end()); irMode = 1; irSel = irTop = 0; irPath = "SD"; }
  else if (nav == K_ESC) goHome();
}
