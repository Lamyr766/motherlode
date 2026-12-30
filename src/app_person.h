// Person detector: people moving disturb the WiFi signal between your router and the Cardputer.
// It senses MOVEMENT. It can't count people, identify them, or see someone sitting still.
#pragma once
static const int NSUB = 52, WIN = 40, HIST = 116;
static portMUX_TYPE csiMux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t csiQ[16][NSUB];
static volatile uint32_t csiHead = 0;
static uint32_t csiTail = 0;
static uint8_t apMac[6];

// Called from the WiFi task with raw I/Q pairs for each subcarrier. Keep it short.
static void csiFrame(const int8_t* d, int len) {
  if (len < 128) return;
  float a[NSUB], sum = 0;
  for (int i = 0; i < NSUB; i++) {
    int s = i < 26 ? i + 1 : i + 12;  // subcarriers 1..26 and 38..63 carry signal
    if (s == 1) s = 2;                // the first word can be invalid on this chip
    a[i] = sqrtf((float)d[2 * s] * d[2 * s] + (float)d[2 * s + 1] * d[2 * s + 1]);
    sum += a[i];
  }
  if (sum < NSUB) return;  // empty frame
  portENTER_CRITICAL(&csiMux);
  uint8_t* o = csiQ[csiHead % 16];
  // divide by the average so the radio's automatic gain doesn't look like movement
  for (int i = 0; i < NSUB; i++) o[i] = (uint8_t)std::min(255.0f, a[i] / sum * NSUB * 64);
  csiHead = csiHead + 1;
  portEXIT_CRITICAL(&csiMux);
}
#ifndef MOTHERLODE_SIM
static esp_ping_handle_t pingH = nullptr;
static void csiCb(void*, wifi_csi_info_t* i) { if (i && i->buf && !memcmp(i->mac, apMac, 6)) csiFrame(i->buf, i->len); }
static bool csiStart() {
  uint8_t* b = WiFi.BSSID();
  if (!b) return false;
  memcpy(apMac, b, 6);
  wifi_csi_config_t c = {};
  c.lltf_en = true;
  if (esp_wifi_set_csi_rx_cb(csiCb, nullptr) != ESP_OK || esp_wifi_set_csi_config(&c) != ESP_OK || esp_wifi_set_csi(true) != ESP_OK) return false;
  // ping the router so it keeps sending us packets to measure
  esp_ping_config_t p = ESP_PING_DEFAULT_CONFIG();
  IPAddress gw = WiFi.gatewayIP();
  IP_ADDR4(&p.target_addr, gw[0], gw[1], gw[2], gw[3]);
  p.count = ESP_PING_COUNT_INFINITE; p.interval_ms = 40; p.timeout_ms = 300; p.data_size = 16;
  esp_ping_callbacks_t cb = {};
  return esp_ping_new_session(&p, &cb, &pingH) == ESP_OK && esp_ping_start(pingH) == ESP_OK;
}
static void csiStop() {
  esp_wifi_set_csi(false);
  if (pingH) { esp_ping_stop(pingH); esp_ping_delete_session(pingH); pingH = nullptr; }
}
#else
static bool csiStart() { return true; }
static void csiStop() {}
#endif

enum { P_NOWIFI, P_CONNECT, P_FAIL, P_STEP, P_CAL, P_RUN };
static int pState = P_NOWIFI, pSens = 5, pN = 0, pHits = 0;
static uint8_t pWin[WIN][NSUB];
static uint32_t pFrames = 0, pAt = 0, pLastFrame = 0, pLastMove = 0, pDrawn = 0;
static float pMetric = 0, pMean = 0, pSpread = 0, pHist[HIST];
static double pS1 = 0, pS2 = 0;
static bool pMoved = false, pSeen = false, pBeep = false;
static float pThr() { return pMean + std::max(pMean * 0.6f, pSpread * 5) * (1.6f - 0.12f * pSens); }
static void pGo(int s) { pState = s; pAt = millis(); dirty = true; }
static void personCal() { pN = 0; pS1 = pS2 = 0; pMoved = pSeen = false; pHits = 0; std::fill(pHist, pHist + HIST, 0.0f); pGo(P_STEP); }
static void personEnter() {
  pSens = constrain(prefs.getInt("psens", 5), 1, 9);
  pBeep = prefs.getBool("pbeep", false);
  pFrames = 0; csiTail = csiHead;
  M5Cardputer.Speaker.begin();
  if (!wifiSsid.length()) { pGo(P_NOWIFI); return; }
  netStart(wifiSsid, wifiPass);
  pGo(P_CONNECT);
}
static void personLeave() { if (pState >= P_STEP) csiStop(); netStop(); }
static void personMetric() {
  float tot = 0;
  for (int i = 0; i < NSUB; i++) {
    float m = 0, v = 0;
    for (int w = 0; w < WIN; w++) m += pWin[w][i];
    m /= WIN;
    if (m < 8) continue;
    for (int w = 0; w < WIN; w++) v += (pWin[w][i] - m) * (pWin[w][i] - m);
    tot += sqrtf(v / WIN) / m;
  }
  pMetric += (tot / NSUB * 100 - pMetric) * 0.4f;  // % wobble, lightly smoothed
  if (pState == P_CAL && millis() - pAt > 3000) { pN++; pS1 += pMetric; pS2 += (double)pMetric * pMetric; }
  if (pState != P_RUN) return;
  memmove(pHist, pHist + 1, sizeof(float) * (HIST - 1));
  pHist[HIST - 1] = pMetric;
  pHits = pMetric > pThr() ? pHits + 1 : 0;
  if (pHits >= 2) {
    if (!pMoved && pBeep) M5Cardputer.Speaker.tone(2200, 90);
    pMoved = pSeen = true; pLastMove = millis();
  } else if (pMoved && millis() - pLastMove > 2000) pMoved = false;
  if (!pMoved && !pHits) pMean += (pMetric - pMean) * 0.002f;  // follow slow drift
}
static void personTick() {
  while (csiTail != csiHead) {
    portENTER_CRITICAL(&csiMux);
    if (csiHead - csiTail > 16) csiTail = csiHead - 16;
    memcpy(pWin[pFrames % WIN], csiQ[csiTail % 16], NSUB);
    portEXIT_CRITICAL(&csiMux);
    csiTail++; pFrames++; pLastFrame = millis();
    if (pFrames >= (uint32_t)WIN && pFrames % 5 == 0) personMetric();
  }
  uint32_t el = millis() - pAt;
  if (pState == P_CONNECT) {
    if (netUp()) { if (csiStart()) { pLastFrame = millis(); personCal(); }
      else { csiStop(); pGo(P_FAIL); } }
    else if (el > 15000) pGo(P_FAIL);
  } else if (pState == P_STEP && el > 5000) pGo(P_CAL);
  else if (pState == P_CAL && el > 10000) {
    if (pN < 10) personCal();
    else { pMean = pS1 / pN; pSpread = sqrt(std::max(0.0, pS2 / pN - (double)pMean * pMean)); pGo(P_RUN); }
  }
  if (!dirty && millis() - pDrawn < 100) return;
  dirty = false; pDrawn = millis();
  header("Person: movement", 0xFB56, "Tab radar");
  char b[48];
  bool stale = pState >= P_STEP && millis() - pLastFrame > 2000;
  if (pState < P_RUN || stale) {
    const char *t = "", *s = "";
    if (pState == P_NOWIFI) { t = "No WiFi saved"; s = "Open WiFi, pick your network first"; }
    else if (pState == P_FAIL) { t = "No connection"; s = "Enter = retry"; }
    else if (pState == P_CONNECT) { t = "Connecting..."; s = wifiSsid.c_str(); }
    else if (stale) { t = "Signal lost"; s = "Move closer to the router"; }
    else if (pState == P_STEP) { t = "Set it down"; s = "Step away and stay still"; }
    else { t = "Learning..."; snprintf(b, sizeof b, "Nobody move: %d s", (int)(10 - std::min<uint32_t>(10000, el) / 1000)); s = b; }
    cv.setTextDatum(middle_center);
    cv.setFont(&fonts::Font4); cv.setTextColor(ACC); cv.drawString(t, W / 2, 54);
    cv.setFont(&fonts::Font0); cv.setTextColor(FG); cv.drawString(s, W / 2, 82);
    cv.setTextDatum(top_left);
    footer("Tab radar   ` back");
    push();
    return;
  }
  uint16_t col = pMoved ? BAD : GOOD;
  cv.fillRoundRect(4, 18, 232, 38, 6, pMoved ? BAD : PANEL);
  cv.setTextDatum(middle_center);
  cv.setFont(&fonts::Font4); cv.setTextColor(pMoved ? FG : GOOD);
  cv.drawString(pMoved ? "MOVEMENT!" : "All quiet", W / 2, 38);
  cv.setTextDatum(top_left); cv.setFont(&fonts::Font0);
  float top = pThr() * 2.2f;
  int y0 = 112, h = 50;
  for (int i = 0; i < HIST; i++) {
    int v = std::min((float)h, pHist[i] / top * h);
    cv.fillRect(4 + i * 2, y0 - v, 2, v, pHist[i] > pThr() ? BAD : (uint16_t)0x3C8B);
  }
  cv.drawFastHLine(4, y0 - (int)(h / 2.2f), 232, ACC);
  cv.setTextColor(col);
  if (pMoved) snprintf(b, sizeof b, "now");
  else if (!pSeen) snprintf(b, sizeof b, "nothing yet");
  else { uint32_t s = (millis() - pLastMove) / 1000; snprintf(b, sizeof b, "last moved %lum%02lus ago", (unsigned long)(s / 60), (unsigned long)(s % 60)); }
  cv.drawString(b, 4, 115);
  snprintf(b, sizeof b, ";/. sens %d  b beep %s  Enter relearn", pSens, pBeep ? "on" : "off");
  footer(b);
  push();
}
static void personKey(const Key& k) {
  dirty = true;
  if (k.ch == 'b') { pBeep = !pBeep; prefs.putBool("pbeep", pBeep); return; }
  switch (navCode(k)) {
    case K_ESC: goHome(); return;
    case K_UP: pSens = std::min(9, pSens + 1); prefs.putInt("psens", pSens); return;
    case K_DOWN: pSens = std::max(1, pSens - 1); prefs.putInt("psens", pSens); return;
    case K_ENTER:
      if (pState == P_FAIL) { netStart(wifiSsid, wifiPass); pGo(P_CONNECT); }
      else if (pState == P_RUN) personCal();
      return;
  }
}
