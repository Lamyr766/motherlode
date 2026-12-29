// Text helpers: the small font is plain ASCII, so French accents get folded (e-acute -> e).
#pragma once
#include <Arduino.h>
#include <vector>
static String fold(const String& in) {
  static const char L1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";  // U+00C0..U+00FF
  String o;
  for (size_t i = 0; i < in.length();) {
    uint8_t c = in[i];
    if (c < 0x80) { if (c >= 32 || c == '\n') o += (char)c; i++; continue; }
    int n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    if (n == 1 || i + n > in.length()) { i++; continue; }
    uint32_t u = c & (0xFF >> (n + 1));
    for (int k = 1; k < n; k++) u = u << 6 | ((uint8_t)in[i + k] & 0x3F);
    i += n;
    if (u >= 0xC0 && u <= 0xFF) o += L1[u - 0xC0];
    else if (u == 0x2018 || u == 0x2019) o += '\'';
    else if (u == 0x201C || u == 0x201D || u == 0xAB || u == 0xBB) o += '"';
    else if (u == 0x2013 || u == 0x2014) o += '-';
    else if (u == 0x2026) o += "...";
    else if (u == 0x153) o += "oe";
    else if (u == 0xA0 || u == 0x202F) o += ' ';
    else if (u >= 0x2600 && (u < 0x3000 || u >= 0xFE00)) {}  // emoji: skip
    else o += '?';
  }
  return o;
}
static void wrapInto(std::vector<String>& out, const String& s, int width) {
  String line;
  int start = 0, len = s.length();
  while (start < len) {
    int nl = s.indexOf('\n', start);
    int limit = nl < 0 ? len : nl;
    if (limit - start <= width) { out.push_back(s.substring(start, limit)); start = limit + (nl >= 0); continue; }
    int cut = start + width;
    while (cut > start && s[cut] != ' ') cut--;
    if (cut == start) { out.push_back(s.substring(start, start + width)); start += width; }
    else { out.push_back(s.substring(start, cut)); start = cut + 1; }
  }
}
