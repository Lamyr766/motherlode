// Calculator that understands feet, inches, fractions and metric. Everything with a unit is held in inches.
#pragma once
#include <math.h>
#include <string>
namespace calc {
struct Val { double v = 0; int dim = 0; };  // dim: 0 number, 1 length, 2 area, 3 volume
struct Parser {
  const char* p = ""; Val ans; std::string err;
  void sp() { while (*p == ' ') p++; }
  bool dig(char c) { return c >= '0' && c <= '9'; }
  Val fail(const char* e) { if (err.empty()) err = e; return Val(); }
  bool frac(double& f) {  // "3/8" right here
    const char* q = p; double a = 0, b = 0;
    if (!dig(*q)) return false;
    while (dig(*q)) a = a * 10 + *q++ - '0';
    if (*q++ != '/' || !dig(*q)) return false;
    while (dig(*q)) b = b * 10 + *q++ - '0';
    if (!b || *q == '.') return false;
    f = a / b; p = q;
    return true;
  }
  double num() {  // 12  12.5  3 1/2  3/4"
    double f; const char* s = p;
    if (frac(f)) { if (*p == '"') return f; p = s; }
    char* e; double v = 0;
    std::string t; while (dig(*p) || *p == '.') t += *p++;
    v = strtod(t.c_str(), &e);
    if (*e) { fail("bad number"); return 0; }
    s = p; bool gap = *p == ' '; sp();
    if (gap && frac(f)) return v + f;
    p = s;
    return v;
  }
  bool word(const char* w) { size_t n = strlen(w); if (strncmp(p, w, n) || isalpha((unsigned char)p[n])) return false; p += n; return true; }
  Val value() {
    Val r; r.v = num(); sp();
    if (*p == '\'' || word("ft")) {
      if (*p == '\'') p++;
      r.v *= 12; r.dim = 1; const char* s = p; sp();
      if (dig(*p) || *p == '.') { double in = num(); const char* t = p; sp(); if (*p == '"') p++; else if (!word("in")) p = t; r.v += in; } else p = s;
    } else if (*p == '"') { p++; r.dim = 1; }
    else if (word("in")) r.dim = 1;
    else if (word("mm")) { r.v /= 25.4; r.dim = 1; }
    else if (word("cm")) { r.v /= 2.54; r.dim = 1; }
    else if (word("m")) { r.v /= 0.0254; r.dim = 1; }
    else if (word("yd")) { r.v *= 36; r.dim = 1; }
    return r;
  }
  int depth = 0;
  Val factor() {
    sp();
    if (++depth > 40) return fail("too deep");
    Val r;
    if (*p == '-') { p++; r = factor(); r.v = -r.v; }
    else if (*p == '(') { p++; r = expr(); sp(); if (*p != ')') r = fail("missing )"); else p++; }
    else if (word("ans")) r = ans;
    else if (word("sqrt")) { r = factor(); if (r.v < 0 || r.dim % 2) r = fail("can't sqrt that"); else { r.v = sqrt(r.v); r.dim /= 2; } }
    else if (dig(*p) || *p == '.') r = value();
    else r = fail("?");
    depth--;
    return r;
  }
  Val term() {
    Val a = factor();
    for (sp(); err.empty() && (*p == '*' || *p == 'x' || *p == '/'); sp()) {
      char o = *p++; Val b = factor();
      if (o == '/') { if (b.v == 0) return fail("divide by zero"); a.v /= b.v; a.dim -= b.dim; } else { a.v *= b.v; a.dim += b.dim; }
    }
    return a;
  }
  Val expr() {
    Val a = term();
    for (sp(); err.empty() && (*p == '+' || *p == '-'); sp()) {
      char o = *p++; Val b = term();
      if (a.dim != b.dim) return fail("mixing units");
      a.v += o == '+' ? b.v : -b.v;
    }
    return a;
  }
};
inline std::string fmt(const char* f, double v) { char b[48]; snprintf(b, sizeof b, f, v); return b; }
inline std::string feet(double in) {  // nearest 1/16
  long s = lround(fabs(in) * 16), ft = s / 192, w = s % 192 / 16, n = s % 16, d = 16;
  while (n && n % 2 == 0) { n /= 2; d /= 2; }
  char b[48], *q = b; int left = sizeof b, k;
  k = snprintf(q, left, "%s%s", fabs(fabs(in) * 16 - s) > 1e-6 ? "~" : "", in < 0 && s ? "-" : ""); q += k; left -= k;
  if (ft) { k = snprintf(q, left, "%ld' ", ft); q += k; left -= k; }
  if (n && w) snprintf(q, left, "%ld %ld/%ld\"", w, n, d);
  else if (n) snprintf(q, left, "%ld/%ld\"", n, d);
  else snprintf(q, left, "%ld\"", w);
  return b;
}
// line 1 = main answer, line 2 = other units
inline bool run(const char* s, Val& ans, std::string& l1, std::string& l2) {
  Parser k; k.p = s; k.ans = ans;
  Val r = k.expr(); k.sp();
  if (k.err.empty() && *k.p) k.err = "?";
  if (k.err.empty() && !std::isfinite(r.v)) k.err = "too big";
  if (k.err.empty() && r.dim == 1 && fabs(r.v) > 1e8) k.err = "too big";
  l2 = "";
  if (!k.err.empty()) { l1 = k.err; return false; }
  ans = r;
  if (r.dim == 1) { l1 = feet(r.v); l2 = fmt("%.4g in  ", r.v) + (fabs(r.v) < 39.37 ? fmt("%.1f mm", r.v * 25.4) : fmt("%.3f m", r.v * 0.0254)); }
  else if (r.dim == 2) { l1 = fmt("%.4g sq ft", r.v / 144); l2 = fmt("%.4g m2", r.v * 0.00064516); }
  else if (r.dim == 3) { l1 = fmt("%.4g cu yd", r.v / 46656); l2 = fmt("%.4g cu ft  ", r.v / 1728) + fmt("%.4g m3", r.v * 1.6387064e-5); }
  else if (r.dim) { l1 = "units don't work out"; return false; }
  else l1 = fmt("%.10g", r.v);
  return true;
}
}  // namespace calc
