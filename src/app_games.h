// Snake, Blocks and Bricks. High scores are saved.
#pragma once
static int gmSel = 0, gmMode = 0; static uint32_t gmAt = 0; static int gmScore = 0, gmBest = 0; static bool gmOver = false, gmPause = false;  // mode 0 menu 1 snake 2 blocks 3 bricks
static const char* GN[] = {"Snake", "Blocks", "Bricks"}; static const char* GK[] = {"hsnake", "hblocks", "hbricks"};
static std::vector<std::pair<int8_t, int8_t>> snake; static int sdx, sdy, ndx, ndy, foodx, foody; static const int SW = 29, SH = 14;
static uint8_t well[20][10]; static int pcT, pcR, pcX, pcY, pcN, gmLines;
static const uint16_t SHAPE[7][4] = {{0x0F00, 0x2222, 0x00F0, 0x4444}, {0x0660, 0x0660, 0x0660, 0x0660}, {0x0E40, 0x4C40, 0x4E00, 0x4640}, {0x06C0, 0x8C40, 0x6C00, 0x4620}, {0x0C60, 0x4C80, 0xC600, 0x2640}, {0x08E0, 0x6440, 0x0E20, 0x44C0}, {0x02E0, 0x4460, 0x0E80, 0xC440}};
static const uint16_t PC[8] = {0, 0x07FF, 0xFFE0, 0xA81F, 0x07E0, 0xF800, 0x2C9F, 0xFD20};
static float bx, by, bvx, bvy, pad; static uint32_t bricks[5]; static int balls;
static void gmEnd() { gmOver = true; if (gmScore > gmBest) { gmBest = gmScore; prefs.putInt(GK[gmMode - 1], gmBest); } dirty = true; }
static void snFood() { bool hit; do { foodx = esp_random() % SW; foody = esp_random() % SH; hit = false; for (auto& s : snake) if (s.first == foodx && s.second == foody) hit = true; } while (hit); }
static bool bkHit(int t, int r, int x, int y) { for (int i = 0; i < 16; i++) if (SHAPE[t][r] >> (15 - i) & 1) { int cx = x + i % 4, cy = y + i / 4; if (cx < 0 || cx > 9 || cy > 19 || (cy >= 0 && well[cy][cx])) return true; } return false; }
static void bkNew() { pcT = pcN; pcN = esp_random() % 7; pcR = 0; pcX = 3; pcY = -1; if (bkHit(pcT, pcR, pcX, pcY)) gmEnd(); }
static void bkLock() {
  for (int i = 0; i < 16; i++) if (SHAPE[pcT][pcR] >> (15 - i) & 1) { int y = pcY + i / 4; if (y < 0) { gmEnd(); return; } well[y][pcX + i % 4] = pcT + 1; }
  int n = 0; for (int y = 19; y >= 0; y--) { bool full = true; for (int x = 0; x < 10; x++) if (!well[y][x]) full = false; if (full) { memmove(well[1], well[0], y * 10); memset(well[0], 0, 10); n++; y++; } }
  static const int P[] = {0, 40, 100, 300, 1200}; gmScore += P[n] * (gmLines / 10 + 1); gmLines += n; bkNew();
}
static void brServe() { bx = pad; by = 108; bvx = (esp_random() % 2 ? 1 : -1) * 1.3f; bvy = -2.1f; }
static void gmStart(int m) {
  gmMode = m; gmScore = 0; gmOver = gmPause = false; gmBest = prefs.getInt(GK[m - 1], 0); gmAt = millis(); dirty = true;
  if (m == 1) { snake = {{8, 7}, {7, 7}, {6, 7}}; sdx = ndx = 1; sdy = ndy = 0; snFood(); }
  if (m == 2) { memset(well, 0, sizeof well); gmLines = 0; pcN = esp_random() % 7; bkNew(); }
  if (m == 3) { for (auto& b : bricks) b = 0xFFF; balls = 3; pad = 120; brServe(); }
}
static void gmStep() {
  if (gmMode == 1) {
    if (millis() - gmAt < (uint32_t)std::max(65, 150 - gmScore * 2)) return;
    gmAt = millis(); sdx = ndx; sdy = ndy; int x = snake[0].first + sdx, y = snake[0].second + sdy; bool eat = x == foodx && y == foody;
    if (x < 0 || y < 0 || x >= SW || y >= SH) { gmEnd(); return; }
    for (size_t i = 0; i + (eat ? 0 : 1) < snake.size(); i++) if (snake[i].first == x && snake[i].second == y) { gmEnd(); return; }
    snake.insert(snake.begin(), {(int8_t)x, (int8_t)y}); if (eat) { gmScore++; if (snake.size() >= (size_t)SW * SH) { gmEnd(); return; } snFood(); } else snake.pop_back(); dirty = true;
  } else if (gmMode == 2) {
    if (millis() - gmAt < (uint32_t)std::max(80, 600 - gmLines / 10 * 55)) return;
    gmAt = millis(); if (bkHit(pcT, pcR, pcX, pcY + 1)) bkLock(); else pcY++; dirty = true;
  } else {
    if (millis() - gmAt < 20) return;
    gmAt = millis(); bool l = false, r = false; for (auto& p : M5Cardputer.Keyboard.keyList()) { char c = M5Cardputer.Keyboard.getKeyValue(p).value_first; if (c == ',') l = true; if (c == '/') r = true; }
    pad = constrain(pad + (r - l) * 4.5f, 18.0f, W - 18.0f); bx += bvx; by += bvy;
    if (bx < 2 || bx > W - 2) { bvx = -bvx; bx = constrain(bx, 2.0f, W - 2.0f); } if (by < TOP + 2) { bvy = fabsf(bvy); by = TOP + 2; }
    if (bvy > 0 && by > 118 && by < 124 && fabsf(bx - pad) < 20) { bvy = -fabsf(bvy); bvx = (bx - pad) * 0.13f; if (fabsf(bvx) < 0.25f) bvx = bvx < 0 ? -0.25f : 0.25f; }
    int c = bx / 20, w = (by - 20) / 8; if (by >= 20 && w < 5 && c >= 0 && c < 12 && bricks[w] >> c & 1) { bricks[w] &= ~(1u << c); bvy = -bvy; gmScore += 5 - w; bool any = false; for (auto b : bricks) any |= b; if (!any) { for (auto& b : bricks) b = 0xFFF; bvy *= 1.1f; brServe(); } }
    if (by > H) { if (--balls <= 0) gmEnd(); else brServe(); } dirty = true;
  }
}
static void gmEnter() { gmMode = 0; }
static void gmLeave() { if (gmMode && !gmOver) gmEnd(); gmMode = 0; }
static void gmTick() {
  if (gmMode && !gmOver && !gmPause) gmStep();
  if (!dirty) return;
  dirty = false; char b[32];
  if (!gmMode) { header("Games", 0xA81F); for (int i = 0; i < 3; i++) { cv.setFont(&fonts::Font4); cv.setTextColor(i == gmSel ? ACC : DIM); cv.drawString(GN[i], 60, 24 + i * 30); cv.setFont(&fonts::Font0); snprintf(b, sizeof b, "best %d", (int)prefs.getInt(GK[i], 0)); cv.drawString(b, 170, 32 + i * 30); } footer("Enter play   ` back"); push(); return; }
  snprintf(b, sizeof b, "%d   best %d", gmScore, gmBest); header(GN[gmMode - 1], 0xA81F, b);
  if (gmMode == 1) { cv.drawRect(3, TOP, SW * 8 + 2, SH * 8 + 2, PANEL); cv.fillCircle(8 + foodx * 8, TOP + 5 + foody * 8, 3, BAD); for (size_t i = 0; i < snake.size(); i++) cv.fillRect(4 + snake[i].first * 8, TOP + 1 + snake[i].second * 8, 7, 7, i ? 0x05E0 : GOOD); }
  if (gmMode == 2) {
    const int S = 6, X = 90; cv.drawRect(X - 1, TOP - 1, 10 * S + 2, 20 * S + 2, DIM);
    for (int y = 0; y < 20; y++) for (int x = 0; x < 10; x++) if (well[y][x]) cv.fillRect(X + x * S, TOP + y * S, S - 1, S - 1, PC[well[y][x]]);
    for (int i = 0; i < 16; i++) { if (SHAPE[pcT][pcR] >> (15 - i) & 1 && pcY + i / 4 >= 0) cv.fillRect(X + (pcX + i % 4) * S, TOP + (pcY + i / 4) * S, S - 1, S - 1, PC[pcT + 1]); if (SHAPE[pcN][0] >> (15 - i) & 1) cv.fillRect(176 + i % 4 * S, 34 + i / 4 * S, S - 1, S - 1, PC[pcN + 1]); }
    cv.setTextColor(DIM); cv.drawString("next", 176, 20); snprintf(b, sizeof b, "level %d", gmLines / 10 + 1); cv.drawString(b, 176, 74); cv.drawString("; turn", 6, 24); cv.drawString(", / move", 6, 38); cv.drawString(". down", 6, 52); cv.drawString("spc drop", 6, 66);
  }
  if (gmMode == 3) { static const uint16_t C[] = {0xF800, 0xFD20, 0xFFE0, 0x07E0, 0x2C9F}; for (int w = 0; w < 5; w++) for (int c = 0; c < 12; c++) if (bricks[w] >> c & 1) cv.fillRect(c * 20 + 1, 20 + w * 8, 18, 6, C[w]); cv.fillRoundRect(pad - 18, 121, 36, 5, 2, FG); cv.fillCircle(bx, by, 3, ACC); for (int i = 0; i < balls; i++) cv.fillCircle(6 + i * 8, 131, 2, DIM); }
  if (gmOver || gmPause) { cv.fillRoundRect(40, 48, 160, 40, 6, PANEL); cv.setTextDatum(middle_center); cv.setTextColor(ACC); cv.drawString(gmPause ? "Paused" : gmScore && gmScore >= gmBest ? "New best score!" : "Game over", 120, 60); cv.setTextColor(FG); cv.drawString(gmPause ? "p = keep going" : "Enter = again   ` = quit", 120, 75); cv.setTextDatum(top_left); }
  push();
}
static void gmKey(const Key& k) {
  dirty = true; int n = navCode(k);
  if (!gmMode) { if (n == K_ESC) goHome(); else if (n == K_UP) gmSel = (gmSel + 2) % 3; else if (n == K_DOWN) gmSel = (gmSel + 1) % 3; else if (n == K_ENTER) gmStart(gmSel + 1); return; }
  if (n == K_ESC) { if (!gmOver) gmEnd(); gmMode = 0; return; }
  if (gmOver) { if (n == K_ENTER) gmStart(gmMode); return; }
  if (k.ch == 'p') { gmPause = !gmPause; gmAt = millis(); return; }
  if (gmPause) return;
  if (gmMode == 1) { if (n == K_UP && !sdy) { ndx = 0; ndy = -1; } if (n == K_DOWN && !sdy) { ndx = 0; ndy = 1; } if (n == K_LEFT && !sdx) { ndx = -1; ndy = 0; } if (n == K_RIGHT && !sdx) { ndx = 1; ndy = 0; } }
  if (gmMode == 2) {
    if (n == K_LEFT && !bkHit(pcT, pcR, pcX - 1, pcY)) pcX--; if (n == K_RIGHT && !bkHit(pcT, pcR, pcX + 1, pcY)) pcX++;
    if (n == K_DOWN) { if (!bkHit(pcT, pcR, pcX, pcY + 1)) pcY++; gmAt = millis(); }
    if (n == K_UP) { int r = (pcR + 1) % 4; for (int d : {0, -1, 1, -2, 2}) if (!bkHit(pcT, r, pcX + d, pcY)) { pcR = r; pcX += d; break; } }
    if (k.ch == ' ') { while (!bkHit(pcT, pcR, pcX, pcY + 1)) pcY++; bkLock(); gmAt = millis(); }
  }
}
