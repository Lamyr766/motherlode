// Clock + timer, weather, calculator, torch.
#pragma once
#include "calc.h"
static int clPage = 0; static uint32_t swStart = 0, swHeld = 0; static bool swOn = false; static uint32_t tmEnd = 0; static bool tmOn = false, tmRing = false; static int tmMin = 5; static uint32_t tmBeep = 0;
static void clockService() {
  if (tmOn && (int32_t)(millis() - tmEnd) >= 0) { tmOn = false; tmRing = true; tmBeep = 0; wake(); M5Cardputer.Speaker.begin(); dirty = true; }
  if (tmRing && millis() - tmBeep > 700) { tmBeep = millis(); M5Cardputer.Speaker.tone(1800, 250, 2); }
}
static void clEnter() { if (!clockSet() && wifiSsid.length()) netStart(wifiSsid, wifiPass); }
static void clLeave() { netStop(); }
static void clTick() {
  static uint32_t last = 0; if (!dirty && millis() - last < (clPage == 1 && swOn ? 50 : 200)) return;
  dirty = false; last = millis(); char b[40];
  static const char* T[] = {"Clock", "Stopwatch", "Timer"}; header(T[clPage], 0xFFFF);
  cv.setTextDatum(middle_center); cv.setFont(&fonts::Font7); cv.setTextColor(tmRing && clPage == 2 && millis() / 300 % 2 ? BAD : FG);
  if (clPage == 0) {
    if (clockSet()) { time_t n = time(nullptr); struct tm t; localtime_r(&n, &t); strftime(b, sizeof b, "%H:%M", &t); cv.drawString(b, W / 2, 56); strftime(b, sizeof b, "%A, %B %d", &t); cv.setFont(&fonts::Font2); cv.setTextColor(ACC); cv.drawString(b, W / 2, 100); }
    else { cv.setFont(&fonts::Font2); cv.drawString(wifiSsid.length() ? "Getting the time..." : "Needs WiFi or GPS once", W / 2, 60); }
  } else if (clPage == 1) { uint32_t e = swHeld + (swOn ? millis() - swStart : 0); snprintf(b, sizeof b, "%lu:%02lu.%lu", (unsigned long)(e / 60000), (unsigned long)(e / 1000 % 60), (unsigned long)(e / 100 % 10)); cv.drawString(b, W / 2, 62); }
  else { uint32_t l = tmOn ? (tmEnd - millis() + 999) / 1000 : tmRing ? 0 : tmMin * 60; snprintf(b, sizeof b, "%lu:%02lu", (unsigned long)(l / 60), (unsigned long)(l % 60)); cv.drawString(b, W / 2, 62); }
  cv.setTextDatum(top_left);
  footer(clPage == 0 ? "Tab stopwatch / timer   ` back" : clPage == 1 ? "Enter start/stop  r reset  Tab  ` back" : tmRing ? "Any key stops it" : "up/down min  Enter start/stop  Tab"); push();
}
static void clKey(const Key& k) {
  dirty = true; int nav = navCode(k);
  if (k.code == K_TAB) clPage = (clPage + 1) % 3;
  else if (nav == K_ESC) goHome();
  else if (clPage == 1) { if (k.code == K_ENTER) { if (swOn) swHeld += millis() - swStart; else swStart = millis(); swOn = !swOn; } if (k.ch == 'r') { swHeld = 0; swStart = millis(); } }
  else if (clPage == 2) { if (k.code == K_ENTER) { tmOn = !tmOn; tmEnd = millis() + tmMin * 60000UL; } if (!tmOn && nav == K_UP) tmMin = std::min(600, tmMin + 1); if (!tmOn && nav == K_DOWN) tmMin = std::max(1, tmMin - 1); }
}

// ---------- Weather (open-meteo.com, no account needed) ----------
static String wxTown, wxDraft, wxMsg; static float wxLat = 0, wxLon = 0; static int wxStep = 0; static bool wxAsk = false; static uint32_t wxAt = 0;  // step 0 idle 1 want town 2 finding town 3 want weather 4 loading
struct Day { String d; int hi, lo, rain, code; }; static std::vector<Day> wxDays; static float wxT = 0, wxF = 0, wxW = 0, wxG = 0; static int wxCode = 0;
static const char* wxText(int c) { return c == 0 ? "Clear" : c <= 2 ? "Some clouds" : c == 3 ? "Cloudy" : c <= 48 ? "Fog" : c <= 57 ? "Drizzle" : c == 66 || c == 67 ? "Freezing rain" : c <= 67 ? "Rain" : c <= 77 ? "Snow" : c <= 82 ? "Showers" : c <= 86 ? "Snow showers" : "Storm"; }
static bool wxParseTown(const String& b) { JsonDocument d; if (deserializeJson(d, b) || !d["results"][0]["latitude"].is<float>()) return false; JsonObject r = d["results"][0]; wxLat = r["latitude"]; wxLon = r["longitude"]; wxTown = fold(String(r["name"] | "?")); prefs.putString("town", wxTown); prefs.putFloat("wlat", wxLat); prefs.putFloat("wlon", wxLon); return true; }
static bool wxParse(const String& b) {
  JsonDocument d; if (deserializeJson(d, b) || !d["current"]["temperature_2m"].is<float>()) return false;
  JsonObject c = d["current"]; wxT = c["temperature_2m"]; wxF = c["apparent_temperature"]; wxW = c["wind_speed_10m"]; wxG = c["wind_gusts_10m"]; wxCode = c["weather_code"];
  JsonObject y = d["daily"]; wxDays.clear();
  for (size_t i = 0; i < y["time"].size() && i < 4; i++) wxDays.push_back({String(y["time"][i] | "").substring(5), (int)lroundf(y["temperature_2m_max"][i] | 0.0f), (int)lroundf(y["temperature_2m_min"][i] | 0.0f), y["precipitation_probability_max"][i] | 0, y["weather_code"][i] | 0});
  return true;
}
static void wxEnter() { wxMsg = ""; wxTown = prefs.getString("town", ""); wxLat = prefs.getFloat("wlat", 0); wxLon = prefs.getFloat("wlon", 0); wxAsk = !wxTown.length(); wxDraft = ""; if (!wxAsk) wxStep = 3; wxAt = millis(); if (wifiSsid.length()) netStart(wifiSsid, wifiPass); }
static void wxLeave() { netStop(); wxStep = 0; }
static void wxTick() {
  if (netUp() && !httpBusy) {
    if (wxStep == 1 && httpGet("http://geocoding-api.open-meteo.com/v1/search?count=1&name=" + urlEnc(wxDraft))) wxStep = 2;
    else if (wxStep == 2 && httpDone) { httpDone = false; if (httpCode == 200 && wxParseTown(httpBody)) { wxAsk = false; wxStep = 3; } else { wxMsg = httpCode == 200 ? "Town not found, try a bigger one" : "No answer, try again"; wxStep = 0; } dirty = true; }
    else if (wxStep == 3) { char u[330]; snprintf(u, sizeof u, "http://api.open-meteo.com/v1/forecast?latitude=%.3f&longitude=%.3f&current=temperature_2m,apparent_temperature,weather_code,wind_speed_10m,wind_gusts_10m&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max&timezone=auto&forecast_days=4", wxLat, wxLon); if (httpGet(u)) wxStep = 4; }
    else if (wxStep == 4 && httpDone) { httpDone = false; wxMsg = httpCode == 200 && wxParse(httpBody) ? "" : "No answer. r = retry"; httpBody = ""; wxStep = 0; dirty = true; }
  } else if (wxStep && !netUp() && millis() - wxAt > 15000) { wxStep = 0; wxMsg = wifiSsid.length() ? "WiFi didn't connect. r = retry" : "Open WiFi and join your network first"; dirty = true; }
  if (!dirty) return;
  dirty = false; char b[48]; header("Weather", 0x5E1F, wxTown.length() ? wxTown.substring(0, 20).c_str() : nullptr); cv.setTextColor(FG);
  if (wxAsk) { cv.drawString("Which town? Type it, then Enter", 6, 30); if (wxStep) cv.drawString("Looking...", 6, 50); cv.setTextColor(BAD); cv.drawString(wxMsg, 6, 66); inputBar(wxDraft); push(); return; }
  if (wxDays.size()) {
    cv.setFont(&fonts::Font7); cv.setTextColor(wxT <= 0 ? 0x5E1F : ACC); snprintf(b, sizeof b, "%d", (int)lroundf(wxT)); cv.drawString(b, 6, 18);
    cv.setFont(&fonts::Font2); cv.setTextColor(FG); cv.drawString(wxText(wxCode), 118, 18); cv.setFont(&fonts::Font0); cv.setTextColor(DIM);
    snprintf(b, sizeof b, "Feels %d C", (int)lroundf(wxF)); cv.drawString(b, 118, 38); snprintf(b, sizeof b, "Wind %d, gusts %d", (int)lroundf(wxW), (int)lroundf(wxG)); cv.drawString(b, 118, 50); cv.drawString("km/h", 118, 60);
    for (size_t i = 0; i < wxDays.size(); i++) { int x = 4 + i * 59; const Day& d = wxDays[i]; cv.fillRoundRect(x, 74, 56, 48, 4, PANEL); cv.setTextDatum(top_center); cv.setTextColor(ACC); cv.drawString(i ? d.d : String("Today"), x + 28, 78); cv.setTextColor(FG); snprintf(b, sizeof b, "%d / %d", d.hi, d.lo); cv.drawString(b, x + 28, 90); cv.setTextColor(DIM); cv.drawString(String(wxText(d.code)).substring(0, 9), x + 28, 101); snprintf(b, sizeof b, "%d%%", d.rain); cv.setTextColor(0x5E1F); cv.drawString(b, x + 28, 111); cv.setTextDatum(top_left); }
  } else cv.drawString(wxMsg.length() ? wxMsg : String("Loading..."), 6, 50);
  footer(wxMsg.length() && wxDays.size() ? wxMsg.c_str() : "r refresh   t change town   ` back"); push();
}
static void wxKey(const Key& k) {
  dirty = true;
  if (wxAsk) { if (k.code == K_ESC) { if (wxTown.length()) wxAsk = false; else goHome(); } else if (k.code == K_BKSP) { if (wxDraft.length()) wxDraft.remove(wxDraft.length() - 1); } else if (k.code == K_ENTER) { wxDraft.trim(); if (wxDraft.length() > 1 && !wxStep) { wxStep = 1; wxAt = millis(); wxMsg = ""; } } else if (k.ch && !k.ctrl && wxDraft.length() < 40) wxDraft += k.ch; return; }
  if (navCode(k) == K_ESC) goHome(); else if (k.ch == 'r' && !wxStep) { wxStep = 3; wxAt = millis(); wxMsg = ""; if (!netUp() && wifiSsid.length()) netStart(wifiSsid, wifiPass); } else if (k.ch == 't') { wxAsk = true; wxDraft = ""; wxMsg = ""; }
}

// ---------- Calculator ----------
static String caIn; static std::vector<String> caHist; static calc::Val caAns;
static void caTick() {
  if (!dirty) return;
  dirty = false; header("Calculator", ACC); int n = caHist.size(), st = std::max(0, n - 9);
  if (!n) { cv.setTextColor(DIM); cv.drawString("Feet, inches, fractions and metric:", 4, 20); cv.drawString("8' 3 1/2\" + 14 3/4\"", 14, 36); cv.drawString("12' x 10' x 4\"   (gives cubic yards)", 14, 48); cv.drawString("2400mm / 16\"     sqrt(3' * 3')", 14, 60); cv.drawString("ans = last answer", 14, 72); }
  for (int i = st; i < n; i++) { bool q = caHist[i][0] == ' '; cv.setTextColor(q ? DIM : ACC); cv.drawString(caHist[i].substring(0, 40), 0, 17 + (i - st) * 11); }
  inputBar(caIn); push();
}
static void caKey(const Key& k) {
  dirty = true;
  if (k.code == K_ESC) goHome(); else if (k.code == K_BKSP) { if (caIn.length()) caIn.remove(caIn.length() - 1); }
  else if (k.code == K_ENTER) { caIn.trim(); if (!caIn.length()) return; std::string a, b; bool ok = calc::run(caIn.c_str(), caAns, a, b); caHist.push_back(" " + caIn); caHist.push_back((ok ? "= " : "! ") + String(a.c_str())); if (b.size()) caHist.push_back("  " + String(b.c_str())); while (caHist.size() > 40) caHist.erase(caHist.begin()); if (ok) caIn = ""; }
  else if (k.ch && !k.ctrl && caIn.length() < 80) caIn += k.ch;
}

// ---------- Torch ----------
static int toMode = 0; static void toEnter() { toMode = 0; M5Cardputer.Display.setBrightness(255); } static void toLeave() { M5Cardputer.Display.setBrightness(brightness); }
static bool sosOn(uint32_t t) { static const char* P = "10101000111011101110001010100000000"; return P[t / 200 % 35] == '1'; }
static void toTick() { static int last = -1; uint16_t c = toMode == 0 ? 0xFFFF : toMode == 1 ? 0xF800 : sosOn(millis()) ? 0xFFFF : 0; if (c == last && !dirty) return; last = c; dirty = false; cv.fillScreen(c); push(); }
static void toKey(const Key& k) { dirty = true; if (navCode(k) == K_ESC) goHome(); else toMode = (toMode + 1) % 3; }  // white, red (keeps night vision), SOS
