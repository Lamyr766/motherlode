// Snake, Blocks, Bricks, Four in a row and Pong. High scores are saved.
#pragma once
static int gmSel = 0, gmMode = 0; static uint32_t gmAt = 0; static int gmScore = 0, gmBest = 0; static bool gmOver = false, gmPause = false;  // mode 0 menu 1 snake 2 blocks 3 bricks 4 four in a row 5 pong
static const char* GN[] = {"Snake", "Blocks", "Bricks", "Four in a row", "Pong"}; static const char* GK[] = {"hsnake", "hblocks", "hbricks", "hfour", "hpong"};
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
// Four in a row against the Cardputer. Each side is one 64-bit number, 7 bits a column.
static uint64_t frP[2]; static int frH[7], frCol = 3, frTurn = 0, frWon = 0, frN = 0, frLast = -1; static uint32_t frStop = 0; static bool frOut = false; static int frWork = 0; static bool frThink = false;  // won 0 no 1 you 2 me 3 nobody
static bool frFour(uint64_t p) { for (int s : {1, 6, 7, 8}) { uint64_t m = p & (p >> s); if (m & (m >> 2 * s)) return true; } return false; }
static int frWorth(uint64_t me, uint64_t you) { int v = 0; for (int c = 0; c < 7; c++) for (int r = 0; r < 6; r++) for (int s : {1, 6, 7, 8}) { int dc = s == 1 ? 0 : 1, dr = s == 1 ? 1 : s - 7; if (c + 3 * dc > 6 || r + 3 * dr > 5 || r + 3 * dr < 0) continue; int a = 0, b = 0; for (int i = 0; i < 4; i++) { uint64_t t = 1ULL << ((c + i * dc) * 7 + r + i * dr); a += (me & t) != 0; b += (you & t) != 0; } static const int P[] = {0, 1, 5, 20, 0}; if (!b) v += P[a]; if (!a) v -= P[b]; } return v; }
static int frLook(uint64_t me, uint64_t you, int n, int depth, int a, int b) { if (n == 42) return 0; if (!depth) return frWorth(me, you); if (++frWork > 40000 || (int32_t)(millis() - frStop) > 0) { frOut = true; return 0; } static const int O[] = {3, 2, 4, 1, 5, 0, 6}; for (int c : O) if (frH[c] < 6 && frFour(me | 1ULL << (c * 7 + frH[c]))) return 10000 - n; for (int c : O) { if (frH[c] >= 6) continue; uint64_t t = 1ULL << (c * 7 + frH[c]); frH[c]++; int v = -frLook(you, me | t, n + 1, depth - 1, -b, -a); frH[c]--; if (v > a) a = v; if (a >= b || frOut) break; } return a; }
static int frPick() { static const int O[] = {3, 2, 4, 1, 5, 0, 6}; if (frN < 2) return frH[3] ? (esp_random() % 2 ? 2 : 4) : 3; int best = -1; frStop = millis() + 600; frWork = 0; frOut = false; for (int d = 2; d <= 14 && d <= 42 - frN; d++) { int a = -20000, pick = -1; for (int i = -1; i < 7; i++) { int c = i < 0 ? best : O[i]; if (c < 0 || (i >= 0 && c == best) || frH[c] >= 6) continue; uint64_t t = 1ULL << (c * 7 + frH[c]), me = frP[1] | t; int v; if (frFour(me)) v = 15000; else { frH[c]++; v = -frLook(frP[0], me, frN + 1, d - 1, -20000, -a); frH[c]--; } if (frOut) break; if (v > a) { a = v; pick = c; } } if (pick >= 0 && !frOut) best = pick; if (frOut || a > 9000) break; } if (best < 0) for (int c : O) if (frH[c] < 6) return c; return best; }
static void frDrop(int c) { if (frH[c] > 5) return; frP[frTurn] |= 1ULL << (c * 7 + frH[c]++); frLast = c; frN++; if (frFour(frP[frTurn])) frWon = frTurn + 1; else if (frN == 42) frWon = 3; frTurn ^= 1; if (frWon) { if (frWon == 1) gmScore = prefs.getInt("hfour", 0) + 1; gmEnd(); } dirty = true; }
static float pgY[2], pgX, pgYb, pgVx, pgVy; static int pgMe = 0; static void pgServe(int d) { pgX = W / 2; pgYb = 75; pgVx = d * 1.7f; pgVy = (int)(esp_random() % 200 - 100) / 90.0f; }
static void gmStart(int m) {
  gmMode = m; gmScore = 0; gmOver = gmPause = false; gmBest = prefs.getInt(GK[m - 1], 0); gmAt = millis(); dirty = true;
  if (m == 1) { snake = {{8, 7}, {7, 7}, {6, 7}}; sdx = ndx = 1; sdy = ndy = 0; snFood(); }
  if (m == 2) { memset(well, 0, sizeof well); gmLines = 0; pcN = esp_random() % 7; bkNew(); }
  if (m == 3) { for (auto& b : bricks) b = 0xFFF; balls = 3; pad = 120; brServe(); }
  if (m == 4) { static int first = 1; first ^= 1; frP[0] = frP[1] = 0; memset(frH, 0, sizeof frH); frCol = 3; frWon = frN = 0; frLast = -1; frTurn = first; frThink = false; }
  if (m == 5) { pgY[0] = pgY[1] = 75; pgMe = 0; pgServe(1); }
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
  } else if (gmMode == 4) {
    if (frTurn == 1 && !frWon) { if (!frThink) { frThink = true; dirty = true; gmAt = millis(); } else if (millis() - gmAt > 250) { int c = frPick(); frThink = false; frDrop(c); } }
  } else if (gmMode == 5) {
    if (millis() - gmAt < 20) return; gmAt = millis(); bool u = false, d = false; for (auto& p : M5Cardputer.Keyboard.keyList()) { char c = M5Cardputer.Keyboard.getKeyValue(p).value_first; if (c == ';') u = true; if (c == '.') d = true; } pgY[0] = constrain(pgY[0] + (d - u) * 3.6f, TOP + 14.0f, H - 14.0f); float want = pgVx > 0 ? pgYb : 75, sp = std::min(2.6f, 1.25f + gmScore * 0.12f); pgY[1] = constrain(pgY[1] + constrain(want - pgY[1], -sp, sp), TOP + 14.0f, H - 14.0f); pgX += pgVx; pgYb += pgVy;
    if (pgYb < TOP + 3) { pgYb = TOP + 3; pgVy = fabsf(pgVy); } if (pgYb > H - 3) { pgYb = H - 3; pgVy = -fabsf(pgVy); } for (int s = 0; s < 2; s++) { float px = s ? W - 9 : 8; if ((s ? pgVx > 0 && pgX > px - 3 && pgX < px + 5 : pgVx < 0 && pgX < px + 3 && pgX > px - 5) && fabsf(pgYb - pgY[s]) < 16) { pgVx = (s ? -1 : 1) * std::min(4.2f, fabsf(pgVx) * 1.06f); pgVy = (pgYb - pgY[s]) * 0.14f; if (volume) M5Cardputer.Speaker.tone(s ? 500 : 700, 20); } }
    if (pgX > W + 4) { gmScore++; pgServe(-1); } if (pgX < -4) { if (++pgMe >= 5) gmEnd(); else pgServe(1); } dirty = true;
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
static void gmLeave() { if (gmMode && gmMode != 4 && !gmOver) gmEnd(); gmMode = 0; }
static void gmTick() {
  if (gmMode && !gmOver && !gmPause) gmStep();
  if (!dirty) return;
  dirty = false; char b[32];
  if (!gmMode) { header("Games", 0xA81F); for (int i = 0; i < 5; i++) { cv.setFont(&fonts::FreeSansBold9pt7b); cv.setTextColor(i == gmSel ? ACC : DIM); cv.drawString(GN[i], 24, 19 + i * 21); cv.setFont(&fonts::Font0); snprintf(b, sizeof b, i == 3 ? "won %d" : "best %d", (int)prefs.getInt(GK[i], 0)); cv.drawString(b, 176, 24 + i * 21); } footer("Enter play   ` back"); push(); return; }
  if (gmMode == 4) snprintf(b, sizeof b, "won %d", gmBest); else if (gmMode == 5) snprintf(b, sizeof b, "you %d  me %d", gmScore, pgMe); else snprintf(b, sizeof b, "%d   best %d", gmScore, gmBest); header(GN[gmMode - 1], 0xA81F, b);
  if (gmMode == 1) { cv.drawRect(3, TOP, SW * 8 + 2, SH * 8 + 2, PANEL); cv.fillCircle(8 + foodx * 8, TOP + 5 + foody * 8, 3, BAD); for (size_t i = 0; i < snake.size(); i++) cv.fillRect(4 + snake[i].first * 8, TOP + 1 + snake[i].second * 8, 7, 7, i ? 0x05E0 : GOOD); }
  if (gmMode == 2) {
    const int S = 6, X = 90; cv.drawRect(X - 1, TOP - 1, 10 * S + 2, 20 * S + 2, DIM);
    for (int y = 0; y < 20; y++) for (int x = 0; x < 10; x++) if (well[y][x]) cv.fillRect(X + x * S, TOP + y * S, S - 1, S - 1, PC[well[y][x]]);
    for (int i = 0; i < 16; i++) { if (SHAPE[pcT][pcR] >> (15 - i) & 1 && pcY + i / 4 >= 0) cv.fillRect(X + (pcX + i % 4) * S, TOP + (pcY + i / 4) * S, S - 1, S - 1, PC[pcT + 1]); if (SHAPE[pcN][0] >> (15 - i) & 1) cv.fillRect(176 + i % 4 * S, 34 + i / 4 * S, S - 1, S - 1, PC[pcN + 1]); }
    cv.setTextColor(DIM); cv.drawString("next", 176, 20); snprintf(b, sizeof b, "level %d", gmLines / 10 + 1); cv.drawString(b, 176, 74); cv.drawString("; turn", 6, 24); cv.drawString(", / move", 6, 38); cv.drawString(". down", 6, 52); cv.drawString("spc drop", 6, 66);
  }
  if (gmMode == 3) { static const uint16_t C[] = {0xF800, 0xFD20, 0xFFE0, 0x07E0, 0x2C9F}; for (int w = 0; w < 5; w++) for (int c = 0; c < 12; c++) if (bricks[w] >> c & 1) cv.fillRect(c * 20 + 1, 20 + w * 8, 18, 6, C[w]); cv.fillRoundRect(pad - 18, 121, 36, 5, 2, FG); cv.fillCircle(bx, by, 3, ACC); for (int i = 0; i < balls; i++) cv.fillCircle(6 + i * 8, 131, 2, DIM); }
  if (gmMode == 4) { int X = 64, Y = 27, S = 16; cv.fillRoundRect(X - 2, Y - 1, 7 * S + 4, 6 * S + 3, 4, 0x1A9F); for (int c = 0; c < 7; c++) for (int r = 0; r < 6; r++) { uint64_t t = 1ULL << (c * 7 + r); cv.fillCircle(X + c * S + 8, Y + (5 - r) * S + 8, 6, frP[0] & t ? 0xFFE0 : frP[1] & t ? 0xF800 : 0x0000); if (c == frLast && r == frH[c] - 1) cv.fillCircle(X + c * S + 8, Y + (5 - r) * S + 8, 2, 0x0000); } if (!frWon && !frTurn) cv.fillTriangle(X + frCol * S + 3, 17, X + frCol * S + 13, 17, X + frCol * S + 8, 24, 0xFFE0); cv.setTextColor(DIM); cv.drawString("You:", 6, 40); cv.fillCircle(40, 43, 5, 0xFFE0); cv.drawString("Me:", 6, 56); cv.fillCircle(40, 59, 5, 0xF800); if (frThink) cv.drawString("thinking", 6, 76); cv.drawString(", /", 190, 40); cv.drawString("move", 190, 50); cv.drawString("Enter", 190, 66); cv.drawString("drop", 190, 76); }
  if (gmMode == 5) { for (int y = TOP + 4; y < H; y += 10) cv.drawFastVLine(W / 2, y, 5, PANEL); cv.fillRect(4, pgY[0] - 13, 4, 26, ACC); cv.fillRect(W - 8, pgY[1] - 13, 4, 26, FG); cv.fillCircle(pgX, pgYb, 3, FG); }
  if (gmMode == 4 && gmOver) { cv.fillRoundRect(40, 104, 160, 28, 6, PANEL); cv.setTextDatum(middle_center); cv.setTextColor(ACC); cv.drawString(frWon == 1 ? "You won!" : frWon == 2 ? "I got you" : "A draw", 120, 112); cv.setTextColor(FG); cv.drawString("Enter = again   ` = quit", 120, 124); cv.setTextDatum(top_left); }
  else if (gmOver || gmPause) { cv.fillRoundRect(40, 48, 160, 40, 6, PANEL); cv.setTextDatum(middle_center); cv.setTextColor(ACC); cv.drawString(gmPause ? "Paused" : gmScore && gmScore >= gmBest ? "New best score!" : "Game over", 120, 60); cv.setTextColor(FG); cv.drawString(gmPause ? "p = keep going" : "Enter = again   ` = quit", 120, 75); cv.setTextDatum(top_left); }
  push();
}
static void gmKey(const Key& k) {
  dirty = true; int n = navCode(k);
  if (!gmMode) { if (n == K_ESC) goHome(); else if (n == K_UP) gmSel = (gmSel + 4) % 5; else if (n == K_DOWN) gmSel = (gmSel + 1) % 5; else if (n == K_ENTER) gmStart(gmSel + 1); return; }
  if (n == K_ESC) { if (!gmOver && gmMode != 4) gmEnd(); gmMode = 0; return; }
  if (gmOver) { if (n == K_ENTER) gmStart(gmMode); return; }
  if (k.ch == 'p') { gmPause = !gmPause; gmAt = millis(); return; }
  if (gmPause) return;
  if (gmMode == 4) { if (n == K_LEFT) frCol = (frCol + 6) % 7; if (n == K_RIGHT) frCol = (frCol + 1) % 7; if (k.ch >= '1' && k.ch <= '7') frCol = k.ch - '1'; if ((n == K_ENTER || n == K_DOWN || k.ch == ' ') && !frTurn && !frWon) frDrop(frCol); return; }
  if (gmMode == 1) { if (n == K_UP && !sdy) { ndx = 0; ndy = -1; } if (n == K_DOWN && !sdy) { ndx = 0; ndy = 1; } if (n == K_LEFT && !sdx) { ndx = -1; ndy = 0; } if (n == K_RIGHT && !sdx) { ndx = 1; ndy = 0; } }
  if (gmMode == 2) {
    if (n == K_LEFT && !bkHit(pcT, pcR, pcX - 1, pcY)) pcX--; if (n == K_RIGHT && !bkHit(pcT, pcR, pcX + 1, pcY)) pcX++;
    if (n == K_DOWN) { if (!bkHit(pcT, pcR, pcX, pcY + 1)) pcY++; gmAt = millis(); }
    if (n == K_UP) { int r = (pcR + 1) % 4; for (int d : {0, -1, 1, -2, 2}) if (!bkHit(pcT, r, pcX + d, pcY)) { pcR = r; pcX += d; break; } }
    if (k.ch == ' ') { while (!bkHit(pcT, pcR, pcX, pcY + 1)) pcY++; bkLock(); gmAt = millis(); }
  }
}
