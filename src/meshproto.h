// Meshtastic over-the-air format: default "LongFast" channel, public key "AQ==".
#pragma once
#include <mbedtls/aes.h>
#include <stdint.h>
#include <string.h>
#include <string>
namespace mt {
static const uint8_t KEY[16] = {0xd4, 0xf1, 0xbb, 0x3a, 0x20, 0x29, 0x07, 0x59, 0xf0, 0xbc, 0xff, 0xab, 0xcf, 0x4e, 0x69, 0x01};
static const uint32_t ALL = 0xFFFFFFFF;
static const int HDR = 16, MAXLEN = 255, MAXTEXT = 200;
enum { PORT_TEXT = 1, PORT_NODEINFO = 4 };
struct Packet {
  uint32_t to = 0, from = 0, id = 0, port = 0;
  uint8_t hopLimit = 0, hopStart = 0;
  bool wantResponse = false;
  std::string payload;
};
inline uint8_t channelHash() {
  uint8_t h = 0;
  for (const char* p = "LongFast"; *p; p++) h ^= (uint8_t)*p;
  for (uint8_t k : KEY) h ^= k;
  return h;
}
inline void put32(uint8_t* b, uint32_t v) { for (int i = 0; i < 4; i++) b[i] = v >> (8 * i); }
inline uint32_t get32(const uint8_t* b) { return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24; }
inline void crypt(uint32_t from, uint32_t id, const uint8_t* in, uint8_t* out, size_t n) {
  uint8_t nonce[16] = {0}, block[16];
  size_t off = 0;
  put32(nonce, id);
  put32(nonce + 8, from);
  mbedtls_aes_context c;
  mbedtls_aes_init(&c);
  mbedtls_aes_setkey_enc(&c, KEY, 128);
  mbedtls_aes_crypt_ctr(&c, n, &off, nonce, block, in, out);
  mbedtls_aes_free(&c);
}
inline void varint(std::string& s, uint64_t v) { while (v > 127) { s += (char)(v | 128); v >>= 7; } s += (char)v; }
inline void field(std::string& s, int n, const std::string& v) { varint(s, n << 3 | 2); varint(s, v.size()); s += v; }
inline void field(std::string& s, int n, uint64_t v) { varint(s, n << 3); varint(s, v); }

struct Reader {  // minimal, bounds-checked protobuf reader
  const uint8_t *p, *e;
  bool ok = true;
  int num = 0, type = 0;
  uint64_t val = 0;
  std::string bytes;
  Reader(const uint8_t* b, size_t n) : p(b), e(b + n) {}
  uint64_t vi() {
    uint64_t v = 0;
    for (int s = 0; s < 64; s += 7) { if (p >= e) break; uint8_t c = *p++; v |= (uint64_t)(c & 127) << s; if (!(c & 128)) return v; }
    ok = false;
    return 0;
  }
  bool next() {
    if (!ok || p >= e) return false;
    uint64_t t = vi();
    num = t >> 3; type = t & 7;
    if (!ok || !num) return ok = false;
    if (type == 0) val = vi();
    else if (type == 2) { uint64_t n = vi(); if (!ok || n > (uint64_t)(e - p)) return ok = false; bytes.assign((const char*)p, n); p += n; }
    else if (type == 5 || type == 1) { int n = type == 5 ? 4 : 8; if (e - p < n) return ok = false; p += n; }
    else ok = false;
    return ok;
  }
};
inline size_t encode(const Packet& k, uint8_t* out) {  // returns 0 if it doesn't fit
  std::string d;
  field(d, 1, k.port);
  field(d, 2, k.payload);
  if (k.wantResponse) field(d, 3, 1);
  if (d.size() + HDR > (size_t)MAXLEN) return 0;
  put32(out, k.to); put32(out + 4, k.from); put32(out + 8, k.id);
  out[12] = (k.hopLimit & 7) | (k.hopStart & 7) << 5;
  out[13] = channelHash();
  out[14] = 0;                 // next hop: none
  out[15] = k.from & 0xFF;     // relayed by: us
  crypt(k.from, k.id, (const uint8_t*)d.data(), out + HDR, d.size());
  return d.size() + HDR;
}
inline bool decode(const uint8_t* in, size_t n, Packet& k) {
  if (n <= (size_t)HDR || n > (size_t)MAXLEN || in[13] != channelHash()) return false;
  k = Packet();
  k.to = get32(in); k.from = get32(in + 4); k.id = get32(in + 8);
  k.hopLimit = in[12] & 7; k.hopStart = in[12] >> 5;
  uint8_t d[MAXLEN];
  crypt(k.from, k.id, in + HDR, d, n - HDR);
  Reader r(d, n - HDR);
  while (r.next()) {
    if (r.num == 1 && r.type == 0) k.port = r.val;
    if (r.num == 2 && r.type == 2) k.payload = r.bytes;
    if (r.num == 3 && r.type == 0) k.wantResponse = r.val;
  }
  return r.ok && k.port;
}
inline std::string user(uint32_t id, const std::string& longName, const std::string& shortName) {
  char b[12];
  snprintf(b, sizeof b, "!%08lx", (unsigned long)id);
  std::string s;
  field(s, 1, std::string(b)); field(s, 2, longName); field(s, 3, shortName);
  field(s, 5, 255);  // hardware: private / DIY
  field(s, 7, 1);    // role: client that doesn't relay
  return s;
}
inline std::string longName(const std::string& u) {
  Reader r((const uint8_t*)u.data(), u.size());
  while (r.next()) if (r.num == 2 && r.type == 2) return r.bytes;
  return "";
}
}  // namespace mt
