// Infrared: turns a protocol, address and command into on/off times in microseconds.
#pragma once
#include <stdint.h>
#include <string.h>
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
  } else if (p == "NEC42" || p == "NEC42ext") {
    uint64_t v = p == "NEC42" ? (uint64_t)(a & 0x1FFF) | (uint64_t)(~a & 0x1FFF) << 13 | (uint64_t)(c & 255) << 26 | (uint64_t)(~c & 255) << 34 : (uint64_t)(a & 0x3FFFFFF) | (uint64_t)(c & 0xFFFF) << 26;
    s.t = {9000, 4500}; bits(s, v, 42, 560, 560, 1690); s.t.push_back(560); finish(s, 110000);
  } else if (p == "RCA") {
    s.t = {4000, 4000}; bits(s, (a & 15) | (c & 255) << 4 | (~a & 15) << 12 | (~c & 255) << 16, 24, 500, 1000, 2000); s.t.push_back(500); s.t.push_back(8000); s.repeat = 2;
  } else if (p == "Pioneer") {
    s.khz = 40; s.repeat = 2; s.t = {8500, 4225}; bits(s, (a & 255) | (~a & 255) << 8 | (c & 255) << 16 | (~c & 255) << 24, 32, 500, 500, 1500); s.t.push_back(500); s.t.push_back(26000);
  } else return false;
  return true;
}
struct Btn { const char* key; uint32_t cmd; };
struct Brand { const char *name, *proto; uint32_t addr; uint32_t power, volUp, volDn, mute, chUp, chDn, up, down, left, right, ok, home, back, input; };
static const uint32_t NA = 0xFFFFFFFF;
constexpr uint32_t K1(uint32_t c) { return 1u << 24 | c; }  // Panasonic: some buttons live at another address. Top byte = id, next = genre
static const Brand BRANDS[] = {
    {"Samsung", "Samsung32", 0x07, 0x02, 0x07, 0x0B, 0x0F, 0x12, 0x10, 0x60, 0x61, 0x65, 0x62, 0x68, 0x79, 0x58, 0x01},
    {"LG", "NEC", 0x04, 0x08, 0x02, 0x03, 0x09, 0x00, 0x01, 0x40, 0x41, 0x07, 0x06, 0x44, 0x7C, 0x28, 0x0B},
    {"Sony", "SIRC", 0x01, 21, 18, 19, 20, 16, 17, 116, 117, 52, 51, 101, 96, NA, 37},
    {"Roku / TCL", "NECext", 0xC7EA, 0xE817, 0xF00F, 0xEF10, 0xDF20, NA, NA, 0xE619, 0xCC33, 0xE11E, 0xD22D, 0xD52A, 0xFC03, 0x9966, NA},
    {"Panasonic", "Kaseikyo", 0x200280, 0x3D0, 0x200, 0x210, 0x320, 0x340, 0x350, K1(0xA0), K1(0xB0), K1(0xE0), K1(0xF0), K1(0x90), 0x02090150, 0x03000140, 0x050},
    {"Vizio", "NEC", 0x04, 0x08, 0x02, 0x03, 0x09, 0x00, 0x01, 0x45, 0x46, 0x47, 0x48, 0x44, 0x2D, 0x4A, 0x2F},
    {"Hisense", "NECext", 0xBF00, 0xF20D, 0xBB44, 0xBC43, 0xF10E, 0xB54A, 0xB44B, 0xE916, 0xE817, 0xE619, 0xE718, 0xEA15, 0xDF20, 0xB748, 0xED12},
    {"Toshiba", "NEC", 0x40, 0x12, 0x1A, 0x1E, 0x10, 0x1B, 0x1F, 0x19, 0x1D, NA, NA, 0x21, NA, 0x58, 0x0F},
    {"Philips", "RC6", 0x00, 0x0C, 0x10, 0x11, 0x0D, 0x20, 0x21, 0x58, 0x59, 0x5A, 0x5B, 0x5C, 0x54, 0x0A, 0x38},
    {"Philips older", "RC5", 0x00, 0x0C, 0x10, 0x11, 0x0D, 0x20, 0x21, 0x1C, 0x1D, 0x2C, 0x2B, NA, NA, 0x0F, 0x38},
    {"Insignia", "NECext", 0x0586, 0xF00F, 0xF30C, 0xF20D, 0xF10E, 0xF50A, 0xF40B, NA, NA, NA, NA, 0xE718, NA, 0xE41B, 0xE21D},
};
static const int BRAND_N = sizeof BRANDS / sizeof BRANDS[0];
inline bool builtin(const Brand& b, uint32_t c, Signal& s) { if (c == NA) return false; bool k = b.proto[0] == 'K'; bool ok = encode(b.proto, k ? b.addr | (c >> 24) << 24 | (c >> 16 & 15) : b.addr, k ? c & 0xFFFF : c, s); if (k && c == b.power) s.repeat = 2; return ok; }
// What a button does, from its name. 0 = something else, 20-29 = digits. tools/make_remotes.py has the fuller list.
static const int DIGIT = 20;
inline int func(const char* n) {
  char k[24]; int m = 0; for (; *n && m < 23; n++) { char c = *n >= 'A' && *n <= 'Z' ? *n + 32 : *n; if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' || c == '-') k[m++] = c; } k[m] = 0;
  if (m == 1 && k[0] >= '0' && k[0] <= '9') return DIGIT + k[0] - '0';
  static const struct { const char* n; uint8_t f; } T[] = {{"power", 1}, {"onoff", 1}, {"standby", 1}, {"volup", 2}, {"vol+", 2}, {"volumeup", 2}, {"voldn", 3}, {"voldown", 3}, {"vol-", 3}, {"volumedown", 3}, {"mute", 4}, {"chnext", 5}, {"chup", 5}, {"ch+", 5}, {"channelup", 5}, {"chprev", 6}, {"chdn", 6}, {"chdown", 6}, {"ch-", 6}, {"channeldown", 6}, {"up", 7}, {"down", 8}, {"left", 9}, {"right", 10}, {"ok", 11}, {"enter", 11}, {"select", 11}, {"home", 12}, {"back", 13}, {"return", 13}, {"input", 14}, {"source", 14}, {"menu", 15}, {"on", 16}, {"poweron", 16}, {"off", 17}, {"poweroff", 17}};
  for (auto& t : T) if (!strcmp(t.n, k)) return t.f; return 0;
}
}  // namespace ir
