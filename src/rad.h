// Radiation map maths: is this reading really above background, or just luck? No hardware in here.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
namespace rad {
static const int WIN = 15;  // seconds of counts behind each reading
struct Line { uint32_t cps, cpm; float usv; };
inline bool parse(const char* s, Line& l) {  // MightyOhm: "CPS, 1, CPM, 16, uSv/hr, 0.09, SLOW"
  unsigned long a, b; float u; char m;
  if (sscanf(s, "CPS, %lu, CPM, %lu, uSv/hr, %f, %c", &a, &b, &u, &m) != 4 || a > 65535 || (m != 'S' && m != 'F' && m != 'I') || !(u >= 0 && u < 1e6f)) return false;
  l = {(uint32_t)a, (uint32_t)b, u};
  return true;
}
inline double chance(uint32_t n, double mean) {  // odds of n or more counts from background alone
  if (!n) return 1;
  if (mean > 150) return 0.5 * erfc((n - 0.5 - mean) / sqrt(2 * mean));
  double t = exp(-mean), sum = t;
  for (uint32_t i = 1; i < n && i < 1000; i++) { t *= mean / i; sum += t; }
  return sum >= 1 ? 0 : 1 - sum;
}
inline float ratio(uint32_t n, int secs, float bgCpm) { return n * 60.0f / secs / bgCpm; }
// 0 background, 1 above it, 2 = 3 times or more, 3 = 10 times or more
inline int level(uint32_t n, int secs, float bgCpm) {
  if (bgCpm <= 0 || chance(n, bgCpm * secs / 60) > 0.0003) return 0;
  float r = ratio(n, secs, bgCpm);
  return r >= 10 ? 3 : r >= 3 ? 2 : 1;
}
}  // namespace rad
