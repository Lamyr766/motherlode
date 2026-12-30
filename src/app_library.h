// Library: field notes that are always there, plus your own text files from /library on the SD card. Search looks through all of them.
#pragma once
#include "notes.h"
struct LbItem { String name; int note; uint32_t size; }; struct LbHit { int item; uint32_t at; String text; };
static std::vector<LbItem> lbItems; static std::vector<LbHit> lbHits; static int lbMode = 0, lbSel = 0, lbTop = 0, lbCur = 0, lbKeep = 0; static String lbQ, lbMark; static uint32_t lbTyped = 0, lbPos = 0, lbEnd = 0; static bool lbMore = false; static File lbF; static int lbFor = -1;  // mode 0 list, 1 reading, 2 search
static int lbGet(int i, uint32_t at, char* b, int n) {
  if (i < 0 || i >= (int)lbItems.size() || at >= lbItems[i].size) return 0; n = std::min<uint32_t>(n, lbItems[i].size - at); if (lbItems[i].note >= 0) { memcpy(b, LB_NOTES[lbItems[i].note].text + at, n); return n; }
  if (lbFor != i) { if (lbF) lbF.close(); lbF = SD.open(("/library/" + lbItems[i].name).c_str()); lbFor = lbF ? i : -1; } if (lbFor != i || !lbF.seek(at)) return 0; return std::max(0, (int)lbF.read((uint8_t*)b, n));
}
static int lbLine(const char* b, int n, String& out) {  // one screen line; returns how many bytes it used
  int px = W - 8, w = 0, i = 0, sp = -1, cols = 0; while (i < n && b[i] != '\n') { if (b[i] == ' ') sp = i; if ((b[i] & 0xC0) != 0x80) { if (bigText) { char c[2] = {b[i] & 0x80 ? 'e' : b[i], 0}; w += cv.textWidth(c); if (w > px) break; } else if (++cols > 38) break; } i++; }
  int cut = i, used = i; if (i < n && b[i] != '\n') { if (sp > 0) { cut = sp; used = sp + 1; } } else if (i < n) used = i + 1; if (used < 1) used = 1; out = ""; for (int k = 0; k < cut; k++) if (b[k] != '\r') out += String(b[k] == '\t' ? ' ' : b[k]); out = fold(out); return used;
}
static uint32_t lbBack(int i, uint32_t at) {  // where the line above starts
  if (!at) return 0; char b[700]; uint32_t from = at > 600 ? at - 600 : 0; int n = lbGet(i, from, b, at - from), s = 0; if (from) { while (s < n - 1 && b[s] != '\n') s++; s = s >= n - 1 ? (n > 200 ? n - 200 : 0) : s + 1; } body(); String t; uint32_t prev = from + s; while (s < n) { prev = from + s; s += lbLine(b + s, n - s, t); } cv.setFont(&fonts::Font0); return prev;
}
static void lbEnter() {
  lbItems.clear(); lbHits.clear(); lbQ = ""; lbMark = ""; lbMode = lbSel = lbTop = 0; lbFor = -1; for (int i = 0; i < LB_N; i++) lbItems.push_back({LB_NOTES[i].title, i, (uint32_t)strlen(LB_NOTES[i].text)});
  if (!mountSd()) return; if (!SD.exists("/library")) SD.mkdir("/library"); File d = SD.open("/library"); std::vector<LbItem> v; while (d && d.isDirectory() && v.size() < 150) { File f = d.openNextFile(); if (!f) break; String n = baseName(f.name()); if (!f.isDirectory() && n[0] != '.' && isExt(n, {".txt", ".md", ".csv", ".log"})) v.push_back({n, -1, (uint32_t)f.size()}); }
  std::sort(v.begin(), v.end(), [](const LbItem& a, const LbItem& b) { return a.name < b.name; }); lbItems.insert(lbItems.end(), v.begin(), v.end());
}
static void lbSave() { if (lbMode == 1 && lbCur < (int)lbItems.size() && lbItems[lbCur].note < 0) { prefs.putString("lbname", lbItems[lbCur].name); prefs.putUInt("lbpos", lbPos); } }
static void lbLeave() { lbSave(); if (lbF) lbF.close(); lbFor = -1; lbItems.clear(); lbItems.shrink_to_fit(); lbHits.clear(); lbHits.shrink_to_fit(); }
static void lbOpen(int i, uint32_t at) { lbCur = i; lbPos = at; if (!at && lbItems[i].note < 0 && prefs.getString("lbname", "") == lbItems[i].name) lbPos = std::min(prefs.getUInt("lbpos", 0), lbItems[i].size); lbMode = 1; }
static void lbSearch() {
  lbHits.clear(); lbMore = false; String q = fold(lbQ); q.toLowerCase(); q.trim(); lbSel = lbTop = 0; if (q.length() < 2) return; static char b[1100]; int L = q.length(); uint32_t t0 = millis();
  for (int i = 0; i < (int)lbItems.size(); i++) {
    String nm = lbItems[i].name; nm.toLowerCase(); if (nm.indexOf(q.c_str(), 0) >= 0) lbHits.push_back({i, 0, ""}); int here = 0;
    for (uint32_t at = 0; at < lbItems[i].size && here < 6;) {
      int n = lbGet(i, at, b, 1024); if (n < L) break; for (int k = 0; k + L <= n && here < 6; k++) { int m = 0; while (m < L && tolower((unsigned char)b[k + m]) == q[m]) m++; if (m < L) continue; int s = k; while (s > 0 && k - s < 14 && b[s - 1] != '\n') s--; String x; for (int c = s; c < n && c < s + 60 && b[c] != '\n'; c++) x += String(b[c] == '\r' ? ' ' : b[c]); uint32_t ln = at + k; int z = k; while (z > 0 && k - z < 150 && b[z - 1] != '\n') { z--; ln--; } lbHits.push_back({i, ln, fold(x)}); here++; k += 150; }
      at += n - L + 1; if (n < 1024) break; if (lbHits.size() >= 60 || millis() - t0 > 6000) { lbMore = true; return; }
    }
  }
}
static void lbTick() {
  if (lbMode == 2 && lbTyped && millis() - lbTyped > 350) { lbTyped = 0; lbSearch(); dirty = true; } if (!dirty) return; dirty = false; char h[24];
  if (lbMode == 1) {
    auto& it = lbItems[lbCur]; snprintf(h, sizeof h, "%d%%", it.size ? (int)((uint64_t)lbEnd * 100 / it.size) : 100); int rows = rowsFor(10, 11), used = 0; static char b[1000]; int n = lbGet(lbCur, lbPos, b, sizeof b); body(); std::vector<String> L; for (int r = 0; r < rows && used < n; r++) { String t; used += lbLine(b + used, n - used, t); L.push_back(t); } cv.setFont(&fonts::Font0); lbEnd = lbPos + used; snprintf(h, sizeof h, "%d%%", it.size ? (int)((uint64_t)lbEnd * 100 / it.size) : 100); header(fitPx(fold(it.name), 180).c_str(), 0x9E7F, h); body();
    String q = fold(lbMark); q.toLowerCase(); q.trim(); for (int r = 0; r < (int)L.size(); r++) { int y = TOP + 1 + r * lineH(11) - up(); String lo = L[r]; lo.toLowerCase(); int k = q.length() ? lo.indexOf(q.c_str(), 0) : -1; if (k >= 0) { int x = 4 + cv.textWidth(L[r].substring(0, k).c_str()); cv.fillRect(x - 1, y - 1 + up(), cv.textWidth(L[r].substring(k, k + q.length()).c_str()) + 2, lineH(11) - 1, SEL); } bool cap = L[r].length() > 2; for (char c : L[r]) if (c >= 'a' && c <= 'z') cap = false; cv.setTextColor(cap ? ACC : FG); cv.drawString(L[r], 4, y); }
    cv.setFont(&fonts::Font0); footer("; . line   , / page   ` back"); push(); return;
  }
  int n = lbMode ? lbHits.size() : lbItems.size(); if (lbMode) snprintf(h, sizeof h, lbTyped ? "..." : lbMore ? "first %d" : "%d found", n); else snprintf(h, sizeof h, "%d", n); header(lbMode ? "Search the library" : "Library", 0x9E7F, h); body(); int rows = (lbMode ? 4 : rowsFor(9, 12)); if (lbMode && bigText) rows = 3; int lh = lbMode ? lineH(12) + (bigText ? 12 : 10) : lineH(12);
  for (int r = 0; r < rows && lbTop + r < n; r++) { int i = lbTop + r, y = TOP + 2 + r * lh; if (i == lbSel) cv.fillRect(0, y - 2, W, lh, SEL); int it = lbMode ? lbHits[i].item : i; cv.setTextColor(lbItems[it].note >= 0 ? FG : 0x9E7F); cv.drawString(fitPx(fold(lbItems[it].name), W - 8), 4, y - up()); if (lbMode) { cv.setFont(&fonts::Font0); cv.setTextColor(DIM); cv.drawString(fitPx(lbHits[i].text.length() ? lbHits[i].text : String("(title)"), W - 14), 10, y + lineH(12) - 1); body(); } }
  cv.setFont(&fonts::Font0); if (lbMode) inputBar(lbQ); else footer(lbItems.size() > (size_t)LB_N ? "Enter read   type to search   `" : "Type to search. Yours: /library on SD"); push();
}
static void lbKey(const Key& k) {
  dirty = true; int nav = navCode(k);
  if (lbMode == 1) {
    auto& it = lbItems[lbCur]; int rows = rowsFor(10, 11); if (nav == K_ESC || k.code == K_BKSP) { lbSave(); lbMode = lbKeep; return; }
    if (nav == K_DOWN && lbEnd < it.size) { char b[300]; int n = lbGet(lbCur, lbPos, b, sizeof b); String t; body(); lbPos += lbLine(b, n, t); cv.setFont(&fonts::Font0); } if (nav == K_UP) lbPos = lbBack(lbCur, lbPos); if ((nav == K_RIGHT || nav == K_ENTER || k.ch == ' ') && lbEnd < it.size) lbPos = lbEnd; if (nav == K_LEFT) for (int i = 0; i < rows; i++) lbPos = lbBack(lbCur, lbPos); if (k.ch == '0') lbPos = 0; return;
  }
  int n = lbMode ? lbHits.size() : lbItems.size(), rows = lbMode ? bigText ? 3 : 4 : rowsFor(9, 12);
  if (lbMode == 2) { if (nav == K_ESC) { lbMode = 0; lbSel = lbTop = 0; lbQ = ""; return; } if (k.code == K_BKSP) { if (lbQ.length()) lbQ.remove(lbQ.length() - 1); lbTyped = millis(); if (!lbQ.length()) { lbMode = 0; lbSel = lbTop = 0; } return; } if (k.ch && !k.ctrl && nav != K_UP && nav != K_DOWN && nav != K_LEFT && nav != K_RIGHT && nav != K_ENTER && lbQ.length() < 30) { lbQ += k.ch; lbTyped = millis(); return; } }
  else if (nav == K_ESC) { goHome(); return; }
  if (nav == K_UP) lbSel = std::max(0, lbSel - 1); if (nav == K_DOWN) lbSel = std::max(0, std::min(n - 1, lbSel + 1)); if (nav == K_LEFT) lbSel = std::max(0, lbSel - rows); if (nav == K_RIGHT) lbSel = std::max(0, std::min(n - 1, lbSel + rows)); if (lbSel < lbTop) lbTop = lbSel; if (lbSel > lbTop + rows - 1) lbTop = lbSel - rows + 1;
  if (nav == K_ENTER && lbSel < n) { lbKeep = lbMode; if (lbMode) { lbMark = lbQ; lbOpen(lbHits[lbSel].item, lbHits[lbSel].at); } else { lbMark = ""; lbOpen(lbSel, 0); } }
  else if (lbMode == 0 && k.ch && !k.ctrl && isalnum((unsigned char)k.ch)) { lbMode = 2; lbQ = String(k.ch); lbTyped = millis(); lbHits.clear(); lbSel = lbTop = 0; }
}
