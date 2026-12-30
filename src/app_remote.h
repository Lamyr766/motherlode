// Remote: one-key TV remotes that need no SD card, a library of thousands more on the card, and Flipper-style .ir files of your own in /ir.
#pragma once
#include "ir.h"
#include "irpack.h"
static bool isExt(const String& n, std::initializer_list<const char*> l);
#ifndef MOTHERLODE_SIM
static bool irSend(const ir::Signal& s) {
  rmt_config_t c = RMT_DEFAULT_CONFIG_TX(GPIO_NUM_44, RMT_CHANNEL_0);
  c.tx_config.carrier_en = true; c.tx_config.carrier_freq_hz = s.khz * 1000; c.tx_config.carrier_duty_percent = 33; c.tx_config.carrier_level = RMT_CARRIER_LEVEL_HIGH;
  c.tx_config.idle_output_en = true; c.tx_config.idle_level = RMT_IDLE_LEVEL_LOW;
  if (rmt_config(&c) != ESP_OK || rmt_driver_install(RMT_CHANNEL_0, 0, 0) != ESP_OK) return false;
  std::vector<std::pair<uint32_t, bool>> p; p.reserve(s.t.size() * s.repeat + 16);  // hardware takes at most 32767 us per step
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
struct IrBtn { String name; uint32_t pos; uint8_t func; };
struct IrRow { String name; uint32_t a, b; uint16_t n, k; };  // a list line: category, brand, remote or file
enum { IR_MAIN, IR_CATS, IR_BRANDS, IR_MODELS, IR_SEARCH, IR_FILES, IR_BTNS, IR_FIND };
static int irMode = IR_MAIN, irSel = 0, irTop = 0, irFrom = IR_MAIN; static String irMsg, irQuery, irTitle; static uint32_t irMsgAt = 0, irTyped = 0; static bool irMore = false;
static std::vector<IrBtn> irBtns; static std::vector<IrRow> irRows; static irp::Pack irLib; static const char* IR_PACK = "/ir/remotes.mlr";
struct IrPlace { int mode, sel, top; }; static std::vector<IrPlace> irWay; static int irCat = 0; static IrRow irBrandRow;
// The remote in use: "B|3" built in, "P|date|place|brand|model" from the library, "F|path" a file. Saved ones are kept, newest first.
static String irNow = "B|0", irNowName; static std::vector<String> irMine; static String irView, irViewName;  // irView = the one being looked at
struct IrCode { uint32_t sig, idx; }; static std::vector<IrCode> irCodes; static int irCode = 0; static bool irTried = false;
static void irSay(const String& s) { irMsg = s; irMsgAt = millis(); dirty = true; }
static uint32_t irHex(const String& s) { uint32_t v = 0; int sh = 0; const char* p = s.c_str(); char* e; while (sh < 32) { unsigned long b = strtoul(p, &e, 16); if (e == p) break; v |= (uint32_t)(b & 255) << sh; sh += 8; p = e; } return v; }
static bool irFromFile(const String& path, uint32_t pos, ir::Signal& s) {
  File f = SD.open(path.c_str());
  if (!f || !f.seek(pos)) return false;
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
    else if (key == "frequency") s.khz = constrain(v.toInt() / 1000, 20, 60);
    else if (key == "data") { const char* p = v.c_str(); char* e; while (s.t.size() < 1200) { unsigned long u = strtoul(p, &e, 10); if (e == p) break; s.t.push_back(std::min(u, 200000UL)); p = e; } }
  }
  if (raw) { if (s.t.empty()) return false; if (s.t.size() % 2) s.t.push_back(20000); return true; }
  return ir::encode(std::string(proto.c_str()), a, c, s);
}
static bool irLibOpen() { if (irLib.ready()) return true; return mountSd() && irLib.open(IR_PACK); }
static String irPart(const String& s, int n) { int a = 0; while (n--) { int b = s.indexOf('|', a); if (b < 0) return ""; a = b + 1; } int b = s.indexOf('|', a); return b < 0 ? s.substring(a) : s.substring(a, b); }
static String irKeyFor(const irp::Entry& e) { return "P|" + String((unsigned long)irLib.date) + "|" + String((unsigned long)e.at) + "|" + e.brand + "|" + e.model; }
static bool irOpen(const String& id, String& name) {  // loads its buttons
  irBtns.clear(); if (id[0] == 'B') { name = ir::BRANDS[constrain((int)id.substring(2).toInt(), 0, ir::BRAND_N - 1)].name; return true; }
  if (id[0] == 'F') {
    String path = id.substring(2); name = baseName(path); if (isExt(name, {".ir"})) name = name.substring(0, name.length() - 3); name = fold(name); File f = mountSd() ? SD.open(path.c_str()) : File(); if (!f) return false;
    while (f.available() && irBtns.size() < 250) { String s = f.readStringUntil('\n'); s.trim(); if (s.startsWith("name:")) { String n = s.substring(5); n.trim(); n = fold(n); irBtns.push_back({n, (uint32_t)f.position(), (uint8_t)ir::func(n.c_str())}); } }
    return irBtns.size() > 0;
  }
  String br = irPart(id, 3), mo = irPart(id, 4); name = br + " " + mo; if (!irLibOpen()) return false; irp::Entry e;
  if (irPart(id, 1).toInt() != (int)irLib.date || !irLib.entry(irPart(id, 2).toInt(), e) || br != e.brand || mo != e.model) {  // a newer library: look it up by name
    irLib.go(irLib.idx); bool hit = false; while (!hit && irLib.where() < irLib.idxEnd && irLib.next(e)) hit = br == e.brand && mo == e.model; if (!hit) return false;
  }
  irLib.go(e.rec); char n[24]; uint8_t fn; uint32_t sig; for (int i = 0; i < e.n && irLib.button(fn, n, sizeof n, sig); i++) irBtns.push_back({n, sig, fn}); return irBtns.size() > 0;
}
static bool irSignal(const String& id, const IrBtn& b, ir::Signal& s) { return id[0] == 'F' ? irFromFile(id.substring(2), b.pos, s) : irLibOpen() && irLib.signal(b.pos, s); }
static void irDo(bool made, const ir::Signal& s) { irSay(made ? (irSend(s) ? "sent" : "IR error") : "can't send this"); }
static void irLoadMine() { irMine.clear(); String all = prefs.getString("irmine", ""); int a = 0; while (a < (int)all.length()) { int b = all.indexOf('\n', a); if (b < 0) b = all.length(); if (b > a) irMine.push_back(all.substring(a, b)); a = b + 1; } }
static void irSaveMine() { String all; for (auto& m : irMine) all += m + "\n"; prefs.putString("irmine", all); }
static void irUse(const String& id) { irNow = id; prefs.putString("irnow", id); if (!irOpen(id, irNowName)) irSay(id[0] == 'P' ? "library not on SD" : "file is gone"); }
static void irKeep(const String& id) { irMine.erase(std::remove(irMine.begin(), irMine.end(), id), irMine.end()); irMine.insert(irMine.begin(), id); if (irMine.size() > 9) irMine.resize(9); irSaveMine(); irWay.clear(); irRows.clear(); irMode = IR_MAIN; irUse(id); }
static bool irLoad(const String& path) { irView = "F|" + path; if (!irOpen(irView, irViewName)) return false; irMode = IR_BTNS; irFrom = IR_MAIN; irSel = irTop = 0; irWay.clear(); return true; }  // from Files
static void irEnter() { irLoadMine(); irMsg = ""; irNow = prefs.getString("irnow", ("B|" + String(constrain(prefs.getInt("irbrand", 0), 0, ir::BRAND_N - 1))).c_str()); if (irMode != IR_BTNS || !irBtns.size()) { irMode = IR_MAIN; irWay.clear(); irUse(irNow); } }
static void irLeave() { irLib.close(); irRows.clear(); irRows.shrink_to_fit(); irBtns.clear(); irBtns.shrink_to_fit(); irCodes.clear(); irCodes.shrink_to_fit(); irWay.clear(); irMode = IR_MAIN; irQuery = ""; }
static void irFind(const String& dir, int depth) {
  File d = SD.open(dir.c_str()); if (!d || !d.isDirectory()) return;
  while (irRows.size() < 200) { File f = d.openNextFile(); if (!f) break; String n = baseName(f.name()), p = dir + "/" + n; if (n[0] == '.') continue; if (f.isDirectory()) { if (depth) irFind(p, depth - 1); } else if (isExt(n, {".ir"})) irRows.push_back({p, 0, 0, 0, 0}); }
}
static void irFill() {  // the list for where we are
  irRows.clear(); irMore = false; irp::Cat c; char nm[25];
  if (irMode == IR_CATS) { for (int i = 0; irLibOpen() && i < irLib.cats; i++) if (irLib.cat(i, c) && c.brands) irRows.push_back({c.name, c.table, 0, (uint16_t)c.brands, (uint16_t)i}); irRows.push_back({"My own .ir files", 0, 0, 0, 999}); }
  else if (irMode == IR_BRANDS && irLib.cat(irCat, c)) { irLib.go(c.table); for (uint32_t i = 0; i < c.brands; i++) { IrRow r; r.a = irLib.u32(); irLib.u32(); r.b = irLib.u32(); r.k = irLib.u16(); r.n = irLib.u16(); irLib.str(nm, sizeof nm); if (irLib.bad) break; r.name = nm; irRows.push_back(r); } }
  else if (irMode == IR_MODELS) { if (irBrandRow.k) irRows.push_back({"Find mine: try " + String((int)irBrandRow.k) + " code" + (irBrandRow.k > 1 ? "s" : ""), irBrandRow.b, 0, irBrandRow.k, 999}); irLib.go(irBrandRow.a); irp::Entry e; for (int i = 0; i < irBrandRow.n && irLib.next(e); i++) irRows.push_back({e.model, e.at, 0, e.n, 0}); }
  else if (irMode == IR_FILES) { if (mountSd()) irFind("/ir", 4); std::sort(irRows.begin(), irRows.end(), [](const IrRow& a, const IrRow& b) { return a.name < b.name; }); }
  else if (irMode == IR_SEARCH && irLibOpen()) {
    std::vector<String> w; String q = irQuery + " ", t; for (char ch : q) if (ch == ' ') { if (t.length()) w.push_back(t); t = ""; } else t += String((char)tolower(ch)); if (w.empty()) return;
    std::vector<String> cn; for (int i = 0; i < irLib.cats; i++) { String s = irLib.cat(i, c) ? c.name : ""; s.toLowerCase(); cn.push_back(s); }
    irLib.go(irLib.idx); irp::Entry e; while (irLib.where() < irLib.idxEnd && irLib.next(e)) {
      char l[110]; snprintf(l, sizeof l, "%s %s %s", e.brand, e.model, e.cat < cn.size() ? cn[e.cat].c_str() : ""); for (char* c = l; *c; c++) *c = tolower(*c); bool ok = true; for (auto& x : w) if (!strstr(l, x.c_str())) { ok = false; break; } if (!ok) continue; String h = String(e.brand) + " " + e.model;
      if (irRows.size() >= 80) { irMore = true; break; } irRows.push_back({h, e.at, 0, e.n, 0});
    }
  }
}
static void irGoTo(int mode) { irWay.push_back({irMode, irSel, irTop}); irMode = mode; irSel = irTop = 0; irFill(); }
static void irBack() { if (irWay.empty()) { irMode = IR_MAIN; irRows.clear(); irUse(irNow); return; } IrPlace p = irWay.back(); irWay.pop_back(); if (p.mode == IR_MAIN) { irMode = IR_MAIN; irRows.clear(); irUse(irNow); return; } irMode = p.mode; irFill(); irSel = std::max(0, std::min(p.sel, (int)irRows.size() - 1)); irTop = p.top; }
static void irShow(const String& id) { irView = id; if (!irOpen(id, irViewName)) { irSay("nothing in it"); return; } irWay.push_back({irMode, irSel, irTop}); irMode = IR_BTNS; irSel = irTop = 0; }
static int irCount() { return irMode == IR_BTNS ? irBtns.size() : irRows.size(); }
static void irTick() {
  if (irMsg.length() && millis() - irMsgAt > 900) { irMsg = ""; dirty = true; }
  if (irMode == IR_SEARCH && irTyped && millis() - irTyped > 250) { irTyped = 0; irSel = irTop = 0; irFill(); dirty = true; }
  if (!dirty) return;
  dirty = false; char b[48];
  if (irMode == IR_MAIN) {
    bool B = irNow[0] == 'B'; header("Remote", 0xFBE0, fitPx(irNowName, 170).c_str()); cv.setTextColor(FG);
    static const char* L[] = {"p  power", "= - volume", "m  mute", "] [ channel", "arrows + Enter", "h  home", "bksp  back", "i  input"};
    for (int i = 0; i < 8; i++) cv.drawString(L[i], i % 2 ? 126 : 8, 20 + i / 2 * 14);
    cv.setTextColor(ACC); cv.drawString("f  find a remote for anything", 8, 80); cv.setTextColor(DIM); cv.drawString(B ? "Point the top edge at the TV" : "0-9 numbers   a  all its buttons", 8, 94); if (!B) cv.drawString("x  take off my list", 8, 106); else if (irMine.size()) cv.drawString("Yours come first on Tab", 8, 106);
    footer("Tab next remote   ` back");
  } else if (irMode == IR_FIND) {
    header("Find mine", 0xFBE0, irBrandRow.name.c_str()); snprintf(b, sizeof b, "Code %d of %d", irCode + 1, (int)irCodes.size()); cv.setTextDatum(middle_center); cv.setFont(&fonts::Font4); cv.setTextColor(ACC); cv.drawString(b, W / 2, 36); cv.setFont(&fonts::Font0); cv.setTextDatum(top_left); cv.setTextColor(FG);
    cv.drawString("Point the top edge at it.", 8, 58); cv.drawString("Enter     send this power code", 8, 72); cv.drawString("right     next code and send", 8, 84); cv.drawString("left      previous one and send", 8, 96); cv.setTextColor(irTried ? GOOD : DIM); cv.drawString("y         it turned on or off!", 8, 108); footer("` back");
  } else {
    int n = irCount(); if (irMode == IR_CATS && irLib.ready()) snprintf(b, sizeof b, "%lu remotes", (unsigned long)irLib.remotes); else if (irMode == IR_SEARCH) snprintf(b, sizeof b, irTyped ? "..." : irMore ? "first %d" : "%d found", n); else snprintf(b, sizeof b, "%d", n);
    header(irMode == IR_CATS ? "Type to search" : irMode == IR_BRANDS ? irTitle.c_str() : irMode == IR_MODELS ? irBrandRow.name.c_str() : irMode == IR_FILES ? "My .ir files" : irMode == IR_SEARCH ? "Search" : fitPx(irViewName, 180).c_str(), 0xFBE0, b);
    if (irMode == IR_CATS && !irLib.ready()) { cv.setTextColor(BAD); cv.drawString("No library. Put remotes.mlr in the ir", 4, 48); cv.drawString("folder on the SD card.", 4, 60); }
    if (irMode == IR_FILES && !n) { cv.setTextColor(DIM); cv.drawString("Put .ir files in a folder called ir", 4, 40); cv.drawString("on the SD card (Flipper format).", 4, 52); }
    body(); int rows = rowsFor(9, 12) - (irMode == IR_SEARCH ? 1 : 0);
    for (int r = 0; r < rows && irTop + r < n; r++) {
      int i = irTop + r, y = TOP + 2 + r * lineH(12); if (i == irSel) cv.fillRect(0, y - 2, W, lineH(12), SEL); bool act = irMode != IR_BTNS && irRows[i].k == 999; String t = irMode == IR_BTNS ? irBtns[i].name : irMode == IR_FILES ? fold(baseName(irRows[i].name)) : irRows[i].name;
      cv.setTextColor(act ? ACC : FG); cv.drawString(fitPx(t, W - 40), 4, y - up()); if (irMode != IR_BTNS && irRows[i].n && !act) { cv.setTextColor(DIM); cv.setTextDatum(top_right); cv.drawString(String((int)irRows[i].n), W - 4, y - up()); cv.setTextDatum(top_left); }
    }
    cv.setFont(&fonts::Font0);
    if (irMode == IR_SEARCH) inputBar(irQuery); else footer(irMode == IR_BTNS ? "Enter send   s use this one   ` back" : "Enter open   type to search   ` back");
  }
  if (irMsg.length()) { int w = std::max(120, (int)irMsg.length() * 6 + 16); cv.fillRoundRect(120 - w / 2, 104, w, 18, 4, ACC); cv.setTextColor(BG); cv.setTextDatum(middle_center); cv.drawString(irMsg, 120, 113); cv.setTextDatum(top_left); }
  push();
}
static void irMainKey(const Key& k, int nav) {
  int fn = 0; static const struct { char c; uint8_t f; } H[] = {{'p', 1}, {'=', 2}, {'+', 2}, {'-', 3}, {'m', 4}, {']', 5}, {'[', 6}, {'h', 12}, {'i', 14}}; for (auto& h : H) if (k.ch == h.c) fn = h.f; if (k.ch >= '0' && k.ch <= '9') fn = ir::DIGIT + k.ch - '0';
  if (!fn) switch (nav) { case K_UP: fn = 7; break; case K_DOWN: fn = 8; break; case K_LEFT: fn = 9; break; case K_RIGHT: fn = 10; break; case K_ENTER: fn = 11; break; case K_BKSP: fn = 13; break; }
  if (fn) {
    ir::Signal s; if (irNow[0] == 'B') { const ir::Brand& b = ir::BRANDS[constrain((int)irNow.substring(2).toInt(), 0, ir::BRAND_N - 1)]; uint32_t c = fn < 15 ? (&b.power)[fn - 1] : ir::NA; if (c == ir::NA) irSay("not on this one"); else irDo(ir::builtin(b, c, s), s); return; }
    for (int want : {fn, fn == 1 ? 17 : 0, fn == 1 ? 16 : 0}) if (want) for (auto& b : irBtns) if (b.func == want) { irDo(irSignal(irNow, b, s), s); return; }
    irSay("not on this one"); return;
  }
  if (k.code == K_TAB) { std::vector<String> all = irMine; for (int i = 0; i < ir::BRAND_N; i++) all.push_back("B|" + String(i)); size_t i = std::find(all.begin(), all.end(), irNow) - all.begin(); irUse(all[(i + 1) % all.size()]); }
  else if (k.ch == 'f') { irWay.clear(); irGoTo(IR_CATS); }
  else if (k.ch == 'a' && irNow[0] != 'B') irShow(irNow);
  else if (k.ch == 'x' && irNow[0] != 'B') { irMine.erase(std::remove(irMine.begin(), irMine.end(), irNow), irMine.end()); irSaveMine(); irUse(irMine.size() ? irMine[0] : String("B|0")); irSay("off the list"); }
  else if (nav == K_ESC) goHome();
}
static void irTry() { ir::Signal s; irTried = true; irDo(irLib.signal(irCodes[irCode].sig, s), s); }
static void irKey(const Key& k) {
  dirty = true; int nav = navCode(k); if (irMode == IR_MAIN) { irMainKey(k, nav); return; }
  if (irMode == IR_FIND) {
    if (nav == K_ESC) { irBack(); return; } int n = irCodes.size(); if (nav == K_ENTER) irTry(); else if (nav == K_RIGHT) { irCode = (irCode + 1) % n; irTry(); } else if (nav == K_LEFT) { irCode = (irCode + n - 1) % n; irTry(); }
    else if (k.ch == 'y') { irp::Entry e; if (irLib.entry(irCodes[irCode].idx, e)) { irKeep(irKeyFor(e)); irSay("Saved. Try volume too"); } } return;
  }
  if (irMode == IR_SEARCH) {
    if (k.code == K_BKSP) { if (irQuery.length()) { irQuery.remove(irQuery.length() - 1); irTyped = millis(); } if (!irQuery.length()) irBack(); return; }
    if (k.ch && !k.ctrl && nav != K_UP && nav != K_DOWN && nav != K_ENTER && nav != K_ESC && k.ch != ',' && k.ch != '/' && irQuery.length() < 30) { irQuery += k.ch; irTyped = millis(); return; }
  }
  int n = irCount(), rows = rowsFor(9, 12) - (irMode == IR_SEARCH ? 1 : 0);
  if (nav == K_ESC) { irBack(); return; }
  if (nav == K_UP) irSel = std::max(0, irSel - 1); if (nav == K_DOWN) irSel = std::max(0, std::min(n - 1, irSel + 1)); if (nav == K_LEFT) irSel = std::max(0, irSel - rows); if (nav == K_RIGHT) irSel = std::max(0, std::min(n - 1, irSel + rows));
  if (irSel < irTop) irTop = irSel; if (irSel > irTop + rows - 1) irTop = irSel - rows + 1;
  if (irMode == IR_BTNS) { if (nav == K_ENTER && irSel < n) { ir::Signal s; irDo(irSignal(irView, irBtns[irSel], s), s); } else if (k.ch == 's') { String v = irView; irKeep(v); irSay("Saved as yours"); } return; }
  if (irMode != IR_SEARCH && irLib.ready() && isalnum((unsigned char)k.ch)) { irWay.push_back({irMode, irSel, irTop}); irMode = IR_SEARCH; irRows.clear(); irQuery = String(k.ch); irTyped = millis(); irSel = irTop = 0; return; }
  if (nav != K_ENTER || irSel >= n) return; IrRow r = irRows[irSel];
  if (irMode == IR_CATS) { if (r.k == 999) irGoTo(IR_FILES); else { irCat = r.k; irTitle = r.name; irGoTo(IR_BRANDS); } }
  else if (irMode == IR_BRANDS) { irBrandRow = r; irGoTo(IR_MODELS); }
  else if (irMode == IR_FILES) irShow("F|" + r.name);
  else if (irMode == IR_MODELS && r.k == 999) { irCodes.clear(); irLib.go(r.a); for (int i = 0; i < r.n && !irLib.bad; i++) { uint32_t a = irLib.u32(), b = irLib.u32(); if (!irLib.bad) irCodes.push_back({a, b}); } if (irCodes.empty()) return; irCode = 0; irTried = false; irWay.push_back({irMode, irSel, irTop}); irMode = IR_FIND; }
  else { irp::Entry e; if (irLib.entry(r.a, e)) irShow(irKeyFor(e)); }
}
