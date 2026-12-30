// Breadcrumbs: where you've walked, thinned to fit in memory, and how to walk back along it. No hardware in here.
#pragma once
#include <math.h>
#include <vector>
namespace trail {
struct P { int32_t la, lo; };  // degrees x 1e7
static const int MOST = 700;
inline float dist(const P& a, const P& b) { float k = cosf(a.la * 1.745329e-9f), x = (b.lo - a.lo) * 0.0111320f * k, y = (b.la - a.la) * 0.0111132f; return sqrtf(x * x + y * y); }
inline float bearing(const P& a, const P& b) { float k = cosf(a.la * 1.745329e-9f), d = atan2f((b.lo - a.lo) * k, (float)(b.la - a.la)) * 57.29578f; return d < 0 ? d + 360 : d; }
struct Trail {
  std::vector<P> p; float gap = 10;
  bool add(const P& q) {  // true if it was kept
    if (p.size() && dist(p.back(), q) < gap) return false;
    p.push_back(q);
    if ((int)p.size() >= MOST) { size_t n = 1; for (size_t i = 2; i + 1 < p.size(); i += 2) p[n++] = p[i]; p[n++] = p.back(); p.resize(n); gap *= 2; }  // thin it out: the shape stays, the detail halves
    return true;
  }
};
struct Back { int at = -1; float off = 0, left = 0; P go = {0, 0}; bool arrived = false, astray = false; };
// off = metres from the trail, left = metres to go, go = the point to head for now.
inline Back back(const std::vector<P>& p, const P& me, float gap) {
  Back b; int n = p.size(); if (!n) return b;
  auto near = [&](int i, P& q) {  // closest point on the piece from i to i+1
    const P &a = p[i], &c = p[std::min(i + 1, n - 1)]; float k = cosf(a.la * 1.745329e-9f), ax = (c.lo - a.lo) * k, ay = c.la - a.la, mx = (me.lo - a.lo) * k, my = me.la - a.la, L = ax * ax + ay * ay, u = L > 0 ? (mx * ax + my * ay) / L : 0;
    u = u < 0 ? 0 : u > 1 ? 1 : u; q = {a.la + (int32_t)lroundf(u * (c.la - a.la)), a.lo + (int32_t)lroundf(u * (c.lo - a.lo))}; return dist(me, q);
  };
  float best = 1e12f; P q; for (int i = 0; i < std::max(1, n - 1); i++) best = std::min(best, near(i, q));
  float slack = std::max(20.0f, gap);  // where the trail loops near itself, take the earliest pass: it's the shorter way home
  int i = 0; while (i < n - 1 && near(i, q) > best + slack) i++;
  b.off = near(i, q); b.at = i; b.left = dist(q, p[i]); for (int j = i; j > 0; j--) b.left += dist(p[j], p[j - 1]);
  b.astray = b.off > 40; b.go = b.astray ? q : p[i];
  if (!b.astray) { int j = i; while (j > 0 && dist(me, p[j]) < std::max(20.0f, gap)) j--; b.go = p[j]; }
  b.arrived = dist(me, p[0]) < 20; return b;
}
}  // namespace trail
