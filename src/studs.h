// Stud finding maths, no hardware in here: how high a knock sounds, and which stud spacing best explains a row of knocks.
#pragma once
#include <math.h>
#include <stdint.h>
#include <algorithm>
#include <vector>
namespace studs {
static const int N = 2048, RATE = 16000;  // 128 ms from the start of a knock
// Between studs drywall booms, over a stud it knocks higher. Returns the middle of the sound in octaves above 50 Hz, or -1 if there's nothing there.
inline float pitch(const int16_t* s, int n = N) {
  float mean = 0; for (int i = 0; i < n; i++) mean += s[i]; mean /= n; float sum = 0, all = 0;
  for (int b = 0; b < 30; b++) {
    float oct = 0.3f + b * 0.17f, f = 50 * exp2f(oct), k = 2 * cosf(6.2831853f * f / RATE), a = 0, p = 0; int m = std::min(n, (int)(RATE / f * 10));  // about ten waves, so each step hears a similar share of the scale
    for (int i = 0; i < m; i++) { float w = i < m / 2 ? 1 : 0.5f + 0.5f * cosf(3.14159f * (2.0f * i / m - 1)), t = (s[i] - mean) * w + k * a - p; p = a; a = t; }
    float e = (a * a + p * p - k * a * p) / m; sum += e * oct; all += e;
  }
  return all > 1 ? sum / all : -1;
}
inline float hz(float oct) { return 50 * exp2f(oct); }
struct Fit { int every = 0, first = 0; float r = 0, rise = 0; bool sure = false; };  // inches; r = how well it matches, 0 to 1
inline float match(const std::vector<float>& v, float step, int every, int first, float& rise) {
  int n = v.size(); float mt = 0, mv = 0; std::vector<float> t(n);
  for (int i = 0; i < n; i++) { float d = fmodf(i * step - first + every * 8.5f, every) - every * 0.5f; t[i] = expf(-d * d / 5.3f); mt += t[i]; mv += v[i]; } mt /= n; mv /= n;
  float tt = 0, vv = 0, tv = 0; for (int i = 0; i < n; i++) { tt += (t[i] - mt) * (t[i] - mt); vv += (v[i] - mv) * (v[i] - mv); tv += (t[i] - mt) * (v[i] - mv); }
  rise = tt > 0 ? tv / tt : 0; return tt > 1e-4f && vv > 1e-6f ? tv / sqrtf(tt * vv) : 0;
}
// Studs are nearly always 16 or 24 inches apart, so a whole row of so-so knocks can be enough to place them.
inline Fit fit(const std::vector<float>& v, float step) {
  Fit f; float span = ((int)v.size() - 1) * step;
  for (int every : {16, 24}) {
    if (span < every + 2) continue;
    for (int o = 0; o < every; o++) { float rise, r = match(v, step, every, o, rise); if (r > f.r + (every == 24 && f.every == 16 ? 0.08f : 0)) { f.every = every; f.first = o; f.r = r; f.rise = rise; } }
  }
  int n = v.size(); f.sure = f.every && f.rise > 0.25f && f.r > std::min(0.93f, 0.45f + 5.0f / n); return f;  // fewer knocks need a better match
}
// Compass chips that turn up on "GY-271" boards. All give a field in microtesla.
struct Chip { const char* name; uint8_t addr; float perUt; };
static const Chip CHIPS[] = {{"QMC5883L", 0x0D, 30.0f}, {"QMC5883P", 0x2C, 37.5f}, {"HMC5883L", 0x1E, 10.9f}};
inline float field(int chip, const uint8_t* d) {  // strength only, so tilting it matters less
  int16_t v[3]; for (int i = 0; i < 3; i++) v[i] = chip == 2 ? (int16_t)(d[i * 2] << 8 | d[i * 2 + 1]) : (int16_t)(d[i * 2 + 1] << 8 | d[i * 2]);
  if (chip == 2) for (int16_t x : v) if (x == -4096) return -1;
  return sqrtf((float)v[0] * v[0] + (float)v[1] * v[1] + (float)v[2] * v[2]) / CHIPS[chip].perUt;
}
}  // namespace studs
