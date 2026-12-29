// Infrared: turns a protocol, address and command into on/off times in microseconds.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>
namespace ir {
struct Signal { uint32_t khz = 38; int repeat = 1; std::vector<uint32_t> t; };  // starts ON, then alternates; ends with a gap
struct Bi {  // half-bit builder for RC5/RC6
  std::vector<uint32_t>& t; bool on = false, any = false;
  explicit Bi(std::vector<uint32_t>& v) : t(v) {}
  void add(bool level, uint32_t us) { if (!any) { if (!level) return; any = true; on = true; t.push_back(us); return; } if (level == on) t.back() += us; else { t.push_back(us); on = level; } }
};
inline void bits(Signal& s, uint64_t v, int n, uint32_t mark, uint32_t zero, uint32_t one) { for (int i = 0; i < n; i++) { s.t.push_back(mark); s.t.push_back(v >> i & 1 ? one : zero); } }
inline void finish(Signal& s, uint32_t total) {  // pad to the full frame time
  if (s.t.size() % 2 == 0) s.t.pop_back();
  uint32_t sum = 0; for (auto x : s.t) sum += x;
  s.t.push_back(total > sum + 10000 ? total - sum : 10000);
}
inline bool encode(const std::string& p, uint32_t a, uint32_t c, Signal& s) {
  static bool toggle = false;
  s = Signal();
  if (p == "NEC" || p == "NECext") {
    s.t = {9000, 4500};
    uint32_t v = p == "NEC" ? (a & 255) | (~a & 255) << 8 | (c & 255) << 16 | (~c & 255) << 24 : (a & 0xFFFF) | (c & 0xFFFF) << 16;
    bits(s, v, 32, 560, 560, 1690); s.t.push_back(560); finish(s, 110000);
  } else if (p == "Samsung32") {
    s.t = {4500, 4500}; bits(s, (a & 255) | (a & 255) << 8 | (c & 255) << 16 | (~c & 255) << 24, 32, 550, 550, 1650);
    s.t.push_back(550); finish(s, 108000); s.repeat = 2;
  } else if (p == "SIRC" || p == "SIRC15" || p == "SIRC20") {
    int n = p == "SIRC" ? 5 : p == "SIRC15" ? 8 : 13;
    uint32_t v = (c & 127) | a << 7;
    s.khz = 40; s.repeat = 3; s.t = {2400, 600};
    for (int i = 0; i < 7 + n; i++) { s.t.push_back(v >> i & 1 ? 1200 : 600); s.t.push_back(600); }
    finish(s, 45000);
  } else if (p == "RC5" || p == "RC5X") {
    toggle = !toggle; s.khz = 36; Bi b(s.t);
    uint32_t v = 1 << 13 | (c & 64 ? 0 : 1) << 12 | toggle << 11 | (a & 31) << 6 | (c & 63);
    for (int i = 13; i >= 0; i--) { bool one = v >> i & 1; b.add(!one, 889); b.add(one, 889); }
    finish(s, 114000);
  } else if (p == "RC6") {
    toggle = !toggle; s.khz = 36; Bi b(s.t); b.add(true, 2666); b.add(false, 889);
    auto put = [&](bool one, uint32_t h) { b.add(one, h); b.add(!one, h); };
    put(true, 444); for (int i = 0; i < 3; i++) put(false, 444);
    put(toggle, 889);
    uint32_t v = (a & 255) << 8 | (c & 255);
    for (int i = 15; i >= 0; i--) put(v >> i & 1, 444);
    finish(s, 107000);
  } else if (p == "Kaseikyo") {
    uint32_t id = a >> 24 & 3, ven = a >> 8 & 0xFFFF, g1 = a >> 4 & 15, g2 = a & 15;
    uint8_t par = ven ^ ven >> 8; par = (par ^ par >> 4) & 15;
    uint8_t d[6] = {(uint8_t)ven, (uint8_t)(ven >> 8), (uint8_t)(par | g1 << 4), (uint8_t)(g2 | (c & 15) << 4), (uint8_t)(id << 6 | (c >> 4 & 63)), 0};
    d[5] = d[2] ^ d[3] ^ d[4];
    s.khz = 37; s.t = {3360, 1665}; for (uint8_t x : d) bits(s, x, 8, 420, 420, 1270);
    s.t.push_back(420); finish(s, 130000);
  } else return false;
  return true;
}
struct Btn { const char* key; uint32_t cmd; };
struct Brand { const char *name, *proto; uint32_t addr; uint32_t power, volUp, volDn, mute, chUp, chDn, up, down, left, right, ok, home, back, input; };
static const uint32_t NA = 0xFFFFFFFF;
static const Brand BRANDS[] = {
    {"Samsung", "Samsung32", 0x07, 0x02, 0x07, 0x0B, 0x0F, 0x12, 0x10, 0x60, 0x61, 0x65, 0x62, 0x68, 0x79, 0x58, 0x01},
    {"LG", "NEC", 0x04, 0x08, 0x02, 0x03, 0x09, 0x00, 0x01, 0x40, 0x41, 0x07, 0x06, 0x44, 0x7C, 0x28, 0x0B},
    {"Sony", "SIRC", 0x01, 21, 18, 19, 20, 16, 17, 116, 117, 52, 51, 101, 96, NA, 37},
    {"Roku / TCL", "NECext", 0xC7EA, 0xE817, 0xF00F, 0xEF10, 0xDF20, NA, NA, 0xE619, 0xCC33, 0xE11E, 0xD22D, 0xD52A, 0xFC03, 0x9966, NA},
};
}  // namespace ir
