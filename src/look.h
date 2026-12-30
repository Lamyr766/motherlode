// Looks, text size, magnifier and screen savers. Changed in the Settings app.
#pragma once
enum { LOOK_COLOR, LOOK_NIGHT, LOOK_AMBER, LOOK_GREEN, LOOK_SUN, LOOK_N };
static const char* LOOKS[] = {"Normal", "Night red", "Amber", "Green", "Sunlight"};
struct Accent { const char* name; uint16_t c; };
static const Accent ACCENTS[] = {{"Orange", 0xFD20}, {"Gold", 0xFFE0}, {"Pink", 0xFC9F}, {"Purple", 0xC41F}, {"Blue", 0x5D1F}, {"Cyan", 0x07FF}, {"Green", 0x47E8}, {"White", 0xFFFF}};
static const int ACCENT_N = 8;
static const char* SAVERS[] = {"Just dim", "Lantern", "Gems", "Code rain", "Stars", "Clock", "Surprise me"};
static const int SAVER_N = 7;
static const int SAVE_MIN[] = {1, 2, 5, 10, 0}, OFF_MIN[] = {1, 5, 15, 0};  // 0 = never
static int look = 0, accent = 0, saver = 1, saveIdx = 1, offIdx = 1;
static bool bigText = false, zoomOn = false, dimmed = false, screenOff = false;
static int zoomX = 0, zoomY = 0;
static uint16_t ramp[64];  // brightness -> screen colour, bytes already swapped for the display

static void lookApply() {
  ACC = ACCENTS[accent].c;
  SEL = ((ACC >> 11) * 5 / 16 + 2) << 11 | ((ACC >> 5 & 63) * 5 / 16 + 4) << 5 | ((ACC & 31) * 5 / 16 + 2);
  for (int i = 0; i < 64; i++) {
    int r = 0, g = 0, b = 0, v = look == LOOK_SUN ? i * 255 / 63 : 255 * powf(i / 63.0f, 0.7f);  // lift the dim text
    if (look == LOOK_NIGHT) r = v;
    if (look == LOOK_AMBER) { r = v; g = v * 62 / 100; }
    if (look == LOOK_GREEN) { r = v / 5; g = v; b = v / 4; }
    if (look == LOOK_SUN) r = g = b = 255 - std::min(255, v * 17 / 10);
    uint16_t c = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
    ramp[i] = c << 8 | c >> 8;
  }
}
static void lookLoad() {
  look = constrain((int)prefs.getInt("look", 0), 0, LOOK_N - 1); accent = constrain((int)prefs.getInt("accent", 0), 0, ACCENT_N - 1);
  saver = constrain((int)prefs.getInt("saver", 1), 0, SAVER_N - 1); saveIdx = constrain((int)prefs.getInt("savemin", 1), 0, 4); offIdx = constrain((int)prefs.getInt("offmin", 1), 0, 3);
  bigText = prefs.getBool("big", false);
  lookApply();
}
static uint8_t luma(uint16_t c) {  // plain 565 -> 0..63. Pure colours are kept fairly bright so red warnings survive
  int r = (c >> 11) * 2, g = c >> 5 & 63, b = (c & 31) * 2;
  return std::max((r * 5 + g * 9 + b * 2) >> 4, std::max(r, std::max(g, b)) * 5 >> 3);
}
#ifdef MOTHERLODE_SIM
static uint16_t simDisp[H][W];
#endif
static String noteBar;  // a reminder, drawn over whatever app is open
static void push() {
  if (noteBar.length()) { cv.setFont(&fonts::Font2); cv.setTextDatum(top_left); cv.fillRect(0, 0, W, 34, 0xF800); cv.setTextColor(0xFFFF); cv.drawString(noteBar, 5, 1); cv.setFont(&fonts::Font0); cv.drawString("Press any key", 5, 22); }
  int lk = dimmed && saver && look == LOOK_SUN ? LOOK_COLOR : look;
  if (!zoomOn && lk == LOOK_COLOR) {
    cv.pushSprite(0, 0);
#ifdef MOTHERLODE_SIM
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { auto c = cv.readPixelRGB(x, y); simDisp[y][x] = (c.r >> 3) << 11 | (c.g >> 2) << 5 | c.b >> 3; }
#endif
    return;
  }
  static uint16_t line[W];
  const uint8_t* buf = (const uint8_t*)cv.getBuffer();
  if (!buf) return;
  bool lite = cv.getColorDepth() == 8;
  M5Cardputer.Display.startWrite();
  for (int y = 0; y < H; y++) {
    int sy = zoomOn ? zoomY + y / 2 : y;
    if (!zoomOn || !(y & 1) || !y) for (int x = 0; x < W; x++) {
      int sx = zoomOn ? zoomX + x / 2 : x;
      uint16_t c;
      if (lite) { uint8_t p = buf[sy * W + sx]; int r = p >> 5, g = p >> 2 & 7, b = p & 3; c = (r << 2 | r >> 1) << 11 | (g << 3 | g) << 5 | (b << 3 | b << 1 | b >> 1); }
      else { uint16_t p = ((const uint16_t*)buf)[sy * W + sx]; c = p << 8 | p >> 8; }
      line[x] = lk ? ramp[luma(c)] : (uint16_t)(c << 8 | c >> 8);
    }
    M5Cardputer.Display.pushImage(0, y, W, 1, (const lgfx::swap565_t*)line);
#ifdef MOTHERLODE_SIM
    for (int x = 0; x < W; x++) simDisp[y][x] = line[x] << 8 | line[x] >> 8;
#endif
  }
  M5Cardputer.Display.endWrite();
}

// ---------- text size: lists and reading screens use these instead of fixed numbers ----------
static void body() { cv.setFont(bigText ? (const lgfx::IFont*)&fonts::Font2 : (const lgfx::IFont*)&fonts::Font0); }
static int lineH(int small) { return bigText ? 16 : small; }
static int rowsFor(int n, int small) { return bigText ? n * small / 16 : n; }  // how many fit where n small rows did
static int up() { return bigText ? 3 : 0; }                                       // taller letters start a bit higher
static String fitPx(const String& s, int px) {  // cut the end off until it fits
  String o = s;
  while (o.length() > 1 && cv.textWidth(o.c_str()) > px) o = o.substring(0, o.length() - 1);
  return o;
}
static void wrapText(std::vector<String>& out, const String& s, int smallCols) {
  if (!bigText) { wrapInto(out, s, smallCols); return; }
  body();
  int start = 0, len = s.length(), px = W - 8;
  while (start < len) {
    int nl = s.indexOf('\n', start), limit = nl < 0 ? len : nl, end = start, space = -1, w = 0;
    while (end < limit) {
      char c[2] = {s[end], 0}; w += cv.textWidth(c);
      if (w > px) break;
      if (s[end] == ' ') space = end;
      end++;
    }
    if (end >= limit) { out.push_back(s.substring(start, limit)); start = limit + (nl >= 0); }
    else if (space > start) { out.push_back(s.substring(start, space)); start = space + 1; }
    else { end = std::max(end, start + 1); out.push_back(s.substring(start, end)); start = end; }
  }
  cv.setFont(&fonts::Font0);
}
static void inputBar(const String& draft) {
  int h = bigText ? 18 : 14;
  cv.fillRect(0, H - h, W, h, PANEL);
  body();
  cv.setTextColor(ACC);
  String t = draft + "_";
  if ((int)t.length() > 60) t = t.substring(t.length() - 60);
  while (t.length() > 1 && cv.textWidth(t.c_str()) > W - 8) t = t.substring(1);
  cv.drawString(t, 4, bigText ? H - 17 : H - 11);
  cv.setFont(&fonts::Font0);
}

// ---------- screen savers ----------
static int saverNow = 1; static uint32_t saverAt = 0;
struct Gem { float x, y, vx, vy, a, va; int r; uint16_t hue; };
static Gem gems[7]; static float starX[70], starY[70], starZ[70]; static int8_t rainY[40]; static uint8_t rainV[40];
static uint16_t shade(int r, int g, int b, int k) { return cv.color565(std::min(255, r * k >> 8), std::min(255, g * k >> 8), std::min(255, b * k >> 8)); }  // k 256 = as is
static uint32_t rockHash(int x, int y) { uint32_t h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static float rnd() { return (esp_random() & 0xFFFF) / 65536.0f; }
static void saverStart() {
  saverNow = saver == SAVER_N - 1 ? 1 + esp_random() % (SAVER_N - 2) : saver;
  saverAt = 0;
  for (auto& g : gems) g = {20 + rnd() * 200, 20 + rnd() * 95, (rnd() - 0.5f) * 2.4f, (rnd() - 0.5f) * 2.0f, rnd() * 6, (rnd() - 0.5f) * 0.12f, 9 + (int)(rnd() * 11), (uint16_t)(esp_random() % 6)};
  for (int i = 0; i < 70; i++) { starX[i] = rnd() * 2 - 1; starY[i] = rnd() * 2 - 1; starZ[i] = 0.1f + rnd() * 0.9f; }
  for (int i = 0; i < 40; i++) { rainY[i] = -(int)(rnd() * 20); rainV[i] = 1 + esp_random() % 3; }
}
static void saverTick() {
  if (millis() - saverAt < 50) return;
  saverAt = millis();
  float t = saverAt / 1000.0f; char b[24];
  cv.fillScreen(BG); cv.setTextSize(1); cv.setTextDatum(top_left); cv.setFont(&fonts::Font0);
  if (saverNow == 1) {  // a lantern wandering over a rock face, with crystals that catch the light
    float lx = 120 + 85 * sinf(t * 0.31f) + 14 * sinf(t * 1.1f), ly = 68 + 38 * sinf(t * 0.43f + 1), fl = 0.86f + 0.09f * sinf(t * 11) + 0.05f * sinf(t * 23.7f), R = 72 * fl;
    for (int y = 0; y < 27; y++) for (int x = 0; x < 40; x++) {
      float dx = x * 6 + 3 - lx, dy = y * 5 + 2 - ly, d = sqrtf(dx * dx + dy * dy);
      if (d > R) continue;
      float l = 1 - d / R; uint32_t h = rockHash(x, y); int k = l * l * 256 * fl * (0.55f + (h & 63) / 110.0f);
      if (h % 37 == 0) { static const uint8_t C[][3] = {{120, 255, 230}, {190, 130, 255}, {255, 215, 90}, {130, 255, 130}}; const uint8_t* c = C[h >> 8 & 3]; k = l * 420 * (0.6f + 0.4f * sinf(t * 5 + (h >> 12 & 7))); cv.fillRect(x * 6, y * 5, 6, 5, shade(c[0], c[1], c[2], k)); }
      else cv.fillRect(x * 6, y * 5, 6, 5, shade(235, 160, 90, k));
    }
  } else if (saverNow == 2) {
    static const uint8_t C[][3] = {{90, 220, 255}, {190, 110, 255}, {255, 90, 120}, {110, 255, 150}, {255, 200, 70}, {120, 150, 255}};
    for (auto& g : gems) {
      g.x += g.vx; g.y += g.vy; g.a += g.va;
      if (g.x < g.r || g.x > W - g.r) { g.vx = -g.vx; g.x = constrain(g.x, (float)g.r, (float)(W - g.r)); }
      if (g.y < g.r || g.y > H - g.r) { g.vy = -g.vy; g.y = constrain(g.y, (float)g.r, (float)(H - g.r)); }
      const uint8_t* c = C[g.hue];
      for (int i = 0; i < 6; i++) { float a = g.a + i * 1.0472f, e = a + 1.0472f; int k = 110 + 130 * (0.5f + 0.5f * sinf(a + 0.5f + t)); cv.fillTriangle(g.x, g.y, g.x + cosf(a) * g.r, g.y + sinf(a) * g.r, g.x + cosf(e) * g.r, g.y + sinf(e) * g.r, shade(c[0], c[1], c[2], k)); }
      cv.fillCircle(g.x, g.y, g.r / 3, shade(c[0], c[1], c[2], 300));
    }
  } else if (saverNow == 3) {
    static uint32_t step = 0; step++;
    for (int i = 0; i < 40; i++) {
      if (step % rainV[i] == 0 && ++rainY[i] > 17 + 12) { rainY[i] = -(int)(esp_random() % 12); rainV[i] = 1 + esp_random() % 3; }
      for (int j = 0; j < 12; j++) { int y = rainY[i] - j; if (y < 0 || y > 16) continue; char c = 33 + rockHash(i, y + (j ? 0 : step)) % 90; cv.setTextColor(j ? shade(60, 255, 110, 240 - j * 19) : FG); cv.drawChar(c, i * 6, y * 8); }
    }
  } else if (saverNow == 4) {
    for (int i = 0; i < 70; i++) {
      starZ[i] -= 0.012f; if (starZ[i] < 0.05f) { starX[i] = rnd() * 2 - 1; starY[i] = rnd() * 2 - 1; starZ[i] = 1; }
      int x = 120 + starX[i] * 60 / starZ[i], y = 67 + starY[i] * 34 / starZ[i]; if (x < 0 || y < 0 || x >= W || y >= H) { starZ[i] = 0; continue; }
      int k = 256 * (1.05f - starZ[i]); cv.fillCircle(x, y, starZ[i] < 0.35f ? 1 : 0, shade(255, 255, 255, k));
    }
  } else {
    int x = 120 + 50 * sinf(t * 0.11f), y = 60 + 32 * sinf(t * 0.17f); cv.setTextDatum(middle_center); cv.setTextColor(ACC);
    if (clockSet()) { time_t n = time(nullptr); struct tm m; localtime_r(&n, &m); strftime(b, sizeof b, "%H:%M", &m); cv.setFont(&fonts::Font7); } else { snprintf(b, sizeof b, "MOTHERLODE"); cv.setFont(&fonts::Font4); }
    cv.drawString(b, x, y); cv.setFont(&fonts::Font0); cv.setTextColor(DIM); snprintf(b, sizeof b, "%d%%", (int)M5Cardputer.Power.getBatteryLevel()); cv.drawString(b, x, y + 34); cv.setTextDatum(top_left);
  }
  if (saverNote) { snprintf(b, sizeof b, "%d new on mesh", saverNote); cv.setTextColor(FG); cv.drawString(b, 4, H - 10); }
  bool z = zoomOn; zoomOn = false; push(); zoomOn = z;
}

// ---------- the Look page ----------
static int lookSel = 0;
static const int LOOK_ROWS = 6;
static String minStr(int m) { return m ? String(m) + " min" : String("never"); }
static void lookTick() {
  static const char* L[] = {"Look", "Accent colour", "Text size", "Screen saver", "Starts after", "Screen off after"};
  static const char* T[] = {"Night red saves your eyes in the dark", "Used in the Normal look", "Tap opt in any app for a 2x magnifier", "p = preview it", "Apps like GPS and Shaft stay awake", "Counted from when the saver starts"};
  String v[] = {LOOKS[look], ACCENTS[accent].name, bigText ? "Large" : "Normal", SAVERS[saver], minStr(SAVE_MIN[saveIdx]), minStr(OFF_MIN[offIdx])};
  header("Settings: look", ACC, "1/2");
  int rows = rowsFor(LOOK_ROWS, 15), top = constrain(lookSel - rows / 2, 0, LOOK_ROWS - rows);
  for (int r = 0; r < rows; r++) {
    int i = top + r, y = 19 + r * lineH(15); if (i == lookSel) cv.fillRect(0, y - 3, W, lineH(14), SEL);
    body(); cv.setTextColor(i == lookSel ? ACC : DIM); cv.drawString(L[i], 6, y - up()); cv.setTextColor(i == 1 ? ACC : FG); cv.drawString("< " + v[i] + " >", 118, y - up());
  }
  cv.setFont(&fonts::Font0); cv.setTextColor(DIM); cv.drawString(T[lookSel], 6, 112);
  footer("; . pick  , / change  Tab setup  ` back");
  push();
}
static void lookKey(const Key& k) {
  int n = navCode(k), d = n == K_RIGHT || n == K_ENTER ? 1 : n == K_LEFT ? -1 : 0;
  if (k.ch == 'p') { lastInput = millis() - 3600000UL; return; }  // pretend nobody has touched it for an hour
  if (n == K_UP) lookSel = (lookSel + LOOK_ROWS - 1) % LOOK_ROWS;
  if (n == K_DOWN) lookSel = (lookSel + 1) % LOOK_ROWS;
  if (!d) return;
  auto turn = [&](int& x, int count, const char* key) { x = (x + d + count) % count; prefs.putInt(key, x); };
  switch (lookSel) {
    case 0: turn(look, LOOK_N, "look"); break;
    case 1: turn(accent, ACCENT_N, "accent"); break;
    case 2: bigText = !bigText; prefs.putBool("big", bigText); break;
    case 3: turn(saver, SAVER_N, "saver"); break;
    case 4: turn(saveIdx, 5, "savemin"); break;
    case 5: turn(offIdx, 4, "offmin"); break;
  }
  lookApply();
}
