// Reads remotes.mlr, thousands of remotes in one file, made by tools/make_remotes.py. Nothing is loaded whole: it's read off the SD card as needed.
#pragma once
namespace irp {
struct Entry { uint32_t at = 0, rec = 0; uint8_t n = 0, cat = 0; char brand[25] = "", model[40] = ""; };
struct Cat { char name[25]; uint32_t from, to, table, brands; };
struct Pack {
  File f; uint32_t size = 0, date = 0, remotes = 0, idx = 0, idxEnd = 0; int cats = 0; uint8_t b[512]; int got = 0, pos = 0; uint32_t at = 0; bool bad = false;
  bool open(const char* p) {
    f = SD.open(p); uint8_t h[32]; if (!f || (size = f.size()) < 100 || f.read(h, 32) != 32 || memcmp(h, "MLIR1\n", 6)) { close(); return false; }
    uint32_t v[6]; memcpy(v, h + 8, 24); date = v[0]; remotes = v[1]; idx = v[2]; idxEnd = v[3]; cats = v[4];
    if (v[5] != size || v[4] > 32 || idx > idxEnd || idxEnd > size) { close(); return false; } return true;  // the size check catches a half-finished copy
  }
  void close() { if (f) f.close(); f = File(); size = 0; }
  bool ready() const { return size > 0; }
  void go(uint32_t p) { bad = p >= size || !f.seek(p); at = p; got = pos = 0; }
  uint32_t where() const { return at - got + pos; }
  uint8_t u8() { if (pos >= got) { got = bad ? 0 : f.read(b, sizeof b); pos = 0; if (got <= 0) { got = 0; bad = true; return 0; } at += got; } return b[pos++]; }
  uint16_t u16() { uint16_t a = u8(); return a | u8() << 8; } uint32_t u32() { uint32_t a = u16(); return a | (uint32_t)u16() << 16; }
  void str(char* s, int room) { int n = u8(), m = 0; while (n-- && !bad) { char c = u8(); if (m < room - 1) s[m++] = c >= 32 && c < 127 ? c : '?'; } s[m] = 0; }
  bool cat(int i, Cat& c) { if (i < 0 || i >= cats) return false; go(32 + i * 40); for (int k = 0; k < 24; k++) c.name[k] = u8(); c.name[24] = 0; c.from = u32(); c.to = u32(); c.table = u32(); c.brands = u32(); return !bad && c.brands < 5000; }
  bool next(Entry& e) { e.at = where(); e.rec = u32(); e.n = u8(); e.cat = u8(); str(e.brand, sizeof e.brand); str(e.model, sizeof e.model); return !bad; }
  bool entry(uint32_t p, Entry& e) { if (p < idx || p >= idxEnd) return false; go(p); return next(e); }
  void skip(int n) { while (n > 0 && !bad) { int k = std::min(n, got - pos); if (k > 0) { pos += k; n -= k; } else { u8(); n--; } } }
  // One button's name; leaves the reader just after its signal. sig = where the signal starts.
  bool button(uint8_t& func, char* name, int room, uint32_t& sig) { func = u8(); str(name, room); sig = where(); if (u8()) skip(8); else { u8(); int n = u16(), l = u8(); skip(l * 2 + (n + 1) / 2); } return !bad; }
  bool signal(uint32_t p, ir::Signal& s) {
    static const char* P[] = {"", "NEC", "NECext", "Samsung32", "SIRC", "SIRC15", "SIRC20", "RC5", "RC5X", "RC6", "Kaseikyo", "RCA", "Pioneer", "NEC42", "NEC42ext"};
    go(p); int k = u8(); if (bad || k > 14) return false; if (k) { uint32_t a = u32(), c = u32(); return !bad && ir::encode(P[k], a, c, s); }
    s = ir::Signal(); s.khz = u8(); int n = u16(), l = u8(); if (n > 1200 || l > 16 || !l || s.khz < 20 || s.khz > 60) return false; uint32_t lv[16]; for (int i = 0; i < l; i++) lv[i] = u16() * 4;
    s.t.reserve(n + 1); for (int i = 0; i < n && !bad; i += 2) { uint8_t x = u8(); int a = x & 15, c = x >> 4; if (a >= l || (i + 1 < n && c >= l)) return false; s.t.push_back(lv[a]); if (i + 1 < n) s.t.push_back(lv[c]); }
    if (s.t.size() % 2) s.t.push_back(20000); return !bad && s.t.size() > 1;
  }
};
}  // namespace irp
