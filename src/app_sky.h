// Sun and moon: sunset, daylight left, moon, and which way is north from where the sun is. All worked out here, no internet.
#pragma once
#include "astro.h"
static int skPage = 0, skDay = 0; static double skLat = 0, skLon = 0; static String skFrom, skMsg; static uint32_t skMsgAt = 0, skDrawn = 0; static int64_t skKey = -1; static astro::Day skS, skC, skM, skY; static int64_t skT0 = 0;
static bool skPlace() {  // best position we have
  if (gpsFix()) { skLat = gps.location.lat(); skLon = gps.location.lng(); skFrom = "GPS"; return true; }
  if (crumbs.p.size()) { skLat = crumbs.p.back().la / 1e7; skLon = crumbs.p.back().lo / 1e7; skFrom = "last GPS spot"; return true; }
  float a = prefs.getFloat("wlat", 0), b = prefs.getFloat("wlon", 0); if (a || b) { skLat = a; skLon = b; skFrom = fold(prefs.getString("town", "")); return true; }
  a = prefs.getFloat("mplat", 0); b = prefs.getFloat("mplon", 0); if (a || b) { skLat = a; skLon = b; skFrom = "last map"; return true; } return false;
}
static void skEnter() { gpsStart(); skPage = 0; skDay = 0; skKey = -1; skMsg = ""; }
static String skTime(int64_t t) { if (!t) return "--:--"; time_t x = t; struct tm m; localtime_r(&x, &m); char b[8]; strftime(b, sizeof b, "%H:%M", &m); return b; }
static String skSpan(int64_t s) { char b[16]; snprintf(b, sizeof b, "%d h %02d", (int)(s / 3600), (int)(s / 60 % 60)); return b; }
static void skMoonPic(int cx, int cy, int r, double age, bool south) {  // age 0-360
  for (int y = -r; y <= r; y++) { float w = sqrtf(r * r - y * y), k = cosf(age * 0.0174533f); float a = age < 180 ? k * w : -w, b = age < 180 ? w : -k * w; if (south) { float t = a; a = -b; b = -t; } cv.drawFastHLine(cx - w, cy + y, 2 * w + 1, 0x2124); if (b - a > 0.5f) cv.drawFastHLine(cx + a, cy + y, b - a + 1, 0xEF5B); }
}
static void skTick() {
  if (skMsg.length() && millis() - skMsgAt > 3000) { skMsg = ""; dirty = true; } if (!dirty && millis() - skDrawn < 5000) return; dirty = false; skDrawn = millis(); char b[56];
  bool at = skPlace(); static const char* T[] = {"Sun", "Moon", "Find north"}; header(T[skPage], 0xFE8C, at ? skFrom.substring(0, 20).c_str() : "");
  if (!clockSet() || !at) { cv.setTextColor(ACC); cv.drawString(!clockSet() ? "The clock isn't set yet." : "I don't know where you are.", 6, 30); cv.setTextColor(FG); cv.drawString(!clockSet() ? "Join your WiFi once and it sets itself." : "Set your town in Weather, or get a", 6, 46); if (clockSet()) cv.drawString("GPS fix.", 6, 58); footer("` back"); push(); return; }
  time_t now = time(nullptr); struct tm m; localtime_r(&now, &m); m.tm_mday += skDay; m.tm_hour = m.tm_min = m.tm_sec = 0; m.tm_isdst = -1; skT0 = mktime(&m); int64_t key = skT0 / 3600 * 100 + llround(skLat * 10) * 7 + llround(skLon * 10);
  if (key != skKey) { skKey = key; skS = astro::sunDay(skT0, skLat, skLon); skC = astro::sunDay(skT0, skLat, skLon, -6); skM = astro::moonDay(skT0, skLat, skLon); skY = astro::sunDay(skT0 - 86400, skLat, skLon); }
  char day[24]; { time_t x = skT0 + 43200; struct tm q; localtime_r(&x, &q); strftime(day, sizeof day, "%a %b %d", &q); } auto row = [&](int x, int y, const char* k, const String& v) { cv.setTextColor(DIM); cv.drawString(k, x, y); cv.setTextColor(FG); cv.drawString(v, x + 72, y); };
  if (skPage == 0) {
    cv.setFont(&fonts::Font4); int64_t left = skS.set - now; bool day0 = !skDay && skS.set && now < skS.set && now >= skS.rise; if (day0) { cv.setTextColor(left < 7200 ? BAD : ACC); cv.drawString(skSpan(left) + " left", 6, 17); } else { cv.setTextColor(ACC); cv.drawString(skS.set ? "Sunset " + skTime(skS.set) : String(skS.up ? "Sun all day" : "No sun"), 6, 17); } cv.setFont(&fonts::Font0);
    row(6, 45, "First light", skTime(skC.rise)); row(6, 56, "Sunrise", skTime(skS.rise)); row(6, 67, "Sunset", skTime(skS.set)); row(6, 78, "Last light", skTime(skC.set)); int len = skS.set && skS.rise ? skS.set - skS.rise : 0, was = skY.set && skY.rise ? skY.set - skY.rise : 0; if (len) { int d = (len - was + (len > was ? 30 : -30)) / 60; snprintf(b, sizeof b, "%s, %+d min", skSpan(len).c_str(), d); row(6, 89, "Day length", b); }
    cv.setTextColor(DIM); cv.setTextDatum(top_right); cv.drawString(skDay ? day : "Today", W - 4, 17); cv.setTextDatum(top_left); int y0 = 78, lx = -1, ly = 0; cv.drawFastHLine(150, y0, 84, DIM); for (int i = 0; i <= 84; i += 3) { float a = astro::sun(skT0 + i * 86400LL / 84, skLat, skLon).alt; int x = 150 + i, y = constrain(y0 - (int)(a * 0.55f), 38, 87); if (lx >= 0) cv.drawLine(lx, ly, x, y, a > 0 ? 0xFE8C : 0x4A69); lx = x; ly = y; } if (!skDay) { float a = astro::sun(now, skLat, skLon).alt; int x = 150 + (now - skT0) * 84 / 86400; cv.fillCircle(x, constrain(y0 - (int)(a * 0.55f), 38, 87), 3, a > 0 ? 0xFFE0 : 0x7BEF); }
    cv.setTextColor(ACC); if (skMsg.length()) cv.drawString(skMsg, 6, 106); footer("a alarm 1 h before dark  , / day  Tab");
  } else if (skPage == 1) {
    int64_t t = skDay ? skT0 + 43200 : now; auto p = astro::phase(t); skMoonPic(44, 62, 36, p.age, skLat < 0); cv.setFont(&fonts::FreeSansBold9pt7b); cv.setTextColor(ACC); cv.drawString(p.name, 92, 18); cv.setFont(&fonts::Font0); snprintf(b, sizeof b, "%.0f%%", p.lit * 100); row(92, 42, "Lit", b); row(92, 53, "Moonrise", skTime(skM.rise)); row(92, 64, "Moonset", skTime(skM.set)); int full = (int)round(fmod(540 - p.age, 360) / 12.19); snprintf(b, sizeof b, full == 0 || full >= 29 ? "now" : "%d days", full); row(92, 75, "Full in", b); auto q = astro::moon(now, skLat, skLon);
    cv.setTextColor(DIM); if (skDay) cv.drawString(day, 92, 90); else if (q.alt > 0) { snprintf(b, sizeof b, "Up now, %d deg high", (int)q.alt); cv.drawString(b, 92, 90); } else cv.drawString("Below the horizon now", 92, 90); footer(", / day   Tab north   ` back");
  } else {
    auto s = astro::sun(now, skLat, skLon), q = astro::moon(now, skLat, skLon); bool sun = s.alt > 2, moon = !sun && q.alt > 5 && astro::phase(now).lit > 0.1; auto& p = sun ? s : q;
    if (!sun && !moon) { cv.setTextColor(FG); cv.drawString("The sun and moon are both down.", 6, 30); cv.setTextColor(DIM); cv.drawString("Find the Big Dipper. The two stars at", 6, 48); cv.drawString("the end of its cup point to the North", 6, 60); cv.drawString("Star, five times their gap away.", 6, 72); footer("Tab sun   ` back"); push(); return; }
    int cx = 58, cy = 66, R = 44; cv.drawCircle(cx, cy, R, DIM); static const char* N[] = {"N", "E", "S", "W"}; for (int i = 0; i < 4; i++) { float a = (i * 90 - p.az - 90) * 0.0174533; int x = cx + cosf(a) * (R - 9), y = cy + sinf(a) * (R - 9); cv.setTextColor(i ? FG : BAD); cv.drawString(N[i], x - 3, y - 4); if (!i) { cv.drawLine(cx, cy, cx + cosf(a) * (R - 16), cy + sinf(a) * (R - 16), BAD); cv.drawLine(cx + 1, cy, cx + 1 + cosf(a) * (R - 16), cy + sinf(a) * (R - 16), BAD); } }
    cv.fillCircle(cx, cy - R, 6, sun ? 0xFFE0 : 0xEF5B); cv.setTextColor(FG); cv.drawString("Hold it flat.", 114, 20); if (sun) { cv.drawString("Turn until your", 114, 32); cv.drawString("shadow falls", 114, 43); cv.drawString("straight away from", 114, 54); cv.drawString("the top edge.", 114, 65); } else { cv.drawString("Point the top edge", 114, 32); cv.drawString("at the moon.", 114, 43); }
    static const char* C[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"}; snprintf(b, sizeof b, "%s is %s, %d", sun ? "Sun" : "Moon", C[(int)((p.az + 22.5) / 45) % 8], (int)round(p.az)); cv.setTextColor(ACC); cv.drawString(b, 114, 82); cv.setTextColor(DIM); cv.drawString("Red = true north", 114, 95); footer(p.alt > 60 ? "It's high up, so this is rough   Tab" : "Tab sun   ` back");
  }
  push();
}
static void skTell(const String& s) { skMsg = s; skMsgAt = millis(); }
static void skKeyDown(const Key& k) {
  dirty = true; int n = navCode(k); if (n == K_ESC) { goHome(); return; } if (k.code == K_TAB) { skPage = (skPage + 1) % 3; return; } if (n == K_LEFT) skDay = std::max(-366, skDay - 1); if (n == K_RIGHT) skDay = std::min(366, skDay + 1); if (n == K_UP || n == K_DOWN) skDay = 0;
  if (k.ch == 'a' && skPage == 0) { if (skDay || !skS.set) { skTell("Only for today"); return; } int m = (skS.set - time(nullptr)) / 60 - 60; if (m < 1) skTell("Less than an hour of sun left"); else { tmMin = std::min(600, m); tmEnd = millis() + m * 60000UL; tmOn = true; tmRing = false; skTell("Rings at " + skTime(skS.set - 3600)); } }
}
