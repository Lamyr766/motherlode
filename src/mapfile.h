// Reads the .mlm maps made by tools/mapmaker.html straight from the SD card, one square at a time. Format notes are in the README.
#pragma once
namespace mlm {
enum { WATER = 1, WET, CONT = 10, CONTX, STREAM, RIVER, POWER, TRAIL, TRACK, ROAD, MAIN, RAIL, CLIFF, DAM, HOUSE = 30, LABEL = 40 };
struct Level { uint32_t cell, cols, rows, index; };
struct Map {
  File f; String path, name; double lat0 = 0, lon0 = 0; float mLat = 1, mLon = 1; int32_t w = 0, h = 0; uint32_t date = 0, size = 0; Level lv[3];
  uint8_t buf[1024]; uint32_t at = 0, end = 0; int got = 0, pos = 0; bool bad = false;
  bool open(const String& p) {
    f = SD.open(p.c_str()); uint8_t b[128]; if (!f || (size = f.size()) < 200 || f.read(b, 128) != 128 || memcmp(b, "MLMAP1\n", 7)) { close(); return false; }
    auto i32 = [&](int o) { int32_t v; memcpy(&v, b + o, 4); return v; }; auto fl = [&](int o) { float v; memcpy(&v, b + o, 4); return v; };
    lat0 = i32(8) / 1e7; lon0 = i32(12) / 1e7; mLat = fl(16); mLon = fl(20); w = i32(24); h = i32(28); b[55] = 0; name = (const char*)b + 32; date = i32(56);
    bool ok = i32(60) == 3 && w > 0 && h > 0 && w <= 200000 && h <= 200000 && mLat > 100000 && mLat < 120000 && mLon > 1000 && mLon < 120000;
    for (int i = 0; i < 3; i++) { memcpy(&lv[i], b + 64 + i * 16, 16); ok = ok && lv[i].cell >= 500 && lv[i].cell <= 32000 && lv[i].cols && lv[i].rows && lv[i].cols <= 400 && lv[i].rows <= 400 && lv[i].index + (lv[i].cols * lv[i].rows + 1) * 4 <= size; }
    for (int i = 0; ok && i < 3; i++) { uint32_t last = 0; ok = f.seek(lv[i].index + lv[i].cols * lv[i].rows * 4) && f.read((uint8_t*)&last, 4) == 4 && last <= size; }  // a half-copied file
    if (!ok) { close(); return false; } path = p; return true;
  }
  void close() { if (f) f.close(); f = File(); path = ""; }
  bool ready() { return path.length() > 0; }
  void toXY(double lat, double lon, float& x, float& y) const { x = (lon - lon0) * mLon; y = (lat - lat0) * mLat; }
  void toLL(float x, float y, double& lat, double& lon) const { lat = lat0 + y / mLat; lon = lon0 + x / mLon; }
  bool inside(float x, float y) const { return x >= 0 && y >= 0 && x < w && y < h; }
  bool more() { return !bad && (pos < got || at < end); }
  uint8_t u8() { if (pos >= got) { int n = std::min<uint32_t>(sizeof buf, end - at); got = n > 0 ? f.read(buf, n) : 0; pos = 0; if (got <= 0) { got = 0; bad = true; return 0; } at += got; } return buf[pos++]; }
  int16_t i16() { uint8_t a = u8(); return (int16_t)(a | u8() << 8); }
  // Calls line(type, x0, y0, x1, y1, first), area(type, start/edge/finish...) and so on for everything in one square. Metres from the map's south-west corner.
  template <class V> bool cell(int l, int c, int r, V& v) {
    const Level& L = lv[l]; uint32_t o[2]; if (c < 0 || r < 0 || c >= (int)L.cols || r >= (int)L.rows) return true;
    if (!f.seek(L.index + (r * L.cols + c) * 4) || f.read((uint8_t*)o, 8) != 8 || o[1] < o[0] || o[1] > size || !f.seek(o[0])) { bad = true; return false; }
    at = o[0]; end = o[1]; got = pos = 0; bad = false; float ox = (float)c * L.cell, oy = (float)r * L.cell;
    while (more()) {
      int t = u8();
      if (t < CONT) { int n = u8(); v.areaBegin(t); while (n-- && !bad) run(ox, oy, [&](float a, float b, float x, float y) { v.edge(a, b, x, y); }, true); if (!bad) v.areaEnd(t); }
      else if (t < HOUSE) run(ox, oy, [&](float a, float b, float x, float y) { v.line(t, a, b, x, y); }, false);
      else { float x = ox + i16(), y = oy + i16(); if (t == LABEL) { int k = u8(), n = u8(); char s[33]; int m = 0; while (n-- && !bad) { char ch = u8(); if (m < 32) s[m++] = ch >= 32 && ch < 127 ? ch : '?'; } s[m] = 0; if (!bad) v.label(k, x, y, s); } else if (!bad) v.spot(t, x, y); }
    }
    return !bad;
  }
  template <class F> void run(float ox, float oy, F seg, bool closed) {
    int n = (uint16_t)i16(); int32_t x = i16(), y = i16(); float fx = ox + x, fy = oy + y, px = fx, py = fy;
    while (--n > 0 && !bad) { int dx = (int8_t)u8(), dy; if (dx == -128) { dx = i16(); dy = i16(); } else dy = (int8_t)u8(); x += dx; y += dy; float qx = ox + x, qy = oy + y; seg(px, py, qx, qy); px = qx; py = qy; }
    if (closed && !bad) seg(px, py, fx, fy);
  }
};
// The nearest road (kind 0) or any road, track or trail (kind 1) to a point, looking outward square by square.
struct Near {
  float x, y, best = 1e9f, bx = 0, by = 0; int kind, type = 0;
  void line(int t, float ax, float ay, float cx, float cy) { if (!(t == ROAD || t == MAIN || (kind && (t == TRAIL || t == TRACK)))) return; float dx = cx - ax, dy = cy - ay, L = dx * dx + dy * dy, u = L > 0 ? ((x - ax) * dx + (y - ay) * dy) / L : 0; u = u < 0 ? 0 : u > 1 ? 1 : u; float qx = ax + u * dx, qy = ay + u * dy, d = sqrtf((qx - x) * (qx - x) + (qy - y) * (qy - y)); if (d < best) { best = d; bx = qx; by = qy; type = t; } }
  void areaBegin(int) {} void areaEnd(int) {} void edge(float, float, float, float) {} void spot(int, float, float) {} void label(int, float, float, const char*) {}
};
inline bool nearest(Map& m, Near& n, int rings) {
  int s = m.lv[0].cell, c = floorf(n.x / s), r = floorf(n.y / s);
  for (int k = 0; k <= rings; k++) {
    if (k && n.best <= (k - 1) * (float)s + std::min(std::min(n.x - c * s, (c + 1) * s - n.x), std::min(n.y - r * s, (r + 1) * s - n.y))) break;  // nothing further out can be closer
    for (int j = -k; j <= k; j++) for (int i = -k; i <= k; i++) if (std::max(abs(i), abs(j)) == k) m.cell(0, c + i, r + j, n);
  }
  return n.best < 1e9f;
}
}  // namespace mlm
