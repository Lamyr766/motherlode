// Reads pictures from a WiFi camera: one JPEG, or an endless row of them (MJPEG). Nothing is stored whole, so a frame can be any size.
#pragma once
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
namespace mj {
enum { NO_CONNECT = 0, STREAM = 1, SINGLE = 2, NOT_A_PICTURE = -2, NEEDS_HTTPS = -3, NO_ANSWER = -4 };  // or minus the HTTP code
struct Url { std::string host, path, user; int port = 80; bool hasPort = false, hasPath = false, https = false; };
inline Url parse(std::string s) {
  Url u; if (!s.compare(0, 8, "https://")) { u.https = true; s = s.substr(8); u.port = 443; } else if (!s.compare(0, 7, "http://")) s = s.substr(7);
  size_t p = s.find('/'); if (p != std::string::npos) { u.path = s.substr(p); s = s.substr(0, p); u.hasPath = u.path.size() > 1; } else u.path = "/";
  p = s.rfind('@'); if (p != std::string::npos) { u.user = s.substr(0, p); s = s.substr(p + 1); }
  p = s.find(':'); if (p != std::string::npos) { u.port = atoi(s.c_str() + p + 1); u.hasPort = true; s = s.substr(0, p); } u.host = s; return u;
}
inline std::string b64(const std::string& s) { static const char* A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; std::string o; for (size_t i = 0; i < s.size(); i += 3) { uint32_t v = (uint8_t)s[i] << 16 | (i + 1 < s.size() ? (uint8_t)s[i + 1] : 0) << 8 | (i + 2 < s.size() ? (uint8_t)s[i + 2] : 0); o += A[v >> 18]; o += A[v >> 12 & 63]; o += i + 1 < s.size() ? A[v >> 6 & 63] : '='; o += i + 2 < s.size() ? A[v & 63] : '='; } return o; }
// Link needs: bool open(host, port), int get(buf, n) (0 = ended or gave up), void put(text), void shut().
template <class Link> struct Reader {
  Link link; uint8_t b[1400]; int got = 0, pos = 0; bool chunked = false, first = true, ended = false; uint32_t left = 0; int kind = 0;
  // inside one JPEG
  uint8_t pre[3]; int nPre = 0; int st = 0; uint32_t skip = 0; int seg = 0, at = 0; bool done = true, progressive = false; int w = 0, h = 0; uint32_t bytes = 0;
  int raw() { if (pos >= got) { got = link.get(b, sizeof b); pos = 0; if (got <= 0) { got = 0; ended = true; return -1; } } return b[pos++]; }
  int body() {
    if (!chunked) return raw(); if (!left) { int c; if (!first) { raw(); raw(); } first = false; uint32_t n = 0; int k = 0; bool hex = true; while ((c = raw()) >= 0 && c != '\n') { if (hex && isxdigit(c) && k++ < 7) n = n * 16 + (isdigit(c) ? c - '0' : (c | 32) - 'a' + 10); else hex = false; } if (c < 0 || !n) { ended = true; return -1; } left = n; }
    left--; return raw();
  }
  void close() { link.shut(); got = pos = 0; ended = true; done = true; kind = 0; }
  int open(const Url& u) {
    close(); if (u.https) return NEEDS_HTTPS; if (!link.open(u.host.c_str(), u.port)) return NO_CONNECT; ended = false; chunked = false; first = true; left = 0;
    std::string q = "GET " + u.path + " HTTP/1.1\r\nHost: " + u.host + "\r\nUser-Agent: Motherlode\r\nAccept: */*\r\nConnection: close\r\n"; if (u.user.size()) q += "Authorization: Basic " + b64(u.user) + "\r\n"; q += "\r\n"; link.put(q.c_str());
    char l[160]; int code = 0, type = 0;
    for (int n = 0; n < 60; n++) {
      int k = 0, c; while ((c = raw()) >= 0 && c != '\n') if (c != '\r' && k < 159) l[k++] = tolower(c); l[k] = 0; if (c < 0) { close(); return NO_ANSWER; }
      if (!n) { const char* p = strchr(l, ' '); code = p ? atoi(p) : 0; continue; } if (!k) break;
      if (!strncmp(l, "content-type:", 13)) type = strstr(l, "multipart/") ? STREAM : strstr(l, "image/jp") ? SINGLE : 0; if (!strncmp(l, "transfer-encoding:", 18) && strstr(l, "chunked")) chunked = true;
    }
    if (code != 200) { close(); return code > 0 ? -code : NOT_A_PICTURE; } if (!type) { close(); return NOT_A_PICTURE; } return kind = type;
  }
  // Skip ahead to the next picture.
  bool next() {
    int a = 0, m = 0; for (uint32_t n = 0; n < 2000000; n++) { int c = body(); if (c < 0) return false; if (m == 2 && c == 0xFF) { pre[0] = 0xFF; pre[1] = 0xD8; pre[2] = 0xFF; nPre = 3; st = 0; done = false; progressive = false; bytes = 0; return true; } m = a == 0xFF && c == 0xD8 ? 2 : 0; a = c; }
    return false;
  }
  // Hands out this picture's bytes and stops exactly at its end, by following the JPEG's own structure.
  int read(uint8_t* o, int n) {
    int k = 0; while (k < n && !done) {
      int c; if (nPre) { c = pre[3 - nPre]; nPre--; } else c = body(); if (c < 0) { done = true; return k; } o[k++] = c; bytes++;
      switch (st) {
        case 0: st = 1; break;                                             // FF of the start mark
        case 1: st = 2; break;                                             // D8
        case 2: if (c == 0xFF) st = 3; break;                              // looking for a mark
        case 3: if (c == 0xFF) break; if (c == 0xD9) { done = true; break; } if (c == 0x01 || (c >= 0xD0 && c <= 0xD8)) { st = 2; break; } seg = c; st = 4; break;
        case 4: skip = c << 8; st = 5; break;
        case 5: skip |= c; skip = skip > 2 ? skip - 2 : 0; at = 0; st = skip ? 6 : seg == 0xDA ? 7 : 2; break;
        case 6: if (seg >= 0xC0 && seg <= 0xC2) { if (at == 0) { h = w = 0; progressive = seg == 0xC2; } if (at == 1 || at == 2) h = h << 8 | c; if (at == 3 || at == 4) w = w << 8 | c; } at++; if (!--skip) st = seg == 0xDA ? 7 : 2; break;
        case 7: if (c == 0xFF) st = 8; break;                              // picture data
        case 8: if (c == 0 || (c >= 0xD0 && c <= 0xD7)) st = 7; else if (c == 0xD9) done = true; else if (c != 0xFF) { seg = c; st = 4; } break;
      }
    }
    return k;
  }
};
// Where the usual cameras keep their video, for when only an address is typed.
static const char* const TRY_ANY[] = {":81/stream", ":8080/video", ":5002/stream", ":8080/?action=stream", ":4747/video", ":8000/stream.mjpg", ":5000/video_feed", "/stream", "/capture", "/video", "/mjpeg/1"};
static const char* const TRY_PORT[] = {"/video", "/stream", "/?action=stream", "/stream.mjpg", "/video_feed", "/mjpeg", "/shot.jpg", "/capture", "/"};
// Has something moved? Compares a coarse grid of brightness with what it usually looks like.
struct Motion {
  static const int GX = 16, GY = 9; float bg[GX * GY]; int warm = 0, run = 0; void reset() { warm = run = 0; }
  bool see(const uint8_t* g) {
    if (!warm) { for (int i = 0; i < GX * GY; i++) bg[i] = g[i]; warm = 1; return false; }
    float d = 0; for (int i = 0; i < GX * GY; i++) d += g[i] - bg[i]; d /= GX * GY; int hit = 0; float lim = 16; for (int i = 0; i < GX * GY; i++) { if (fabsf(g[i] - bg[i] - d) > lim) hit++; bg[i] += (g[i] - bg[i]) * (warm < 5 ? 0.5f : 0.08f); }
    if (warm < 5) { warm++; return false; } if (hit > GX * GY * 7 / 10) { reset(); return false; }  // the whole picture changed: light switched, or the camera got knocked
    run = hit >= 3 ? run + 1 : 0; return run >= 2;
  }
};
}  // namespace mj
