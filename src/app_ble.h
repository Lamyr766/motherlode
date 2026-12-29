// Bluetooth keyboard: type on the Cardputer, it appears on the Pi, PC or phone. Plus a Bluetooth scanner.
#pragma once
static bool bleOn = false; static volatile bool bleLinked = false;
// key position -> USB key code (US layout)
static uint8_t hidCode(char c) {
  if (c >= 'a' && c <= 'z') return c - 'a' + 4;
  if (c >= '1' && c <= '9') return c - '1' + 30;
  switch (c) { case '0': return 39; case ' ': return 44; case '-': return 45; case '=': return 46; case '[': return 47; case ']': return 48; case '\\': return 49; case ';': return 51; case '\'': return 52; case '`': return 53; case ',': return 54; case '.': return 55; case '/': return 56; }
  return 0;
}
static void hidReport(const std::vector<Point2D_t>& keys, uint8_t r[8]) {
  memset(r, 0, 8); bool fn = false; int n = 2;
  for (auto& p : keys) { if (p.y == 2 && p.x == 0) fn = true; if (p.y == 2 && p.x == 1) r[0] |= 2; if (p.y == 3 && p.x == 0) r[0] |= 1; if (p.y == 3 && p.x == 1) r[0] |= 8; if (p.y == 3 && p.x == 2) r[0] |= 4; }  // shift ctrl opt=Win/Cmd alt
  for (auto& p : keys) {
    if ((p.y == 2 && p.x <= 1) || (p.y == 3 && p.x <= 2) || n >= 8) continue;
    char c = M5Cardputer.Keyboard.getKeyValue(p).value_first; uint8_t h;
    if (p.y == 0 && p.x == 13) h = fn ? 76 : 42; else if (p.y == 1 && p.x == 0) h = 43; else if (p.y == 2 && p.x == 13) h = 40;
    else if (fn && c == '`') h = 41; else if (fn && c == ';') h = 82; else if (fn && c == '.') h = 81; else if (fn && c == ',') h = 80; else if (fn && c == '/') h = 79;
    else if (fn && c >= '1' && c <= '9') h = c - '1' + 58; else if (fn && c == '0') h = 67; else if (fn && c == '-') h = 68; else if (fn && c == '=') h = 69; else h = hidCode(c);
    if (h) r[n++] = h;
  }
}
struct BleDev { String name, addr; int rssi; };
static std::vector<BleDev> bleDevs; static uint8_t hidLast[8];
#ifndef MOTHERLODE_SIM
// Without this, the core gives the Bluetooth memory away at boot and starting Bluetooth crashes.
extern "C" bool btInUse() { return true; }
static NimBLECharacteristic* hidIn = nullptr;
struct BleCb : NimBLEServerCallbacks { void onConnect(NimBLEServer*, NimBLEConnInfo& i) override { NimBLEDevice::startSecurity(i.getConnHandle()); } void onAuthenticationComplete(NimBLEConnInfo& i) override { bleLinked = i.isEncrypted(); } void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override { bleLinked = false; NimBLEDevice::startAdvertising(); } };
static BleCb bleCb;
static const uint8_t HID_MAP[] = {0x05, 1, 0x09, 6, 0xA1, 1, 0x85, 1, 0x05, 7, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0, 0x25, 1, 0x75, 1, 0x95, 8, 0x81, 2, 0x95, 1, 0x75, 8, 0x81, 1, 0x95, 6, 0x75, 8, 0x15, 0, 0x25, 0x65, 0x05, 7, 0x19, 0, 0x29, 0x65, 0x81, 0, 0xC0};
static void bleKbStart() {
  NimBLEDevice::init("Motherlode"); NimBLEDevice::setSecurityAuth(true, false, true);
  NimBLEServer* s = NimBLEDevice::createServer(); s->setCallbacks(&bleCb, false);
  NimBLEHIDDevice* h = new NimBLEHIDDevice(s); h->setManufacturer("Motherlode"); h->setPnp(2, 0xE502, 0xA111, 0x0210); h->setHidInfo(0, 1); h->setReportMap((uint8_t*)HID_MAP, sizeof HID_MAP);
  hidIn = h->getInputReport(1); h->startServices(); h->setBatteryLevel(constrain((int)M5Cardputer.Power.getBatteryLevel(), 0, 100));
  NimBLEAdvertising* a = NimBLEDevice::getAdvertising(); a->setAppearance(0x03C1); a->addServiceUUID(h->getHidService()->getUUID()); a->setName("Motherlode"); a->start(); bleOn = true;
}
static void bleSend(const uint8_t* r) { if (hidIn && bleLinked) { hidIn->setValue(r, 8); hidIn->notify(); } }
static void bleScanStart() { NimBLEDevice::init(""); bleOn = true; NimBLEScan* s = NimBLEDevice::getScan(); s->setActiveScan(true); s->setMaxResults(60); s->start(5000, false); }
static bool bleScanDone() { NimBLEScan* s = NimBLEDevice::getScan(); if (s->isScanning()) return false; NimBLEScanResults r = s->getResults(); bleDevs.clear(); for (int i = 0; i < r.getCount(); i++) { const NimBLEAdvertisedDevice* d = r.getDevice(i); bleDevs.push_back({fold(String(d->getName().c_str())), String(d->getAddress().toString().c_str()), d->getRSSI()}); } s->clearResults(); return true; }
static void bleStop() { if (!bleOn) return; hidIn = nullptr; bleLinked = false; NimBLEDevice::deinit(true); bleOn = false; }
#else
static void bleKbStart() { bleOn = true; } static uint8_t simHid[8]; static void bleSend(const uint8_t* r) { memcpy(simHid, r, 8); } static void bleScanStart() { bleOn = true; } static bool bleScanDone() { bleDevs = {{"", "aa:bb:cc:dd:ee:ff", -80}, {"JBL Flip", "11:22:33:44:55:66", -50}}; return true; } static void bleStop() { bleOn = bleLinked = false; }
#endif
static void bleRoom() { if (radioOn) muStop(); netStop(); canvasLite(true); }  // Bluetooth and WiFi don't both fit
static bool kbWait = false;
static void kbEnter() { bleRoom(); kbWait = true; memset(hidLast, 0, 8); }
static void kbLeave() { uint8_t z[8] = {0}; bleSend(z); bleStop(); }
static void kbTick() {
  if (kbWait && !netInUse() && !netOff) { kbWait = false; bleKbStart(); dirty = true; }
  static bool was = false; if (was != bleLinked) { was = bleLinked; dirty = true; }
  if (!dirty) return;
  dirty = false; header("BT keyboard", 0x5E1F, "G0 = home"); cv.setTextDatum(middle_center); cv.setFont(&fonts::Font4); cv.setTextColor(bleLinked ? GOOD : ACC); cv.drawString(bleLinked ? "Connected" : "Waiting...", W / 2, 46);
  cv.setFont(&fonts::Font0); cv.setTextColor(FG); cv.drawString(bleLinked ? "Everything you type goes to it" : "Pair with \"Motherlode\"", W / 2, 74); cv.setTextColor(DIM); cv.drawString("Fn+ arrows, esc, F1-F12   opt = Win", W / 2, 96); cv.setTextDatum(top_left); push();
}
static void kbRaw(const std::vector<Point2D_t>& keys) { uint8_t r[8]; hidReport(keys, r); if (memcmp(r, hidLast, 8)) { memcpy(hidLast, r, 8); bleSend(r); } }
static void kbKey(const Key&) {}
static int bsState = 0, bsTop = 0;
static void bsEnter() { bleRoom(); bsState = 0; bsTop = 0; bleDevs.clear(); }
static void bsLeave() { bleStop(); }
static void bsTick() {
  if (bsState == 0 && !netInUse() && !netOff) { bleScanStart(); bsState = 1; dirty = true; }
  else if (bsState == 1 && bleScanDone()) { std::sort(bleDevs.begin(), bleDevs.end(), [](const BleDev& a, const BleDev& b) { return a.rssi > b.rssi; }); bsState = 2; dirty = true; }
  if (!dirty) return;
  dirty = false; char b[24]; snprintf(b, sizeof b, bsState < 2 ? "scanning..." : "%d found", (int)bleDevs.size()); header("Bluetooth scan", 0x5E1F, b);
  body();
  for (int r = 0; r < rowsFor(9, 12) && bsTop + r < (int)bleDevs.size(); r++) { const BleDev& d = bleDevs[bsTop + r]; int y = TOP + 2 + r * lineH(12) - up(); cv.setTextColor(d.name.length() ? FG : DIM); cv.drawString(d.name.length() ? d.name.substring(0, 30) : d.addr, 4, y); snprintf(b, sizeof b, "%d", d.rssi); cv.setTextDatum(top_right); cv.setTextColor(d.rssi > -65 ? GOOD : DIM); cv.drawString(b, W - 4, y); cv.setTextDatum(top_left); }
  footer("r rescan   ;/. scroll   ` back"); push();
}
static void bsKey(const Key& k) { dirty = true; int n = navCode(k); if (n == K_ESC) goHome(); else if (n == K_UP) bsTop = std::max(0, bsTop - 1); else if (n == K_DOWN) bsTop = std::max(0, std::min((int)bleDevs.size() - rowsFor(9, 12), bsTop + 1)); else if (k.ch == 'r' && bsState == 2) bsState = 0; }
