// Minerals: answer the field tests you can do, and see what still fits.
#pragma once
#include "minerals.h"
static char mnA[minerals::T_COUNT + 1] = {0}; static int mnSel = 0, mnPage = 0, mnPick = 0, mnTop = 0, mnLine = 0, mnNext = -1;  // page 0 tests, 1 what fits, 2 one mineral
static std::vector<uint8_t> mnFit; static std::vector<String> mnText; static String mnMsg;
static int mnAnswered() { int n = 0; for (int i = 0; i < minerals::T_COUNT; i++) n += mnA[i] != 0; return n; }
static const char* mnSay(int t, char c) { for (const minerals::Opt* o = minerals::OPT[t]; o->c; o++) if (o->c == c) return o->say; return ""; }
static void mnWork() {
  using namespace minerals;
  mnFit.clear(); for (int i = 0; i < COUNT; i++) if (total(LIST[i], mnA) < OUT) mnFit.push_back(i);
  std::stable_sort(mnFit.begin(), mnFit.end(), [](uint8_t a, uint8_t b) { int x = total(LIST[a], mnA) * 2 + !LIST[a].local, y = total(LIST[b], mnA) * 2 + !LIST[b].local; return x < y; });
  mnNext = bestTest(mnA); mnPick = mnTop = 0; dirty = true;
}
static void mnEnter() { mnMsg = ""; mnPage = 0; mnWork(); }
static void mnOpen() {  // the detail page
  using namespace minerals; const Mineral& m = LIST[mnFit[mnPick]]; mnText.clear(); mnLine = 0; char b[64];
  if (m.warn[0]) wrapText(mnText, String("! ") + m.warn, 39);
  wrapText(mnText, m.tip, 39);
  for (int t = 0; t < T_COUNT; t++) if (mnA[t] && clash(m, t, mnA[t])) wrapText(mnText, String("x ") + TEST[t] + ": you said " + mnSay(t, mnA[t]), 39);
  int lo = m.lo, hi = m.hi; snprintf(b, sizeof b, lo == hi ? "Hardness %s" : "Hardness %s to %s", hardStr(lo).c_str(), hardStr(hi).c_str()); wrapText(mnText, b, 39);
  for (int t = 1; t < T_COUNT; t++) { String s = String(TEST[t]) + ": "; bool first = true; for (const Opt* o = OPT[t]; o->c; o++) if (has(m.t[t - 1], o->c)) { s += (first ? "" : ", ") + String(o->say); first = false; } wrapText(mnText, s, 39); }
  mnPage = 2;
}
static void mnTick() {
  if (!dirty) return; dirty = false; using namespace minerals; char b[56]; int n = mnFit.size(), full = 0; for (uint8_t i : mnFit) full += total(LIST[i], mnA) == 0;
  snprintf(b, sizeof b, mnAnswered() ? full == 1 ? "%d fits" : "%d fit" : "%d in the list", full); header(mnPage == 0 ? "Minerals" : mnPage == 1 ? "What fits" : LIST[mnFit[mnPick]].name, 0xDD24, b);
  if (mnPage == 0) {
    int rows = rowsFor(T_COUNT, 10), top = constrain(mnSel - rows / 2, 0, T_COUNT - rows); if (bigText) rows = std::min(rows, 5), top = constrain(mnSel - 2, 0, T_COUNT - rows);
    for (int r = 0; r < rows; r++) {
      int t = top + r, y = 15 + r * lineH(10); if (t == mnSel) cv.fillRect(0, y - 1, W, lineH(10), SEL);
      body(); cv.setTextColor(t == mnSel ? ACC : t == mnNext ? GOOD : DIM); cv.drawString(TEST[t], 4, y - (bigText ? 1 : 0)); cv.setTextColor(mnA[t] ? FG : DIM); cv.drawString(mnA[t] ? mnSay(t, mnA[t]) : t == mnSel ? "< not tested >" : "-", 70, y - (bigText ? 1 : 0));
    }
    cv.setFont(&fonts::Font0); cv.setTextColor(GOOD); if (mnNext >= 0 && full) snprintf(b, sizeof b, "Best next test: %s", TEST[mnNext]); else snprintf(b, sizeof b, full ? "Enter to see what fits" : n ? "Nothing fits fully. Enter = closest" : "Nothing fits. Recheck a test"); cv.drawString(b, 4, 116);
    footer(", / answer  Enter list  r reset  ` back");
  } else if (mnPage == 1) {
    if (!n) { cv.setTextColor(DIM); cv.drawString("Nothing in the list fits all that.", 4, 30); cv.drawString("Recheck the scratch test on a fresh,", 4, 46); cv.drawString("clean face. It may not be in my list.", 4, 57); }
    body();
    for (int r = 0; r < rowsFor(8, 12) && mnTop + r < n; r++) {
      const Mineral& m = LIST[mnFit[mnTop + r]]; int y = TOP + 2 + r * lineH(12), c = total(m, mnA); if (mnTop + r == mnPick) cv.fillRect(0, y - 2, W, lineH(12), SEL);
      cv.setTextColor(c == 0 ? FG : DIM); cv.drawString(m.name, 4, y - up()); cv.setTextDatum(top_right); cv.setTextColor(c == 0 ? GOOD : c < 3 ? ACC : DIM); cv.drawString(!mnAnswered() ? "" : c == 0 ? "fits" : c < 3 ? "close" : "unlikely", W - 4, y - up()); cv.setTextDatum(top_left);
    }
    footer("Enter read   ` back");
  } else {
    body(); for (int r = 0; r < rowsFor(10, 10) && mnLine + r < (int)mnText.size(); r++) { const String& s = mnText[mnLine + r]; cv.setTextColor(s[0] == '!' ? BAD : s[0] == 'x' && s[1] == ' ' ? ACC : FG); cv.drawString(s, 2, TOP + 1 + r * lineH(10)); }
    cv.setFont(&fonts::Font0); if (mnMsg.length()) { cv.setTextColor(ACC); cv.drawString(mnMsg, 4, 116); } footer(";/. scroll   l log this find   ` back");
  }
  push();
}
static void mnKey(const Key& k) {
  using namespace minerals; dirty = true; int nav = navCode(k); mnMsg = "";
  if (mnPage == 0) {
    if (nav == K_ESC) { goHome(); return; }
    if (nav == K_UP) mnSel = (mnSel + T_COUNT - 1) % T_COUNT; if (nav == K_DOWN) mnSel = (mnSel + 1) % T_COUNT;
    if (nav == K_LEFT || nav == K_RIGHT) {
      const Opt* o = OPT[mnSel]; int n = 0, at = 0; while (o[n].c) { if (o[n].c == mnA[mnSel]) at = n + 1; n++; }
      at = (at + (nav == K_RIGHT ? 1 : n)) % (n + 1); mnA[mnSel] = at ? o[at - 1].c : 0; mnWork();
    }
    if (nav == K_BKSP) { mnA[mnSel] = 0; mnWork(); }
    if (nav == K_ENTER) mnPage = 1;
    if (k.ch == 'r') { memset(mnA, 0, sizeof mnA); mnSel = 0; mnWork(); }
  } else if (mnPage == 1) {
    if (nav == K_ESC) mnPage = 0; if (nav == K_UP) mnPick = std::max(0, mnPick - 1); if (nav == K_DOWN) mnPick = std::max(0, std::min((int)mnFit.size() - 1, mnPick + 1));
    int last = rowsFor(8, 12) - 1; if (mnPick < mnTop) mnTop = mnPick; if (mnPick > mnTop + last) mnTop = mnPick - last;
    if (nav == K_ENTER && mnFit.size()) mnOpen();
  } else {
    if (nav == K_ESC) mnPage = 1; if (nav == K_UP) mnLine = std::max(0, mnLine - 1); if (nav == K_DOWN) mnLine = std::max(0, std::min((int)mnText.size() - rowsFor(10, 10), mnLine + 1));
    if (k.ch == 'l') {
      if (pfOpen) { mnMsg = "Finish your open find in Prospect"; return; }
      const Mineral& m = LIST[mnFit[mnPick]]; mnPage = 1; pfNew(); pf.text[F_MIN] = String("maybe ") + m.name; pf.kind = 2;
      if (mnA[T_VINEGAR]) pf.vin = mnA[T_VINEGAR] == 'n' ? 1 : mnA[T_VINEGAR] == 'w' ? 2 : 3;
      if (mnA[T_UV]) pf.text[F_UV] = mnSay(T_UV, mnA[T_UV]);
      String n; for (int t : {T_HARD, T_LUSTRE, T_COLOUR, T_STREAK, T_MAGNET, T_WEIGHT, T_BREAK}) if (mnA[t]) n += (n.length() ? ", " : "") + String(mnSay(t, mnA[t])); pf.text[F_NOTE] = n;
      pfField = F_NAME; openByName(plEnter);
    }
  }
}
