// Radar maths, no hardware in here: the LD2450 people radar's messages, and working out which way a Bluetooth signal comes from while you turn around.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
namespace radar {
struct Target { int x, y, speed; };  // mm, mm, cm/s (minus = one way, plus = the other). y is straight ahead
struct Parser {
  uint8_t b[30]; int n = 0; Target t[3]; int count = 0;
  static int num(const uint8_t* p) { int v = p[0] | p[1] << 8; return v & 0x8000 ? v - 0x8000 : -v; }
  bool feed(uint8_t c) {  // true when a whole message is in
    static const uint8_t HEAD[] = {0xAA, 0xFF, 0x03, 0x00};
    b[n++] = c;
    if (n <= 4) { while (n && memcmp(b, HEAD, n)) { memmove(b, b + 1, --n); } return false; }
    if (n < 30) return false; n = 0;
    if (b[28] != 0x55 || b[29] != 0xCC) { for (int i = 1; i < 30; i++) if (b[i] == 0xAA) { memmove(b, b + i, 30 - i); n = 30 - i; while (n && memcmp(b, HEAD, n < 4 ? n : 4)) memmove(b, b + 1, --n); break; } return false; }
    count = 0; for (int i = 0; i < 3; i++) { const uint8_t* p = b + 4 + i * 8; if (!(p[0] | p[1] | p[2] | p[3])) continue; Target q = {num(p), num(p + 2), num(p + 4)}; if (q.y > 0 && q.y < 9000 && q.x > -9000 && q.x < 9000) t[count++] = q; }
    return true;
  }
};
// Your body blocks Bluetooth from behind you. Turn once and the signal rises and falls; the middle of the rise is the direction.
struct Sweep {
  static const int S = 12; float sum[S]; uint16_t n[S]; float sq; int total;
  void clear() { memset(sum, 0, sizeof sum); memset(n, 0, sizeof n); sq = 0; total = 0; }
  void add(float deg, float rssi) { int s = (int)(fmodf(fmodf(deg, 360) + 360, 360) / (360 / S)) % S; sum[s] += rssi; n[s]++; sq += rssi * rssi; total++; }
  // dir = degrees clockwise from where you started; false if the rise and fall isn't clear enough to trust
  bool solve(float& dir, float& amp) const {
    float A[3][4] = {{0}}; int used = 0; float all = 0;
    for (int i = 0; i < S; i++) { if (!n[i]) continue; used++; float a = (i + 0.5f) * (6.2831853f / S), v[3] = {1, cosf(a), sinf(a)}, m = sum[i] / n[i], w = n[i] > 4 ? 4 : n[i]; all += sum[i]; for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) A[r][c] += w * v[r] * v[c]; A[r][3] += w * v[r] * m; } }
    amp = 0; dir = 0; if (used < 6 || total < 8) return false;
    float D[3][4]; memcpy(D, A, sizeof A);
    for (int i = 0; i < 3; i++) { int p = i; for (int r = i + 1; r < 3; r++) if (fabsf(D[r][i]) > fabsf(D[p][i])) p = r; if (fabsf(D[p][i]) < 0.3f) return false; for (int c = 0; c < 4; c++) { float t = D[i][c]; D[i][c] = D[p][c]; D[p][c] = t; } for (int r = 0; r < 3; r++) if (r != i) { float f = D[r][i] / D[i][i]; for (int c = i; c < 4; c++) D[r][c] -= f * D[i][c]; } }
    float a0 = D[0][3] / D[0][0], c1 = D[1][3] / D[1][1], s1 = D[2][3] / D[2][2]; amp = sqrtf(c1 * c1 + s1 * s1); dir = atan2f(s1, c1) * 57.29578f; if (dir < 0) dir += 360;
    float err = 0; int gap = 0, run = 0; for (int i = 0; i < S; i++) { float a = (i + 0.5f) * (6.2831853f / S), f = a0 + c1 * cosf(a) + s1 * sinf(a); err -= 2 * f * sum[i] - n[i] * f * f; } err += sq;
    for (int i = 0; i < S * 2; i++) { run = n[i % S] ? 0 : run + 1; if (run > gap) gap = run; }
    float sd = sqrtf((err > 0 ? err : 0) / (total - 3)), se = sd * sqrtf(2.0f / total);  // how far off the rise could be by luck
    return gap <= 3 && amp >= 2 && amp > 2.8f * (se > 0.4f ? se : 0.4f);
  }
};
}  // namespace radar
