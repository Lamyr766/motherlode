// One-time codes (RFC 4226 and 6238), and the password lock the accounts are stored under.
#pragma once
#include <mbedtls/gcm.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>
#include <string>
#include <vector>
namespace otp {
struct Acct { std::string name; std::vector<uint8_t> key; int digits = 6, period = 30, algo = 1; };  // algo 1, 256, 512
inline bool b32(const std::string& s, std::vector<uint8_t>& out) { out.clear(); uint32_t acc = 0; int bits = 0; for (char c : s) { if (c == ' ' || c == '-' || c == '=') continue; c = toupper(c); int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= '2' && c <= '7' ? c - '2' + 26 : -1; if (v < 0) return false; acc = acc << 5 | v; bits += 5; if (bits >= 8) { bits -= 8; out.push_back(acc >> bits); } } return out.size() >= 8 && out.size() <= 128; }
inline uint32_t code(const Acct& a, uint64_t counter) {
  uint8_t m[8], h[64]; for (int i = 7; i >= 0; i--) { m[i] = counter; counter >>= 8; } const mbedtls_md_info_t* md = mbedtls_md_info_from_type(a.algo == 512 ? MBEDTLS_MD_SHA512 : a.algo == 256 ? MBEDTLS_MD_SHA256 : MBEDTLS_MD_SHA1); if (mbedtls_md_hmac(md, a.key.data(), a.key.size(), m, 8, h)) return 0;
  int o = h[mbedtls_md_get_size(md) - 1] & 15; uint32_t v = (h[o] & 0x7Fu) << 24 | h[o + 1] << 16 | h[o + 2] << 8 | h[o + 3]; uint32_t p = 1; for (int i = 0; i < a.digits; i++) p *= 10; return v % p;
}
inline std::string pct(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); i++) if (s[i] == '%' && i + 2 < s.size() && isxdigit((uint8_t)s[i + 1]) && isxdigit((uint8_t)s[i + 2])) { o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; } else o += s[i] == '+' ? ' ' : s[i]; return o; }
inline bool uri(const std::string& u, Acct& a) {  // otpauth://totp/Name?secret=...
  if (u.compare(0, 15, "otpauth://totp/")) return false; size_t q = u.find('?'); if (q == std::string::npos) return false; a = Acct(); a.name = pct(u.substr(15, q - 15)); std::string issuer; bool ok = false; size_t p = q + 1; while (p < u.size()) { size_t e = u.find('&', p); if (e == std::string::npos) e = u.size(); std::string kv = u.substr(p, e - p); size_t eq = kv.find('='); if (eq != std::string::npos) { std::string k = kv.substr(0, eq), v = pct(kv.substr(eq + 1)); if (k == "secret") ok = b32(v, a.key); if (k == "issuer") issuer = v; if (k == "digits") a.digits = atoi(v.c_str()); if (k == "period") a.period = atoi(v.c_str()); if (k == "algorithm") a.algo = v == "SHA512" ? 512 : v == "SHA256" ? 256 : 1; } p = e + 1; }
  if (issuer.size() && a.name.compare(0, issuer.size(), issuer)) a.name = issuer + ": " + a.name; for (char& c : a.name) if (c == '\t' || c == '\n') c = ' '; return ok && a.digits >= 6 && a.digits <= 8 && a.period >= 10 && a.period <= 300;
}
inline std::string hex(const uint8_t* d, size_t n) { static const char H[] = "0123456789abcdef"; std::string s; for (size_t i = 0; i < n; i++) { s += H[d[i] >> 4]; s += H[d[i] & 15]; } return s; }
inline std::vector<uint8_t> unhex(const std::string& s) { std::vector<uint8_t> v; for (size_t i = 0; i + 1 < s.size(); i += 2) v.push_back(strtol(s.substr(i, 2).c_str(), nullptr, 16)); return v; }
inline bool derive(const std::string& pass, const uint8_t* salt, uint8_t key[32]) { mbedtls_md_context_t c; mbedtls_md_init(&c); bool ok = !mbedtls_md_setup(&c, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1) && !mbedtls_pkcs5_pbkdf2_hmac(&c, (const uint8_t*)pass.data(), pass.size(), salt, 16, 20000, 32, key); mbedtls_md_free(&c); return ok; }
// Stored as salt 16, nonce 12, tag 16, then the locked text.
inline std::string lock(const uint8_t key[32], const uint8_t salt[16], const uint8_t nonce[12], const std::string& plain) { std::vector<uint8_t> o(44 + plain.size()); memcpy(&o[0], salt, 16); memcpy(&o[16], nonce, 12); mbedtls_gcm_context g; mbedtls_gcm_init(&g); bool ok = !mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, key, 256) && !mbedtls_gcm_crypt_and_tag(&g, MBEDTLS_GCM_ENCRYPT, plain.size(), nonce, 12, nullptr, 0, (const uint8_t*)plain.data(), o.data() + 44, 16, &o[28]); mbedtls_gcm_free(&g); return ok ? hex(o.data(), o.size()) : ""; }
inline bool unlock(const uint8_t key[32], const std::vector<uint8_t>& b, std::string& plain) { if (b.size() < 44) return false; plain.assign(b.size() - 44, 0); mbedtls_gcm_context g; mbedtls_gcm_init(&g); bool ok = !mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, key, 256) && !mbedtls_gcm_auth_decrypt(&g, plain.size(), &b[16], 12, nullptr, 0, &b[28], 16, b.data() + 44, (uint8_t*)&plain[0]); mbedtls_gcm_free(&g); if (!ok) plain.clear(); return ok; }
}  // namespace otp
