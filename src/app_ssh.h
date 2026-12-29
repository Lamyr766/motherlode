// SSH terminal and LAN scanner.
#pragma once
enum { S_FORM, S_PASS, S_BUSY, S_TRUST, S_LIVE, S_END };
static volatile int sshState = S_FORM;
static volatile bool sshWant = false, sshTrust = false;
static bool sshStale = false;
static String sshInput, sshUser, sshHost, sshPw, sshMsg, sshPrint;
static int sshPort = 22, sshPick = -1;
static std::vector<String> sshSaved;
static bool sshParse(const String& s) {  // user@host or user@host:port
  int at = s.indexOf('@');
  if (at < 1 || at + 1 >= (int)s.length()) return false;
  sshUser = s.substring(0, at); sshHost = s.substring(at + 1); sshPort = 22;
  int c = sshHost.indexOf(':');
  if (c > 0) { sshPort = sshHost.substring(c + 1).toInt(); sshHost = sshHost.substring(0, c); }
  return sshHost.length() && sshPort > 0 && sshPort < 65536;
}
static void sshRemember(const String& s) {
  for (size_t i = 0; i < sshSaved.size(); i++) if (sshSaved[i] == s) { sshSaved.erase(sshSaved.begin() + i); break; }
  sshSaved.insert(sshSaved.begin(), s);
  if (sshSaved.size() > 5) sshSaved.pop_back();
  String all; for (auto& x : sshSaved) all += x + "\n";
  prefs.putString("sshhosts", all);
}
#ifndef MOTHERLODE_SIM
static StreamBufferHandle_t sshRx = nullptr, sshTx = nullptr;
static String hostKeySlot() { uint32_t h = 2166136261u; String s = sshHost + ":" + String(sshPort); for (char c : s) h = (h ^ (uint8_t)c) * 16777619u; char b[12]; snprintf(b, sizeof b, "k%08lx", (unsigned long)h); return b; }
static void sshRun() {
  String ip = resolveHost(sshHost);
  if (!ip.length()) { sshMsg = "Can't find " + sshHost; return; }
  static bool begun = false;
  if (!begun) { libssh_begin(); begun = true; }
  ssh_session s = ssh_new();
  if (!s) { sshMsg = "Out of memory"; return; }
  long tmo = 10;
  ssh_options_set(s, SSH_OPTIONS_HOST, ip.c_str()); ssh_options_set(s, SSH_OPTIONS_PORT, &sshPort);
  ssh_options_set(s, SSH_OPTIONS_USER, sshUser.c_str()); ssh_options_set(s, SSH_OPTIONS_TIMEOUT, &tmo);
  ssh_channel ch = nullptr;
  do {
    if (ssh_connect(s) != SSH_OK) { sshMsg = String("No connection: ") + ssh_get_error(s); break; }
    ssh_key key = nullptr; unsigned char* hash = nullptr; size_t hl = 0;
    if (ssh_get_server_publickey(s, &key) != SSH_OK) { sshMsg = "No host key"; break; }
    int hr = ssh_get_publickey_hash(key, SSH_PUBLICKEY_HASH_SHA256, &hash, &hl);
    ssh_key_free(key);
    if (hr != 0) { sshMsg = "Bad host key"; break; }
    char* fp = ssh_get_fingerprint_hash(SSH_PUBLICKEY_HASH_SHA256, hash, hl);
    ssh_clean_pubkey_hash(&hash);
    sshPrint = fp ? fp : ""; ssh_string_free_char(fp);
    String slot = hostKeySlot(), known = prefs.getString(slot.c_str(), "");
    if (!sshPrint.length()) { sshMsg = "Bad host key"; break; }
    if (known != sshPrint) {  // new or changed: ask before sending the password
      sshStale = known.length() > 0; sshTrust = false; sshState = S_TRUST;
      while (sshWant && !sshTrust) delay(50);
      if (!sshWant) break;
      sshState = S_BUSY;
      prefs.putString(slot.c_str(), sshPrint);
    }
    if (ssh_userauth_password(s, nullptr, sshPw.c_str()) != SSH_AUTH_SUCCESS) { sshMsg = "Login refused. Check user and password."; break; }
    ch = ssh_channel_new(s);
    if (!ch || ssh_channel_open_session(ch) != SSH_OK || ssh_channel_request_pty_size(ch, "vt100", TC, TR) != SSH_OK || ssh_channel_request_shell(ch) != SSH_OK) { sshMsg = "Couldn't open a shell"; break; }
    sshState = S_LIVE;
    char b[256];
    while (sshWant && ssh_channel_is_open(ch) && !ssh_channel_is_eof(ch)) {
      size_t n = xStreamBufferReceive(sshTx, b, sizeof b, 0);
      if (n && ssh_channel_write(ch, b, n) < 0) break;
      int r = 0;
      if (xStreamBufferSpacesAvailable(sshRx) >= sizeof b) r = ssh_channel_read_nonblocking(ch, b, sizeof b, 0);
      if (r < 0) break;
      if (r) xStreamBufferSend(sshRx, b, r, 0);
      if (!r && !n) delay(10);
    }
    sshMsg = "Disconnected";
  } while (false);
  if (ch) { ssh_channel_close(ch); ssh_channel_free(ch); }
  ssh_disconnect(s); ssh_free(s);
}
static void sshTask(void*) {
  sshRun();
  for (size_t i = 0; i < sshPw.length(); i++) sshPw[i] = 0;
  sshPw = "";
  sshState = S_END; sshBusy = false;
  vTaskDelete(nullptr);
}
static void sshSend(const char* d, size_t n) { if (sshTx) xStreamBufferSend(sshTx, d, n, 0); }
static bool sshLaunch() {
  if (!sshRx) sshRx = xStreamBufferCreate(4096, 1);
  if (!sshTx) sshTx = xStreamBufferCreate(512, 1);
  if (!sshRx || !sshTx) return false;
  xStreamBufferReset(sshRx); xStreamBufferReset(sshTx);
  return xTaskCreatePinnedToCore(sshTask, "ssh", 51200, nullptr, 1, nullptr, 0) == pdPASS;
}
static int sshRead(char* b, int n) { return sshRx ? xStreamBufferReceive(sshRx, b, n, 0) : 0; }
#else
static std::string simSshOut, simSshIn;
static void sshSend(const char* d, size_t n) { simSshOut.append(d, n); }
static bool sshLaunch() { return true; }
static int sshRead(char* b, int n) { n = std::min<int>(n, simSshIn.size()); memcpy(b, simSshIn.data(), n); simSshIn.erase(0, n); return n; }
#endif
static void sshConnect() {
  sshMsg = ""; sshWant = true; sshState = S_BUSY; sshBusy = true;
  termClear(); termOut = sshSend;
  canvasLite(true);  // encryption needs the memory
  if (!sshLaunch()) { sshBusy = false; sshPw = ""; sshMsg = "Out of memory. Restart and try again."; sshState = S_END; }
}
static void sshEnter() {
  sshSaved.clear(); sshPick = -1;
  String all = prefs.getString("sshhosts", "");
  while (all.length()) { int n = all.indexOf('\n'); if (n < 0) break; if (n) sshSaved.push_back(all.substring(0, n)); all = all.substring(n + 1); }
  if (!sshInput.length() && sshSaved.size()) sshInput = sshSaved[0];
  if (!sshBusy) sshState = S_FORM;
  if (wifiSsid.length()) netStart(wifiSsid, wifiPass);
}
static void sshLeave() { sshWant = false; sshPw = ""; if (!sshBusy) sshState = S_FORM; netStop(); }
static void sshTick() {
  char b[512]; int n;
  static int shown = -1;
  if (sshState != shown) { shown = sshState; dirty = true; }
  if (sshState == S_LIVE) {
    while ((n = sshRead(b, sizeof b)) > 0) { for (int i = 0; i < n; i++) termPut(b[i]); dirty = true; if (n < (int)sizeof b) break; }
    termDraw(sshHost.c_str(), "G0 = quit");
    return;
  }
  if (!dirty) return;
  dirty = false;
  header("SSH", GOOD, netUp() ? "online" : wifiSsid.length() ? "connecting" : "no WiFi");
  cv.setTextColor(FG);
  if (sshState == S_FORM) {
    cv.drawString("user@address, then Enter", 6, 22);
    for (size_t i = 0; i < sshSaved.size(); i++) { cv.setTextColor((int)i == sshPick ? ACC : DIM); cv.drawString(sshSaved[i].substring(0, 36), 14, 40 + i * 12); }
    cv.setTextColor(DIM); cv.drawString("Fn+up/down = recent   Fn+esc = back", 6, 106);
    inputBar(sshInput);
  } else if (sshState == S_PASS) {
    cv.drawString(sshInput.substring(0, 38), 6, 22);
    cv.setTextColor(DIM); cv.drawString("Password (never saved), then Enter", 6, 40);
    String stars; for (size_t i = 0; i < sshPw.length(); i++) stars += '*';
    inputBar(stars);
  } else if (sshState == S_BUSY) cv.drawString("Connecting...", 6, 50);
  else if (sshState == S_TRUST) {
    cv.setTextColor(sshStale ? BAD : ACC);
    cv.drawString(sshStale ? "WARNING: this machine's key CHANGED" : "First time on this machine", 6, 22);
    cv.setTextColor(FG);
    std::vector<String> w; wrapInto(w, sshStale ? "Normal if you reinstalled it. If not, someone may be impersonating it." : "Its key fingerprint:", 38);
    int y = 38; for (auto& x : w) { cv.drawString(x, 6, y); y += 10; }
    cv.setTextColor(DIM); cv.drawString(sshPrint.substring(0, 38), 6, y + 4); cv.drawString(sshPrint.substring(38), 6, y + 14);
    footer("y = trust and log in   ` cancel");
  } else {
    cv.setTextColor(ACC); std::vector<String> w; wrapInto(w, fold(sshMsg), 38);
    for (size_t i = 0; i < w.size() && i < 6; i++) cv.drawString(w[i], 6, 30 + i * 11);
    footer("Enter = back to login   ` home");
  }
  push();
}
static void sshKey(const Key& k) {
  if (sshState == S_LIVE) { termKey(k); return; }
  dirty = true;
  if (sshState == S_BUSY) { if (navCode(k) == K_ESC) goHome(); return; }
  if (sshState == S_TRUST) { if (k.ch == 'y') sshTrust = true; else if (navCode(k) == K_ESC) goHome(); return; }
  if (sshState == S_END) { if (navCode(k) == K_ESC) goHome(); else if (k.code == K_ENTER && !sshBusy) { sshState = S_FORM; canvasLite(false); } return; }
  String& f = sshState == S_PASS ? sshPw : sshInput;
  switch (k.code) {
    case K_ESC: if (sshState == S_PASS) { sshPw = ""; sshState = S_FORM; } else goHome(); return;
    case K_BKSP: if (f.length()) f.remove(f.length() - 1); return;
    case K_UP: case K_DOWN:
      if (sshState == S_FORM && sshSaved.size()) { int n = sshSaved.size(); sshPick = sshPick < 0 ? 0 : (sshPick + (k.code == K_DOWN ? 1 : n - 1)) % n; sshInput = sshSaved[sshPick]; }
      return;
    case K_ENTER:
      if (sshState == S_FORM) { sshInput.trim(); if (sshParse(sshInput)) sshState = S_PASS; }
      else if (sshPw.length() && netUp() && !sshBusy) { sshRemember(sshInput); sshConnect(); }
      return;
  }
  if (k.ch && !k.ctrl && f.length() < 64) f += k.ch;
}

// ---------- LAN: what's on my network (finds the Pi when its address changes) ----------
struct LanHost { uint8_t last; uint8_t mac[6]; bool ssh; };
static LanHost lanHosts[80];
static volatile int lanCount = 0, lanAt = 0;
static int lanSel = 0, lanTop = 0;
static uint8_t lanNet[3];
static bool lanWaiting = false;
static const char* lanVendor(const uint8_t* m) {
  static const uint8_t OUI[][3] = {{0xB8, 0x27, 0xEB}, {0xDC, 0xA6, 0x32}, {0xE4, 0x5F, 0x01}, {0x28, 0xCD, 0xC1}, {0xD8, 0x3A, 0xDD}, {0x2C, 0xCF, 0x67}, {0x88, 0xA2, 0x9E}};
  for (auto& p : OUI) if (!memcmp(p, m, 3)) return "Raspberry Pi";
  return m[0] & 2 ? "phone/private" : "";
}
#ifndef MOTHERLODE_SIM
struct ArpAsk { uint8_t base; int n; bool hit[8]; uint8_t mac[8][6]; SemaphoreHandle_t done; };
static void arpLook(void* a) {  // runs inside the network stack's own thread
  ArpAsk* q = (ArpAsk*)a;
  for (int i = 0; i < q->n; i++) {
    ip4_addr_t ip; IP4_ADDR(&ip, lanNet[0], lanNet[1], lanNet[2], q->base + i);
    struct eth_addr* e = nullptr; const ip4_addr_t* r = nullptr;
    q->hit[i] = netif_default && etharp_find_addr(netif_default, &ip, &e, &r) >= 0 && e;
    if (q->hit[i]) memcpy(q->mac[i], e->addr, 6);
  }
  xSemaphoreGive(q->done);
}
static void lanTask(void*) {
  static ArpAsk q;
  if (!q.done) q.done = xSemaphoreCreateBinary();
  uint8_t me = WiFi.localIP()[3];
  for (int base = 1; base < 255 && netUp(); base += 8) {
    lanAt = base;
    int n = std::min(8, 255 - base), fd[8]; bool ssh[8] = {false};
    for (int i = 0; i < n; i++) {
      fd[i] = socket(AF_INET, SOCK_STREAM, 0);
      if (fd[i] < 0) continue;
      fcntl(fd[i], F_SETFL, O_NONBLOCK);
      sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_port = htons(22);
      a.sin_addr.s_addr = htonl((uint32_t)lanNet[0] << 24 | (uint32_t)lanNet[1] << 16 | (uint32_t)lanNet[2] << 8 | (uint32_t)(base + i));
      if (base + i != me) connect(fd[i], (sockaddr*)&a, sizeof a);
    }
    delay(450);
    for (int i = 0; i < n; i++) {
      if (fd[i] < 0) continue;
      fd_set w; FD_ZERO(&w); FD_SET(fd[i], &w); timeval t = {0, 0};
      int err = 1; socklen_t l = sizeof err;
      if (base + i != me && select(fd[i] + 1, nullptr, &w, nullptr, &t) > 0 && !getsockopt(fd[i], SOL_SOCKET, SO_ERROR, &err, &l)) ssh[i] = err == 0;
      close(fd[i]);
    }
    q.base = base; q.n = n;
    if (tcpip_callback(arpLook, &q) == ERR_OK) {
      xSemaphoreTake(q.done, portMAX_DELAY);
      for (int i = 0; i < n; i++) if (q.hit[i] && lanCount < 80) { LanHost& h = lanHosts[lanCount]; h.last = base + i; memcpy(h.mac, q.mac[i], 6); h.ssh = ssh[i]; lanCount = lanCount + 1; }
    }
  }
  lanAt = 0; lanBusy = false;
  vTaskDelete(nullptr);
}
#endif
static void lanScan() {
  if (lanBusy || !netUp()) return;
  IPAddress ip = WiFi.localIP();
  for (int i = 0; i < 3; i++) lanNet[i] = ip[i];
  lanCount = 0; lanSel = lanTop = 0; lanWaiting = false; lanBusy = true;
#ifndef MOTHERLODE_SIM
  if (xTaskCreatePinnedToCore(lanTask, "lan", 5120, nullptr, 1, nullptr, 0) != pdPASS) lanBusy = false;
#else
  lanHosts[0] = {1, {0x10, 1, 2, 3, 4, 5}, false}; lanHosts[1] = {20, {0xDC, 0xA6, 0x32, 1, 2, 3}, true}; lanHosts[2] = {241, {0x3A, 1, 2, 3, 4, 5}, false}; lanCount = 3; lanBusy = false;
#endif
}
static void lanEnter() { lanWaiting = true; if (wifiSsid.length()) netStart(wifiSsid, wifiPass); }
static void lanLeave() { netStop(); }
static void lanTick() {
  static uint32_t last = 0;
  if (lanWaiting && netUp()) lanScan();
  if (!dirty && millis() - last < 300) return;
  dirty = false; last = millis();
  char b[48];
  snprintf(b, sizeof b, lanBusy ? "%d%%" : "%d found", lanBusy ? lanAt * 100 / 255 : lanCount);
  header("My network", 0x05FF, b);
  if (!wifiSsid.length()) { cv.setTextColor(ACC); cv.drawString("Open WiFi and join your network first", 6, 40); }
  else if (lanWaiting) { cv.setTextColor(FG); cv.drawString("Connecting...", 6, 40); }
  body();
  for (int r = 0; r < rowsFor(9, 12) && lanTop + r < lanCount; r++) {
    const LanHost& h = lanHosts[lanTop + r];
    int y = TOP + 2 + r * lineH(12);
    if (lanTop + r == lanSel) cv.fillRect(0, y - 2, W, lineH(12), SEL);
    snprintf(b, sizeof b, "%d.%d.%d.%d", lanNet[0], lanNet[1], lanNet[2], h.last);
    cv.setTextColor(FG); cv.drawString(b, 4, y - up());
    if (h.ssh) { cv.setTextColor(GOOD); cv.drawString("SSH", bigText ? 112 : 104, y - up()); }
    cv.setTextColor(DIM); cv.drawString(h.last == 1 ? "router?" : lanVendor(h.mac), bigText ? 144 : 130, y - up());
  }
  footer("Enter = SSH to it   r rescan   ` back");
  push();
}
static void openSsh();
static void lanKey(const Key& k) {
  dirty = true;
  if (k.ch == 'r') { lanScan(); return; }
  switch (navCode(k)) {
    case K_ESC: goHome(); return;
    case K_UP: lanSel = std::max(0, lanSel - 1); break;
    case K_DOWN: lanSel = std::max(0, std::min(lanCount - 1, lanSel + 1)); break;
    case K_ENTER: {
      if (lanSel >= lanCount || !lanHosts[lanSel].ssh) return;
      String saved = prefs.getString("sshhosts", ""); int at = saved.indexOf('@');
      char b[24]; snprintf(b, sizeof b, "@%d.%d.%d.%d", lanNet[0], lanNet[1], lanNet[2], lanHosts[lanSel].last);
      sshInput = (at > 0 ? saved.substring(0, at) : String("pi")) + b;
      goHome(); openSsh();
      return;
    }
  }
  if (lanSel < lanTop) lanTop = lanSel;
  int last = rowsFor(9, 12) - 1;
  if (lanSel > lanTop + last) lanTop = lanSel - last;
}
