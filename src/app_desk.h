// Desk apps: To-do, Calendar, Contacts, QR code and Units. Everything is kept as plain text in /motherlode on the SD card.
#pragma once
// A one-line question, shared by the apps here and by Sketch and Login codes.
static String dkQ, dkIn; static void (*dkDone)(const String&) = nullptr; static bool dkHide = false;
static void dkAsk(const String& q, const String& start, void (*fn)(const String&), bool hide = false) { dkQ = q; dkIn = start; dkDone = fn; dkHide = hide; dirty = true; }
static void dkDraw(const char* title, uint16_t c) { header(title, c); std::vector<String> v; wrapText(v, dkQ, 38); body(); cv.setTextColor(FG); for (size_t i = 0; i < v.size() && i < 6; i++) cv.drawString(v[i], 4, TOP + 6 + i * lineH(12)); String s = dkIn; if (dkHide) for (size_t i = 0; i < s.length(); i++) s[i] = '*'; inputBar(s); push(); }
static void dkKey(const Key& k) {
  dirty = true; if (k.code == K_ESC) { dkDone = nullptr; dkIn = ""; return; } if (k.code == K_BKSP) { if (dkIn.length()) dkIn.remove(dkIn.length() - 1); return; }
  if (k.code == K_ENTER) { auto f = dkDone; String s = dkIn; dkDone = nullptr; dkIn = ""; s.trim(); f(s); return; } if (k.ch && !k.ctrl && dkIn.length() < 160) dkIn += k.ch;
}
static bool dkSave(const char* path, const String& s) {  // write a copy first, so a full card or a pulled battery can't eat the old one
  if (!mountSd()) return false; String t = String(path) + ".tmp"; SD.remove(t.c_str()); File f = SD.open(t.c_str(), FILE_WRITE); if (!f) return false; size_t n = f.print(s); f.close(); File g = SD.open(t.c_str()); bool ok = g && n == s.length() && g.size() == s.length(); if (g) g.close(); if (!ok) { SD.remove(t.c_str()); return false; } SD.remove(path); return SD.rename(t.c_str(), path);
}
static bool dkLoad(const char* path, std::vector<String>& out) {  // false = no card
  out.clear(); if (!mountSd()) return false; String t = String(path) + ".tmp"; if (!SD.exists(path) && SD.exists(t.c_str())) SD.rename(t.c_str(), path); File f = SD.open(path); while (f && f.available() && out.size() < 500) { String s = f.readStringUntil('\n'); s.replace("\r", ""); out.push_back(s); } return true;
}
static void dkMove(int nav, int n, int rows, int& sel, int& top) { if (nav == K_UP) sel--; if (nav == K_DOWN) sel++; if (nav == K_LEFT) sel -= rows; if (nav == K_RIGHT) sel += rows; sel = std::max(0, std::min(n - 1, sel)); if (sel < top) top = sel; if (sel > top + rows - 1) top = sel - rows + 1; top = std::max(0, std::min(top, std::max(0, n - rows))); }

// ---------- To-do ----------
struct TdItem { String t; bool done, hot; }; static std::vector<TdItem> tdL; static TdItem tdGone; static int tdSel = 0, tdTop = 0, tdGoneAt = -1, tdEdit = -1; static String tdMsg; static const char* TD_FILE = "/motherlode/todo.md";
static void tdSave() { String s; for (auto& i : tdL) s += String(i.done ? "- [x] " : "- [ ] ") + (i.hot ? "! " : "") + i.t + "\n"; tdMsg = dkSave(TD_FILE, s) ? "" : "NOT SAVED, check SD"; }
static void tdEnter() {
  tdL.clear(); tdMsg = ""; tdSel = tdTop = 0; tdGoneAt = -1; std::vector<String> v; if (!dkLoad(TD_FILE, v)) { tdMsg = "No SD card"; return; }
  for (String& s : v) { s.trim(); if (!s.length()) continue; TdItem i = {"", false, false}; if (s.startsWith("- [")) { i.done = s[3] == 'x' || s[3] == 'X'; s = s.substring(5); s.trim(); } if (s.startsWith("! ")) { i.hot = true; s = s.substring(2); } i.t = s; tdL.push_back(i); }
}
static void tdPut(const String& s) { if (!s.length()) return; if (tdEdit >= 0 && tdEdit < (int)tdL.size()) tdL[tdEdit].t = s; else if (tdL.size() < 300) { int at = 0; while (at < (int)tdL.size() && !tdL[at].done) at++; tdL.insert(tdL.begin() + at, {s, false, false}); tdSel = at; } dkMove(0, tdL.size(), rowsFor(9, 12), tdSel, tdTop); tdSave(); }
static void tdTick() {
  if (!dirty) return; dirty = false; if (dkDone) { dkDraw("To-do", 0xFFE0); return; } int left = 0; for (auto& i : tdL) left += !i.done; char b[24]; snprintf(b, sizeof b, "%d to do", left); header("To-do", 0xFFE0, tdMsg.length() ? tdMsg.c_str() : b); body(); int rows = rowsFor(9, 12), lh = lineH(12);
  for (int r = 0; r < rows && tdTop + r < (int)tdL.size(); r++) { auto& i = tdL[tdTop + r]; int y = TOP + 2 + r * lh; if (tdTop + r == tdSel) cv.fillRect(0, y - 2, W, lh, SEL); cv.drawRect(4, y, 8, 8, i.done ? DIM : i.hot ? BAD : FG); if (i.done) { cv.drawLine(5, y + 4, 7, y + 6, GOOD); cv.drawLine(7, y + 6, 11, y + 1, GOOD); } cv.setTextColor(i.done ? DIM : i.hot ? ACC : FG); String t = fitPx(fold(i.t), W - 20); cv.drawString(t, 17, y - up()); if (i.done) cv.drawFastHLine(17, y + 4 + up(), cv.textWidth(t.c_str()), DIM); }
  cv.setFont(&fonts::Font0); if (tdL.empty()) { cv.setTextColor(DIM); cv.drawString("Nothing here. Press a to add something.", 4, 40); } footer(tdGoneAt >= 0 ? "Deleted. z puts it back   ` back" : "Enter tick  a add  e edit  ! rush  d del"); push();
}
static void tdKey(const Key& k) {
  if (dkDone) { dkKey(k); return; } dirty = true; int n = navCode(k), c = tdL.size(); if (n == K_ESC) { goHome(); return; } if (n && n != K_ENTER) dkMove(n, c, rowsFor(9, 12), tdSel, tdTop); bool on = tdSel < c;
  if (k.ch == 'z' && tdGoneAt >= 0) { tdSel = std::min(tdGoneAt, c); tdL.insert(tdL.begin() + tdSel, tdGone); tdGoneAt = -1; tdSave(); return; } if (k.ch != 'z' && !n) tdGoneAt = -1;
  if (k.ch == 'a') { tdEdit = -1; dkAsk("What needs doing?", "", tdPut); } if (k.ch == 'e' && on) { tdEdit = tdSel; dkAsk("Change it:", tdL[tdSel].t, tdPut); } if ((k.ch == '!' || k.ch == '1') && on) { tdL[tdSel].hot = !tdL[tdSel].hot; tdSave(); } if ((n == K_ENTER || k.ch == ' ') && on) { tdL[tdSel].done = !tdL[tdSel].done; tdSave(); }
  if (k.ch == 'd' && on) { tdGone = tdL[tdSel]; tdGoneAt = tdSel; tdL.erase(tdL.begin() + tdSel); dkMove(0, c - 1, rowsFor(9, 12), tdSel, tdTop); tdSave(); } if (k.ch == 'x') { tdL.erase(std::remove_if(tdL.begin(), tdL.end(), [](const TdItem& i) { return i.done; }), tdL.end()); dkMove(0, tdL.size(), rowsFor(9, 12), tdSel, tdTop); tdSave(); }
}

// ---------- Calendar ----------
struct CdEv { int day; int16_t min; uint8_t rep; String t; }; static std::vector<CdEv> cdL; static bool cdReady = false; static int cdDay = 0, cdSel = 0, cdTop = 0; static bool cdOpen = false; static String cdMsg; static const char* CD_FILE = "/motherlode/calendar.txt"; static const char* CD_REP[] = {"", "weekly", "monthly", "yearly"}; static time_t cdSeen = 0;
static int cdNum(int y, int m, int d) { y -= m <= 2; int era = y / 400, yo = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; return era * 146097 + yo * 365 + yo / 4 - yo / 100 + doy - 719468; }  // days since 1970
static void cdDate(int n, int& y, int& m, int& d) { n += 719468; int era = n / 146097, o = n - era * 146097, yo = (o - o / 1460 + o / 36524 - o / 146096) / 365, doy = o - (365 * yo + yo / 4 - yo / 100), mp = (5 * doy + 2) / 153; d = doy - (153 * mp + 2) / 5 + 1; m = mp < 10 ? mp + 3 : mp - 9; y = yo + era * 400 + (m <= 2); }
static int cdDow(int n) { return (n + 4) % 7; }  // 0 = Sunday
static int cdLen(int y, int m) { return cdNum(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1) - cdNum(y, m, 1); }
static int cdToday() { if (!clockSet()) return cdNum(2027, 1, 1); time_t t = time(nullptr); struct tm m; localtime_r(&t, &m); return cdNum(m.tm_year + 1900, m.tm_mon + 1, m.tm_mday); }
static bool cdOn(const CdEv& e, int n) { if (n == e.day) return true; if (n < e.day || !e.rep) return false; if (e.rep == 1) return (n - e.day) % 7 == 0; int y, m, d, Y, M, D; cdDate(e.day, y, m, d); cdDate(n, Y, M, D); d = std::min(d, cdLen(Y, M)); return D == d && (e.rep == 2 || M == m); }  // the 31st lands on the last day of a short month
static bool cdTime(String& s, int16_t& min) {  // takes "9:30", "14h30", "9am" or "2:15 pm" off the front
  int i = 0, h = 0, m = 0, L = s.length(); while (i < L && i < 2 && isdigit((uint8_t)s[i])) h = h * 10 + s[i++] - '0'; if (!i || i >= L) return false; bool sep = s[i] == ':' || s[i] == 'h' || s[i] == 'H'; if (sep) { i++; int k = 0; while (i < L && k < 2 && isdigit((uint8_t)s[i])) { m = m * 10 + s[i++] - '0'; k++; } if (k == 1 || (!k && s[i - 1] == ':')) return false; }
  int j = i; if (j < L && s[j] == ' ') j++; char a = j < L ? tolower(s[j]) : 0; bool ap = (a == 'a' || a == 'p') && j + 1 < L && tolower(s[j + 1]) == 'm' && (j + 2 == L || s[j + 2] == ' '); if (ap) { if (h < 1 || h > 12) return false; h = h % 12 + (a == 'p' ? 12 : 0); i = j + 2; } if (!sep && !ap) return false; if (h > 23 || m > 59 || (i < L && s[i] != ' ')) return false; min = h * 60 + m; s = s.substring(i); s.trim(); return true;
}
static void cdSort() { std::stable_sort(cdL.begin(), cdL.end(), [](const CdEv& a, const CdEv& b) { return a.day != b.day ? a.day < b.day : a.min < b.min; }); }
static void cdSave() { String s; char b[40]; for (auto& e : cdL) { int y, m, d; cdDate(e.day, y, m, d); snprintf(b, sizeof b, "%04d-%02d-%02d ", y, m, d); s += b; if (e.min >= 0) { snprintf(b, sizeof b, "%02d:%02d ", e.min / 60, e.min % 60); s += b; } if (e.rep) s += String("[") + CD_REP[e.rep] + "] "; s += e.t + "\n"; } cdMsg = dkSave(CD_FILE, s) ? "" : "NOT SAVED, check SD"; }
static void cdLoad() {
  std::vector<String> v; if (!dkLoad(CD_FILE, v)) { cdMsg = "No SD card"; return; } cdMsg = ""; cdL.clear(); cdReady = true;
  for (String& s : v) { int y, m, d; if (sscanf(s.c_str(), "%4d-%2d-%2d", &y, &m, &d) != 3 || y < 1971 || y > 2199 || m < 1 || m > 12 || d < 1 || d > cdLen(y, m) || s.length() < 12) continue; CdEv e = {cdNum(y, m, d), -1, 0, ""}; s = s.substring(11); s.trim(); cdTime(s, e.min); for (int r = 1; r < 4; r++) { String t = String("[") + CD_REP[r] + "]"; if (s.startsWith(t.c_str())) { e.rep = r; s = s.substring(t.length()); s.trim(); } } e.t = s; cdL.push_back(e); } cdSort();
}
static void cdService() {  // rings when a timed event comes up, whatever app is open
  static uint32_t at = 0; if (millis() - at < 1000) return; at = millis(); if (!cdReady) { if (sdOk) cdLoad(); return; } if (!clockSet()) return; time_t now = time(nullptr); if (!cdSeen || now < cdSeen || now - cdSeen > 600) { cdSeen = now; return; } if (now / 60 == cdSeen / 60) return;
  for (time_t t = (cdSeen / 60 + 1) * 60; t <= now; t += 60) { struct tm m; localtime_r(&t, &m); int n = cdNum(m.tm_year + 1900, m.tm_mon + 1, m.tm_mday), q = m.tm_hour * 60 + m.tm_min; for (auto& e : cdL) if (e.min == q && cdOn(e, n)) { char b[8]; snprintf(b, sizeof b, "%02d:%02d ", q / 60, q % 60); noteBar = String(b) + fold(e.t); tmOn = tmOn; tmRing = true; tmBeep = 0; wake(); muStop(); M5Cardputer.Speaker.begin(); dirty = true; } } cdSeen = now;
}
static void cdEnter() { cdLoad(); cdDay = cdToday(); cdOpen = false; cdSel = cdTop = 0; if (!clockSet() && wifiSsid.length()) netStart(wifiSsid, wifiPass); }
static void cdLeave() { netStop(); }
static std::vector<int> cdOf(int n) { std::vector<int> v; for (int i = 0; i < (int)cdL.size(); i++) if (cdOn(cdL[i], n)) v.push_back(i); std::stable_sort(v.begin(), v.end(), [](int a, int b) { return cdL[a].min < cdL[b].min; }); return v; }
static void cdPut(const String& s0) { String s = s0; if (!s.length() || cdL.size() >= 400) return; CdEv e = {cdDay, -1, 0, ""}; cdTime(s, e.min); e.t = s.length() ? s : String("Alarm"); cdL.push_back(e); cdSort(); cdSave(); }
static void cdTick() {
  static int mn = -1; if (clockSet() && time(nullptr) / 60 % 60 != mn) { mn = time(nullptr) / 60 % 60; dirty = true; } if (!dirty) return; dirty = false; if (dkDone) { dkDraw("Calendar", 0xF9A6); return; }
  static const char* MN[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"}; static const char* DN[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"}; int y, m, d; cdDate(cdDay, y, m, d); char b[48]; auto v = cdOf(cdDay); auto line = [&](const CdEv& e) { char t[10] = ""; if (e.min >= 0) snprintf(t, sizeof t, "%02d:%02d ", e.min / 60, e.min % 60); return String(t) + fold(e.t); };
  if (cdOpen) {
    snprintf(b, sizeof b, "%s %s %d", DN[cdDow(cdDay)], MN[m - 1], d); header(b, 0xF9A6, cdMsg.length() ? cdMsg.c_str() : nullptr); body(); int rows = rowsFor(9, 12), lh = lineH(12); dkMove(0, v.size(), rows, cdSel, cdTop); for (int r = 0; r < rows && cdTop + r < (int)v.size(); r++) { auto& e = cdL[v[cdTop + r]]; int yy = TOP + 2 + r * lh; if (cdTop + r == cdSel) cv.fillRect(0, yy - 2, W, lh, SEL); cv.setTextColor(e.min >= 0 ? ACC : FG); cv.drawString(fitPx(line(e) + (e.rep ? String(" (") + CD_REP[e.rep] + ")" : String("")), W - 8), 4, yy - up()); }
    cv.setFont(&fonts::Font0); if (v.empty()) { cv.setTextColor(DIM); cv.drawString("Nothing on this day.", 4, 40); } footer("a add   r repeat   d delete   ` back"); push(); return;
  }
  snprintf(b, sizeof b, "%s %d", MN[m - 1], y); header(b, 0xF9A6, cdMsg.length() ? cdMsg.c_str() : nullptr); int first = cdNum(y, m, 1), lead = cdDow(first), len = cdLen(y, m), today = clockSet() ? cdToday() : -1; cv.setTextColor(DIM); for (int i = 0; i < 7; i++) cv.drawString(String(DN[i]).substring(0, 2), 5 + i * 19, 17);
  for (int i = 1; i <= len; i++) { int c = (lead + i - 1) % 7, r = (lead + i - 1) / 7, x = 2 + c * 19, yy = 27 + r * 16, n = first + i - 1; bool ev = false; for (auto& e : cdL) if (cdOn(e, n)) { ev = true; break; } if (n == cdDay) cv.fillRoundRect(x, yy, 18, 15, 3, SEL); if (n == today) cv.drawRoundRect(x, yy, 18, 15, 3, ACC); snprintf(b, sizeof b, "%2d", i); cv.setTextColor(n == today ? ACC : c == 0 || c == 6 ? DIM : FG); cv.drawString(b, x + 3, yy + 3); if (ev) cv.fillRect(x + 5, yy + 12, 8, 2, BAD); }
  int x = 140; snprintf(b, sizeof b, "%s %d", DN[cdDow(cdDay)], d); cv.setTextColor(ACC); cv.drawString(b, x, 17); int yy = 29; for (size_t i = 0; i < v.size() && i < 3; i++, yy += 10) { cv.setTextColor(FG); cv.drawString(line(cdL[v[i]]).substring(0, 16), x, yy); } if (v.size() > 3) { snprintf(b, sizeof b, "+ %d more", (int)v.size() - 3); cv.setTextColor(DIM); cv.drawString(b, x, yy); }
  if (v.empty()) { cv.setTextColor(DIM); cv.drawString("free", x, yy); } int nx = -1; for (int n = cdDay + 1; n <= cdDay + 366 && nx < 0; n++) for (auto& e : cdL) if (cdOn(e, n)) { nx = n; break; } if (nx >= 0) { auto w = cdOf(nx); int Y, M, D; cdDate(nx, Y, M, D); snprintf(b, sizeof b, "Next, %.3s %d", MN[M - 1], D); cv.setTextColor(DIM); cv.drawString(b, x, 82); cv.setTextColor(FG); cv.drawString(line(cdL[w[0]]).substring(0, 16), x, 93); }
  footer("a add  Enter open  - = month  t today"); push();
}
static void cdKey(const Key& k) {
  if (dkDone) { dkKey(k); return; } dirty = true; int n = navCode(k); auto v = cdOf(cdDay); if (k.ch == 'a') { dkAsk("What's on? Start with a time and it rings then, if the Cardputer is on:\n9:30 Dentist", "", cdPut); return; }
  if (cdOpen) { if (n == K_ESC) { cdOpen = false; return; } if (n) dkMove(n, v.size(), rowsFor(9, 12), cdSel, cdTop); if (cdSel < (int)v.size()) { if (k.ch == 'r') { cdL[v[cdSel]].rep = (cdL[v[cdSel]].rep + 1) % 4; cdSave(); } if (k.ch == 'd') { cdL.erase(cdL.begin() + v[cdSel]); cdSave(); } } return; }
  if (n == K_ESC) { goHome(); return; } if (n == K_LEFT) cdDay--; if (n == K_RIGHT) cdDay++; if (n == K_UP) cdDay -= 7; if (n == K_DOWN) cdDay += 7; if (n == K_ENTER) { cdOpen = true; cdSel = cdTop = 0; } if (k.ch == 't') cdDay = cdToday();
  if (k.ch == '-' || k.ch == '=') { int y, m, d; cdDate(cdDay, y, m, d); m += k.ch == '=' ? 1 : -1; if (!m) { m = 12; y--; } if (m > 12) { m = 1; y++; } cdDay = cdNum(y, m, std::min(d, cdLen(y, m))); } cdDay = constrain(cdDay, 400, 84000);
}

// ---------- Contacts ----------
struct CtP { String f[4]; }; static std::vector<CtP> ctL; static std::vector<int> ctV; static int ctSel = 0, ctTop = 0, ctMode = 0, ctStep = 0, ctAt = -1; static CtP ctNew; static String ctFind, ctMsg; static const char* CT_FILE = "/motherlode/contacts.txt"; static const char* CT_ASK[] = {"Name?", "Phone? (Enter to skip)", "Email? (Enter to skip)", "Note? (Enter to skip)"};  // mode 0 list, 1 card, 2 QR, 3 menu, 4 delete?
static void ctFilter() { ctV.clear(); String q = fold(ctFind); q.toLowerCase(); for (int i = 0; i < (int)ctL.size(); i++) { String n = fold(ctL[i].f[0] + " " + ctL[i].f[1] + " " + ctL[i].f[3]); n.toLowerCase(); if (!q.length() || n.indexOf(q.c_str(), 0) >= 0) ctV.push_back(i); } ctSel = ctTop = 0; }
static void ctSort() { std::stable_sort(ctL.begin(), ctL.end(), [](const CtP& a, const CtP& b) { return strcasecmp(fold(a.f[0]).c_str(), fold(b.f[0]).c_str()) < 0; }); }
static bool ctSave() { String s; for (auto& p : ctL) { for (int i = 0; i < 4; i++) { String t = p.f[i]; t.replace("\t", " "); t.replace("\n", " "); s += t; s += i < 3 ? "\t" : "\n"; } } bool ok = dkSave(CT_FILE, s); ctMsg = ok ? "" : "NOT SAVED, check SD"; return ok; }
static void ctEnter() { ctL.clear(); ctFind = ctMsg = ""; ctMode = 0; std::vector<String> v; if (!dkLoad(CT_FILE, v)) ctMsg = "No SD card"; for (String& s : v) { CtP p; int a = 0; for (int i = 0; i < 4; i++) { int b = s.indexOf('\t', a); if (b < 0 || i == 3) b = s.length(); p.f[i] = s.substring(std::min(a, (int)s.length()), b); a = b + 1; } if (p.f[0].length()) ctL.push_back(p); } ctSort(); ctFilter(); }
static void ctLeave() { ctL.clear(); ctL.shrink_to_fit(); }
static void ctNext(const String& s) { if (!ctStep && !s.length()) return; ctNew.f[ctStep++] = s; if (ctStep < 4) { dkAsk(CT_ASK[ctStep], ctNew.f[ctStep], ctNext); return; } String nm = ctNew.f[0]; if (ctAt >= 0) ctL[ctAt] = ctNew; else if (ctL.size() < 400) ctL.push_back(ctNew); ctSort(); ctSave(); ctFind = ""; ctFilter(); for (int i = 0; i < (int)ctV.size(); i++) if (ctL[ctV[i]].f[0] == nm) ctSel = i; dkMove(0, ctV.size(), rowsFor(8, 12), ctSel, ctTop); ctMode = 0; }
static String ctVal(const String& s) { String o; for (size_t i = 0; i < s.length(); i++) { if (s[i] == '\\' && i + 1 < s.length()) { i++; o += s[i] == 'n' || s[i] == 'N' ? ' ' : s[i]; } else o += s[i]; } o.trim(); return o; }
static int ctImport() {  // the .vcf that phones and Google export
  File f = SD.open("/contacts.vcf"); if (!f) return -1; int n = 0; CtP p; bool in = false; String line, next = f.readStringUntil('\n');
  while (next.length() || f.available()) { line = next; next = f.available() ? f.readStringUntil('\n') : String(""); line.replace("\r", ""); while (next.length() && (next[0] == ' ' || next[0] == '\t')) { next.replace("\r", ""); if (line.length() < 400) line += next.substring(1); next = f.available() ? f.readStringUntil('\n') : String(""); }
    int c = line.indexOf(':'); if (c < 0) continue; String k = line.substring(0, c), v = ctVal(line.substring(c + 1)); k.toUpperCase(); int sc = k.indexOf(';'); if (sc >= 0) k = k.substring(0, sc); int dot = k.indexOf('.'); if (dot >= 0) k = k.substring(dot + 1);
    if (k == "BEGIN") { p = CtP(); in = true; } else if (k == "FN" && v.length()) p.f[0] = v; else if (k == "TEL" && !p.f[1].length()) p.f[1] = v.startsWith("tel:") ? v.substring(4) : v; else if (k == "EMAIL" && !p.f[2].length()) p.f[2] = v; else if (k == "NOTE") p.f[3] = v.substring(0, 160);
    else if (k == "END" && in) { in = false; if (!p.f[0].length()) p.f[0] = p.f[1].length() ? p.f[1] : p.f[2]; bool dup = !p.f[0].length(); for (auto& q : ctL) if (q.f[0] == p.f[0] && q.f[1] == p.f[1]) dup = true; if (!dup && ctL.size() < 400) { ctL.push_back(p); n++; } } }
  ctSort(); if (n && !ctSave()) return -2; return n;
}
static String ctCard(const CtP& p) { auto e = [](const String& s) { String o; for (char c : s) { if (c == ';' || c == ',' || c == '\\') o += '\\'; o += c; } return o; }; String s = "BEGIN:VCARD\nVERSION:3.0\nN:" + e(p.f[0]) + ";;;;\nFN:" + e(p.f[0]) + "\n"; if (p.f[1].length()) s += "TEL:" + p.f[1] + "\n"; if (p.f[2].length()) s += "EMAIL:" + p.f[2] + "\n"; return s + "END:VCARD"; }
static void ctTick() {
  if (!dirty) return; dirty = false; if (dkDone) { dkDraw("Contacts", 0x97E0); return; } char b[24]; snprintf(b, sizeof b, "%d", (int)ctV.size()); header("Contacts", 0x97E0, ctMsg.length() ? ctMsg.c_str() : b); CtP* p = ctSel < (int)ctV.size() ? &ctL[ctV[ctSel]] : nullptr;
  if (ctMode == 3) { cv.setTextColor(FG); cv.drawString("a  Add someone", 8, 30); cv.drawString("i  Import /contacts.vcf from the SD", 8, 46); cv.setTextColor(DIM); cv.drawString("Export contacts from your phone or", 8, 68); cv.drawString("Google as a .vcf file. Put it on the", 8, 79); cv.drawString("SD card with that name.", 8, 90); footer("` back"); push(); return; }
  if (ctMode == 2 && p) { cv.fillRect(0, TOP, W, H - TOP, FG); cv.qrcode(ctCard(*p).c_str(), 62, 17, 116, 4); push(); return; }
  if (ctMode && p) { cv.setFont(&fonts::FreeSansBold9pt7b); cv.setTextColor(ACC); cv.drawString(fitPx(fold(p->f[0]), W - 12), 6, 20); cv.setFont(&fonts::Font2); cv.setTextColor(FG); cv.drawString(fitPx(fold(p->f[1]), W - 12), 6, 42); cv.drawString(fitPx(fold(p->f[2]), W - 12), 6, 60); cv.setFont(&fonts::Font0); std::vector<String> v; wrapInto(v, fold(p->f[3]), 38); cv.setTextColor(DIM); for (size_t i = 0; i < v.size() && i < 4; i++) cv.drawString(v[i], 6, 80 + i * 10); footer(ctMode == 4 ? "Delete this contact? y = yes" : "Enter QR for a phone  e edit  d delete"); push(); return; }
  body(); int rows = rowsFor(8, 12), lh = lineH(12); for (int r = 0; r < rows && ctTop + r < (int)ctV.size(); r++) { auto& q = ctL[ctV[ctTop + r]]; int y = TOP + 2 + r * lh; if (ctTop + r == ctSel) cv.fillRect(0, y - 2, W, lh, SEL); String ph = fold(q.f[1]); int w = cv.textWidth(ph.c_str()); cv.setTextColor(FG); cv.drawString(fitPx(fold(q.f[0]), W - 16 - std::min(w, 110)), 4, y - up()); cv.setTextColor(DIM); cv.setTextDatum(top_right); cv.drawString(fitPx(ph, 110), W - 4, y - up()); cv.setTextDatum(top_left); }
  cv.setFont(&fonts::Font0); if (ctL.empty()) { cv.setTextColor(DIM); cv.drawString("Nobody yet. Press Tab to add or import.", 4, 40); } if (ctFind.length()) inputBar(ctFind); else footer("Type to search  Enter open  Tab add"); push();
}
static void ctKey(const Key& k) {
  if (dkDone) { dkKey(k); return; } dirty = true; int n = navCode(k); bool on = ctSel < (int)ctV.size();
  if (ctMode == 3) { ctMode = 0; if (k.ch == 'a') { ctAt = -1; ctStep = 0; ctNew = CtP(); dkAsk(CT_ASK[0], "", ctNext); } if (k.ch == 'i') { int r = mountSd() ? ctImport() : -1; ctFilter(); ctMsg = r == -2 ? "NOT SAVED, check SD" : r < 0 ? "No /contacts.vcf" : String(r) + " added"; } return; }
  if (ctMode == 4) { if (k.ch == 'y' && on) { ctL.erase(ctL.begin() + ctV[ctSel]); ctSave(); ctFilter(); ctMode = 0; } else ctMode = 1; return; }
  if (ctMode == 2) { ctMode = 1; return; } if (ctMode == 1) { if (n == K_ESC || n == K_BKSP) ctMode = 0; else if (n == K_ENTER || k.ch == 'q') ctMode = 2; else if (k.ch == 'd') ctMode = 4; else if (k.ch == 'e' && on) { ctAt = ctV[ctSel]; ctStep = 0; ctNew = ctL[ctAt]; dkAsk(CT_ASK[0], ctNew.f[0], ctNext); } return; }
  if (n == K_ESC) { if (ctFind.length()) { ctFind = ""; ctFilter(); } else goHome(); return; } if (k.code == K_TAB) { ctMode = 3; return; } if (n == K_ENTER) { if (on) ctMode = 1; return; } if (k.code == K_BKSP) { if (ctFind.length()) { ctFind.remove(ctFind.length() - 1); ctFilter(); } return; }
  if (n) dkMove(n, ctV.size(), rowsFor(8, 12), ctSel, ctTop); else if (k.ch && !k.ctrl && ctFind.length() < 24) { ctMsg = ""; ctFind += k.ch; ctFilter(); }
}

// ---------- QR code ----------
static int qrPage = 0; static String qrText;
static String qrEsc(const String& s) { String o; for (char c : s) { if (c == '\\' || c == ';' || c == ',' || c == ':' || c == '"') o += '\\'; o += c; } return o; }
static void qrEnter() { qrPage = 0; gpsStart(); }
static void qrTick() {
  static uint32_t last = 0; if (!dirty && !(qrPage == 2 && millis() - last > 3000)) return; dirty = false; last = millis(); static const char* T[] = {"QR: text or link", "QR: join my WiFi", "QR: where I am"}; header(T[qrPage], FG); String q, under; if (qrPage == 0) q = qrText; else if (qrPage == 1) { if (wifiSsid.length()) q = String("WIFI:T:") + (wifiPass.length() ? "WPA" : "nopass") + ";S:" + qrEsc(wifiSsid) + ";P:" + qrEsc(wifiPass) + ";;"; under = wifiSsid; }
  else if (gpsFix()) { char b[80]; snprintf(b, sizeof b, "https://maps.google.com/?q=%.6f,%.6f", gps.location.lat(), gps.location.lng()); q = b; snprintf(b, sizeof b, "%.5f, %.5f", gps.location.lat(), gps.location.lng()); under = b; }
  if (q.length()) { cv.fillRect(0, TOP, 116, H - TOP - (qrPage ? 0 : 14), FG); int s = qrPage ? 110 : 102; cv.qrcode(q.c_str(), 3, TOP + 3, s, 1); } cv.setTextColor(FG); std::vector<String> v;
  if (qrPage == 0) wrapInto(v, q.length() ? "Point a phone camera at it." : "Type something. It turns into a code a phone can read.", q.length() ? 19 : 38); else if (qrPage == 1) wrapInto(v, q.length() ? "Anyone who scans this can join " + fold(under) + ". It holds your password." : "Join your WiFi in the WiFi app first.", q.length() ? 19 : 38); else wrapInto(v, q.length() ? "Opens a map at " + under : "Waiting for a GPS fix. This needs the GPS cap and open sky.", q.length() ? 19 : 38);
  int x = q.length() ? 122 : 6; for (size_t i = 0; i < v.size() && i < 8; i++) cv.drawString(v[i], x, 26 + i * 11); cv.setTextColor(DIM); cv.drawString("Tab for the next", x, 106); if (!qrPage) inputBar(qrText); push();
}
static void qrKey(const Key& k) { dirty = true; if (k.code == K_ESC || (qrPage && navCode(k) == K_ESC)) goHome(); else if (k.code == K_TAB) qrPage = (qrPage + 1) % 3; else if (!qrPage) { if (k.code == K_BKSP) { if (qrText.length()) qrText.remove(qrText.length() - 1); } else if (k.code == K_ENTER) qrText = ""; else if (k.ch && !k.ctrl && qrText.length() < 200) qrText += k.ch; } }

// ---------- Units ----------
struct UcU { const char* n; double k, off; }; struct UcG { const char* n; int c; UcU u[9]; };
static const UcG UC[] = {
    {"Length", 8, {{"mm", .001}, {"cm", .01}, {"m", 1}, {"km", 1000}, {"in", .0254}, {"ft", .3048}, {"yd", .9144}, {"mile", 1609.344}}},
    {"Weight", 9, {{"g", 1}, {"kg", 1000}, {"tonne", 1e6}, {"oz", 28.349523125}, {"lb", 453.59237}, {"US ton", 907184.74}, {"troy oz", 31.1034768}, {"dwt", 1.55517384}, {"carat", .2}}},
    {"Ore grade", 6, {{"g/tonne", 1}, {"ppm", 1}, {"ppb", .001}, {"percent", 10000}, {"troy oz/ton", 34.285714286}, {"kg/tonne", 1000}}},
    {"Temperature", 3, {{"C", 1, 0}, {"F", 5 / 9.0, -32}, {"K", 1, -273.15}}},
    {"Volume", 9, {{"mL", .001}, {"L", 1}, {"cubic m", 1000}, {"US gal", 3.785411784}, {"imp gal", 4.54609}, {"US cup", .2365882365}, {"cubic ft", 28.316846592}, {"cubic yd", 764.554857984}, {"US fl oz", .0295735295625}}},
    {"Area", 8, {{"sq m", 1}, {"sq ft", .09290304}, {"sq in", .00064516}, {"acre", 4046.8564224}, {"hectare", 10000}, {"sq km", 1e6}, {"sq mile", 2589988.110336}, {"arpent", 3418.89}}},
    {"Speed", 5, {{"km/h", 1}, {"mph", 1.609344}, {"m/s", 3.6}, {"knots", 1.852}, {"ft/s", 1.09728}}},
    {"Pressure", 6, {{"psi", 6.894757293}, {"kPa", 1}, {"bar", 100}, {"hPa", .1}, {"atm", 101.325}, {"inHg", 3.386389}}},
    {"Force, torque", 4, {{"N m", 1}, {"ft lb", 1.3558179483}, {"in lb", .1129848290}, {"kgf m", 9.80665}}},
    {"Power", 4, {{"W", 1}, {"kW", 1000}, {"hp", 745.699872}, {"BTU/h", .29307107}}},
    {"Radiation", 5, {{"uSv/h", 1}, {"mSv/h", 1000}, {"nSv/h", .001}, {"mrem/h", 10}, {"mSv/year", .114077116}}},
};
static const int UC_N = sizeof UC / sizeof UC[0]; static int ucG = 0, ucU = 0; static String ucIn = "1";
static double ucTo(int g, int from, int to, double v) { auto &a = UC[g].u[from], &b = UC[g].u[to]; return (v + a.off) * a.k / b.k - b.off; }
static String ucNum(double v) { char b[24]; double a = fabs(v); if (a && (a >= 1e9 || a < 1e-7)) snprintf(b, sizeof b, "%.4g", v); else { int d = a >= 1000 ? 2 : a >= 10 ? 3 : a >= 1 ? 4 : a > 0 ? std::min(10, 3 - (int)floor(log10(a))) : 0; snprintf(b, sizeof b, "%.*f", d, v); while (strchr(b, '.') && b[strlen(b) - 1] == '0') b[strlen(b) - 1] = 0; if (b[strlen(b) - 1] == '.') b[strlen(b) - 1] = 0; } if (!strcmp(b, "-0")) return "0"; return b; }
static void ucTick() {
  if (!dirty) return; dirty = false; auto& g = UC[ucG]; char b[12]; snprintf(b, sizeof b, "%d/%d", ucG + 1, UC_N); header(g.n, 0xFD20, b); double v = atof(ucIn.c_str()); cv.setFont(&fonts::Font4); cv.setTextColor(ACC); cv.drawString(fitPx(ucIn + (ucIn.length() ? "" : "0") + " " + g.u[ucU].n, W - 8), 6, 17); cv.setFont(&fonts::Font2); int r = 0;
  for (int i = 0; i < g.c; i++) { if (i == ucU) continue; int x = 6 + r % 2 * 118, y = 44 + r / 2 * 19; r++; String n = ucNum(ucTo(ucG, ucU, i, v)); cv.setTextColor(FG); cv.drawString(n, x, y); int w = cv.textWidth(n.c_str()); cv.setFont(&fonts::Font0); cv.setTextColor(DIM); cv.drawString(g.u[i].n, x + w + 4, y + 5); cv.setFont(&fonts::Font2); } footer("Type a number  ; . unit  , / kind   `"); push();
}
static void ucKey(const Key& k) {
  dirty = true; int n = k.code ? k.code : k.ch == '.' ? 0 : navCode(k); if (n == K_ESC) { goHome(); return; } auto step = [&](int d) { ucU = (ucU + d + UC[ucG].c) % UC[ucG].c; };
  if (n == K_UP) step(-1); if (n == K_DOWN || n == K_TAB) step(1); if (n == K_LEFT || n == K_RIGHT) { ucG = (ucG + (n == K_LEFT ? -1 : 1) + UC_N) % UC_N; ucU = 0; } if (n == K_ENTER) ucIn = ""; if (n == K_BKSP && ucIn.length()) ucIn.remove(ucIn.length() - 1);
  static bool fresh = true; if ((k.ch >= '0' && k.ch <= '9') || k.ch == '.' || (k.ch == '-' && (!ucIn.length() || fresh))) { if (fresh) ucIn = ""; fresh = false; if (ucIn.length() < 11 && !(k.ch == '.' && ucIn.indexOf('.') >= 0)) ucIn += k.ch; } if (n == K_LEFT || n == K_RIGHT || n == K_UP || n == K_DOWN) fresh = true; else if (n == K_BKSP) fresh = false;
}
