// Where the sun and moon are, with no internet and no hardware in here. Times are Unix seconds.
#pragma once
#include <math.h>
#include <stdint.h>
namespace astro {
static const double R = M_PI / 180;
struct Pos { double alt, az; };  // degrees; az clockwise from true north
inline double wrap(double x) { x = fmod(x, 360); return x < 0 ? x + 360 : x; }
inline double days(int64_t t) { return t / 86400.0 - 10957.5; }  // since J2000
inline Pos look(double d, double ra, double dec, double lat, double lon) {
  double h = wrap(280.46061837 + 360.98564736629 * d + lon - ra) * R, a = lat * R, e = dec * R, s = sin(a) * sin(e) + cos(a) * cos(e) * cos(h);
  return {asin(s < -1 ? -1 : s > 1 ? 1 : s) / R, wrap(atan2(-sin(h) * cos(e), sin(e) * cos(a) - cos(e) * sin(a) * cos(h)) / R)};
}
inline double sunLon(double d) { double g = (357.52911 + 0.98560028 * d) * R; return wrap(280.46646 + 0.98564736 * d + 1.914602 * sin(g) + 0.019993 * sin(2 * g) + 0.000289 * sin(3 * g) - 0.00569); }
inline void toEq(double lon, double lat, double d, double& ra, double& dec) { double e = (23.439291 - 3.563e-7 * d) * R, l = lon * R, b = lat * R; ra = wrap(atan2(sin(l) * cos(e) - tan(b) * sin(e), cos(l)) / R); dec = asin(sin(b) * cos(e) + cos(b) * sin(e) * sin(l)) / R; }
inline Pos sun(int64_t t, double lat, double lon) { double d = days(t), ra, dec; toEq(sunLon(d), 0, d, ra, dec); return look(d, ra, dec, lat, lon); }
inline void moonEcl(double d, double& lon, double& lat) {  // the biggest wobbles in the moon's path
  double L = 218.3164477 + 13.17639648 * d, D = (297.8501921 + 12.19074912 * d) * R, M = (357.5291092 + 0.98560028 * d) * R, m = (134.9633964 + 13.06499295 * d) * R, F = (93.272095 + 13.22935024 * d) * R;
  lon = wrap(L + 6.288774 * sin(m) + 1.274027 * sin(2 * D - m) + 0.658314 * sin(2 * D) + 0.213618 * sin(2 * m) - 0.185116 * sin(M) - 0.114332 * sin(2 * F) + 0.058793 * sin(2 * D - 2 * m) + 0.057066 * sin(2 * D - M - m) + 0.053322 * sin(2 * D + m) + 0.045758 * sin(2 * D - M) - 0.040923 * sin(M - m) - 0.034720 * sin(D) - 0.030383 * sin(M + m) + 0.015327 * sin(2 * D - 2 * F));
  lat = 5.128122 * sin(F) + 0.280602 * sin(m + F) + 0.277693 * sin(m - F) + 0.173237 * sin(2 * D - F) + 0.055413 * sin(2 * D - m + F) + 0.046271 * sin(2 * D - m - F) + 0.032573 * sin(2 * D + F) + 0.017198 * sin(2 * m + F);
}
inline Pos moon(int64_t t, double lat, double lon) { double d = days(t), l, b, ra, dec; moonEcl(d, l, b); toEq(l, b, d, ra, dec); Pos p = look(d, ra, dec, lat, lon); p.alt -= 0.95 * cos(p.alt * R); return p; }  // it's close enough that standing on the surface matters
struct Phase { double lit, age; const char* name; };  // lit 0 to 1; age = degrees round from new moon
inline Phase phase(int64_t t) {
  double d = days(t), l, b; moonEcl(d, l, b); double a = wrap(l - sunLon(d)); static const char* N[] = {"New moon", "Waxing crescent", "First quarter", "Waxing gibbous", "Full moon", "Waning gibbous", "Last quarter", "Waning crescent"};
  int i = a < 6 || a > 354 ? 0 : a < 84 ? 1 : a <= 96 ? 2 : a < 174 ? 3 : a <= 186 ? 4 : a < 264 ? 5 : a <= 276 ? 6 : 7; return {(1 - cos(a * R) * cos(b * R)) / 2, a, N[i]};
}
struct Day { int64_t rise = 0, set = 0; bool up = false; };  // 0 = doesn't happen; up = above the line at the start
// First rise and first set after t0, within span seconds. line = height in degrees that counts as the horizon.
template <class F> Day cross(F alt, int64_t t0, int span, double line) {
  Day o; double a = alt(t0) - line; o.up = a > 0; for (int64_t t = t0 + 600; t <= t0 + span; t += 600) { double b = alt(t) - line; if ((a > 0) != (b > 0)) { int64_t lo = t - 600, hi = t; for (int i = 0; i < 12; i++) { int64_t m = (lo + hi) / 2; if ((alt(m) - line > 0) == (a > 0)) lo = m; else hi = m; } if (b > 0) { if (!o.rise) o.rise = hi; } else if (!o.set) o.set = hi; } a = b; } return o;
}
inline Day sunDay(int64_t t0, double lat, double lon, double line = -0.833) { return cross([&](int64_t t) { return sun(t, lat, lon).alt; }, t0, 86400, line); }
inline Day moonDay(int64_t t0, double lat, double lon) { return cross([&](int64_t t) { return moon(t, lat, lon).alt; }, t0, 86400, -0.833); }
}  // namespace astro
