// Cave survey maths: shots (distance, bearing, slope) between numbered stations. No hardware in here.
#pragma once
#include <math.h>
#include <algorithm>
#include <vector>
namespace cave {
// metres, compass degrees, degrees (+ up). Shot i ends at station i+1. If tie is set, that end is really station tie-1:
// the passage came back to a place already surveyed, and i+1 is just another name for it.
struct Shot { int from; float dist, bearing, slope; int tie; };
struct Pt { float x, y, z; };  // metres east, north, up from the entrance
struct Loop { int shot; float len, off; Pt gap; int suspect, other; const char* why; };  // off = how far apart the two ends came out
inline float norm(float d) { d = fmodf(d, 360); return d < 0 ? d + 360 : d; }
inline Pt vec(const Shot& k, float declination) {
  float r = 0.0174533f, h = k.dist * cosf(k.slope * r), b = (k.bearing + declination) * r;
  return {h * sinf(b), h * cosf(b), k.dist * sinf(k.slope * r)};
}
inline float size(const Pt& p) { return sqrtf(p.x * p.x + p.y * p.y + p.z * p.z); }
inline int real(const std::vector<Shot>& s, int st) { while (st > 0 && s[st - 1].tie) st = s[st - 1].tie - 1; return st; }  // the station's own number
inline std::vector<Pt> chain(const std::vector<Shot>& s, const std::vector<Pt>& v) {
  std::vector<Pt> p{{0, 0, 0}};
  for (size_t i = 0; i < s.size(); i++) { Pt a = p[real(s, s[i].from)]; p.push_back({a.x + v[i].x, a.y + v[i].y, a.z + v[i].z}); }
  return p;
}
// Which shots make up the loop closed by shot k: +1 walked forwards, -1 backwards, 0 not part of it.
inline std::vector<signed char> ring(const std::vector<Shot>& s, int k) {
  std::vector<signed char> r(s.size(), 0);
  for (int a = real(s, s[k].from); a > 0; a = real(s, s[a - 1].from)) r[a - 1]++;
  for (int a = real(s, k + 1); a > 0; a = real(s, s[a - 1].from)) r[a - 1]--;
  r[k] = 1;
  return r;
}
// Positions, with the error of every loop spread over its shots, longer shots taking more (least squares).
inline std::vector<Pt> solve(const std::vector<Shot>& s, float declination, std::vector<Loop>* loops = nullptr) {
  std::vector<Pt> v; std::vector<int> t;
  for (size_t i = 0; i < s.size(); i++) { v.push_back(vec(s[i], declination)); if (s[i].tie) t.push_back(i); }
  auto p = chain(s, v); int n = t.size();
  if (loops) loops->clear();
  if (!n) return p;
  std::vector<std::vector<signed char>> R; std::vector<std::vector<double>> m(n, std::vector<double>(n + 3));
  for (int k = 0; k < n; k++) {
    R.push_back(ring(s, t[k])); Pt a = p[t[k] + 1], b = p[real(s, t[k] + 1)], g = {a.x - b.x, a.y - b.y, a.z - b.z};
    m[k][n] = -g.x; m[k][n + 1] = -g.y; m[k][n + 2] = -g.z;
    if (loops) {
      Loop l = {t[k], 0, size(g), g, -1, -1, ""}; for (size_t i = 0; i < s.size(); i++) if (R[k][i]) l.len += s[i].dist;
      // one slip of the kind people make: would undoing it close the loop?
      if (l.off > 0.05f * l.len) { float lim = std::min(0.3f * l.off, std::max(0.02f * l.len, 0.3f)), best = lim, second = lim;
        for (size_t i = 0; i < s.size(); i++) if (R[k][i]) for (int w = 0; w < 5; w++) {
          Shot x = s[i]; static const char* W[] = {"bearing backwards?", "up and down swapped?", "feet, not metres?", "metres, not feet?", "distance: decimal point?"};
          if (w == 0) x.bearing += 180; if (w == 1) { if (fabsf(x.slope) < 1) continue; x.slope = -x.slope; } if (w == 2) x.dist *= 0.3048f; if (w == 3) x.dist /= 0.3048f; if (w == 4) x.dist /= 10;
          Pt q = vec(x, declination); float f = R[k][i], o = size({g.x + f * (q.x - v[i].x), g.y + f * (q.y - v[i].y), g.z + f * (q.z - v[i].z)});
          if (o < best) { if (l.suspect >= 0 && l.suspect != (int)i) { second = best; l.other = l.suspect; } best = o; l.suspect = i; l.why = W[w]; } else if (o < second && (int)i != l.suspect) { second = o; l.other = i; }
        }
      }
      loops->push_back(l);
    }
  }
  for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) for (size_t i = 0; i < s.size(); i++) m[a][b] += (double)R[a][i] * R[b][i] * s[i].dist;
  for (int c = 0; c < n; c++) {  // always solvable: each loop has a closing shot that no other loop uses
    int top = c; for (int r = c + 1; r < n; r++) if (fabs(m[r][c]) > fabs(m[top][c])) top = r;
    std::swap(m[c], m[top]); if (fabs(m[c][c]) < 1e-9) return p;
    for (int r = 0; r < n; r++) if (r != c) { double f = m[r][c] / m[c][c]; if (f != 0) for (int k = c; k < n + 3; k++) m[r][k] -= f * m[c][k]; }
  }
  for (int k = 0; k < n; k++) for (size_t i = 0; i < s.size(); i++) if (R[k][i]) { double w = R[k][i] * s[i].dist / m[k][k]; v[i].x += w * m[k][n]; v[i].y += w * m[k][n + 1]; v[i].z += w * m[k][n + 2]; }
  p = chain(s, v);
  for (int k : t) p[k + 1] = p[real(s, k + 1)];
  return p;
}
// Each step from here to the entrance; .from = the station you reach. Shortest over all surveyed passage, or back along the shots as they were made.
inline std::vector<Shot> wayOut(const std::vector<Shot>& s, int station, bool shortest = true) {
  std::vector<Shot> o; int n = s.size() + 1; if (station <= 0 || station >= n) return o;
  station = real(s, station);
  std::vector<float> d(n, 1e9f); std::vector<int> next(n, -1); std::vector<bool> done(n, false); d[0] = 0;
  while (shortest) {  // Dijkstra from the entrance
    int a = -1; for (int i = 0; i < n; i++) if (!done[i] && d[i] < 1e9f && (a < 0 || d[i] < d[a])) a = i;
    if (a < 0) break; done[a] = true;
    for (int i = 0; i < n - 1; i++) { int f = real(s, s[i].from), e = real(s, i + 1), b = f == a ? e : e == a ? f : -1; if (b >= 0 && d[a] + s[i].dist < d[b]) { d[b] = d[a] + s[i].dist; next[b] = i; } }
  }
  for (int left = n; station > 0 && left--;) {
    int i = shortest ? next[station] : station - 1; if (i < 0) break; const Shot& k = s[i]; int f = real(s, k.from), e = real(s, i + 1);
    if (e == station) { o.push_back({f, k.dist, norm(k.bearing + 180), -k.slope, 0}); station = f; } else { o.push_back({e, k.dist, norm(k.bearing), k.slope, 0}); station = e; }
  }
  return o;
}
}  // namespace cave
