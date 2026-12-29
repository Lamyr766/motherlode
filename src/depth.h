// The maths behind the shaft depth app. No hardware in here, so it can be tested on a PC.
#pragma once
#include <math.h>
#include <stdint.h>
#include <vector>
namespace depth {
static const float BINS = 0.004f;   // seconds of sound per stored level
static const float BLANK = 0.30f;  // ignore the click of the key coming up
struct Rock { const char* name; float vt; };  // vt = roughly how fast it can ever fall (air drag), m/s
static const Rock ROCKS[] = {{"golf ball", 40}, {"fist", 57}, {"two fists", 78}};
static const float SOUND = 337.0f;  // m/s at about 10 C
inline double fallTime(double d, double vt) { return vt / 9.81 * acosh(exp(9.81 * d / (vt * vt))); }
inline double heardAfter(double d, double vt) { return fallTime(d, vt) + d / SOUND; }
inline double fromTime(double t, double vt) {  // seconds from release to hearing it -> metres
  double lo = 0, hi = 600;
  if (t <= 0) return 0;
  for (int i = 0; i < 50; i++) { double m = (lo + hi) / 2; if (heardAfter(m, vt) < t) lo = m; else hi = m; }
  return lo;
}
struct Hit { int bin; uint16_t level; };
// e = loudness per bin, rel = bin where the rock was let go, sens 1..9
// A landing is a sharp jump above whatever the last quarter second sounded like, so slow wind gusts don't count.
inline std::vector<Hit> hits(const std::vector<uint16_t>& e, int rel, int sens) {
  std::vector<Hit> out;
  int a = std::max(0, rel - 275), b = rel - 25;  // the quiet second before the drop, minus the hand moving
  if (b - a < 50) return out;
  double sum = 0; for (int i = a; i < b; i++) sum += e[i];
  double mean = sum / (b - a), k = 1.9 - 0.18 * sens, thr = std::max(mean * 2.2, 24.0) * k;  // sens 5 -> k = 1.0
  int last = -1000;
  for (int i = rel + (int)(BLANK / BINS); i + 4 < (int)e.size() && out.size() < 12; i++) {
    if (e[i] < thr || i - last < 30) continue;
    double before = 0; uint16_t top = 0; int n = 0;
    for (int j = std::max(i - 60, rel + 60); j < i - 1; j++) { before += e[j]; top = std::max(top, e[j]); n++; }
    if (n < 8) continue;
    before /= n;
    double next = (e[i + 1] + e[i + 2] + e[i + 3]) / 3.0;  // must last: a one-off click is a gap in the audio, not a rock
    bool ringing = i - last < 60;
    if (e[i] < before * (1 + 1.6 * k) || (!ringing && e[i] < top * (1 + 0.25 * k)) || next < before * (1 + k)) continue;
    uint16_t pk = 0; for (int j = i; j < i + 12 && j < (int)e.size(); j++) pk = std::max(pk, e[j]);
    out.push_back({i, pk}); last = i;
  }
  return out;
}
}  // namespace depth
