// Mesh chat: public LongFast channel, compatible with Meshtastic. Needs the Cap LoRa-1262.
#pragma once
#include "meshproto.h"
static const int LORA_CS = 5, LORA_IRQ = 4, LORA_RST = 3, LORA_BUSY = 6;
SX1262 radio = new Module(LORA_CS, LORA_IRQ, LORA_RST, LORA_BUSY);
static volatile bool radioFlag = false;
static void IRAM_ATTR radioIsr() { radioFlag = true; }

struct Msg { uint32_t from, id; String text; bool mine; uint8_t state; float snr; };  // state: 0 queued 1 sent 2 heard relayed 3 failed
static std::vector<Msg> msgs;
static std::vector<std::pair<uint32_t, String>> nodes;
static std::vector<std::pair<uint32_t, uint32_t>> seen;
struct Out { uint32_t id; std::vector<uint8_t> data; int tries; };
static std::vector<Out> outbox;
enum { M_OFF, M_REGION, M_ASK, M_NOCAP, M_ERR, M_ON };
static int meshState = M_OFF, meshErr = 0, meshUnread = 0, meshBack = 0;
static bool meshSending = false, meshOpen = false;
static uint32_t meshId = 0, meshTxAt = 0, meshNext = 0, meshInfoAt = 0;
static String meshName, meshDraft, meshNote;

static String nodeName(uint32_t id) {
  for (auto& n : nodes) if (n.first == id) return n.second;
  char b[8]; snprintf(b, sizeof b, "!%04x", (unsigned)(id & 0xFFFF));
  return b;
}
static uint32_t meshQueue(uint32_t to, uint32_t port, const std::string& payload, bool wantResp = false) {
  mt::Packet p;
  p.to = to; p.from = meshId; p.id = esp_random() | 1; p.port = port;
  p.hopLimit = p.hopStart = 3; p.payload = payload; p.wantResponse = wantResp;
  uint8_t buf[mt::MAXLEN];
  size_t n = mt::encode(p, buf);
  if (!n || outbox.size() >= 8) return 0;
  outbox.push_back({p.id, std::vector<uint8_t>(buf, buf + n), 0});
  return p.id;
}
static void meshAnnounce() {
  meshInfoAt = millis();
  meshQueue(mt::ALL, mt::PORT_NODEINFO, mt::user(meshId, std::string(meshName.c_str()), std::string((meshName.startsWith("Motherlode ") ? meshName.substring(11) : meshName.substring(0, 4)).c_str())));
}
static void meshAdd(const Msg& m) {
  msgs.push_back(m);
  if (msgs.size() > 60) msgs.erase(msgs.begin());
  dirty = true;
}
// Europe allows this band only 10% of the time. Keep an hour's worth of what we've sent.
static std::vector<std::pair<uint32_t, uint32_t>> airLog;
static bool airOk(uint32_t ms) {
  if (region < 0 || REGIONS[region].dutyPct >= 100) return true;
  while (!airLog.empty() && millis() - airLog[0].first > 3600000UL) airLog.erase(airLog.begin());
  uint32_t used = 0; for (auto& a : airLog) used += a.second;
  if (used + ms > 36000UL * REGIONS[region].dutyPct) return false;
  airLog.push_back({millis(), ms});
  return true;
}
static void meshSetState(uint32_t id, uint8_t st) {
  for (auto& m : msgs) if (m.mine && m.id == id && m.state != 2) { m.state = st; dirty = true; }
}
static void meshStart() {
  if (!M5.In_I2C.scanID(0x43)) { meshState = M_NOCAP; return; }
  // the cap's antenna switch hangs off an I/O expander: P0 = output, driven, high
  M5.In_I2C.writeRegister8(0x43, 0x03, 0x01, 400000);
  M5.In_I2C.writeRegister8(0x43, 0x07, 0x00, 400000);
  M5.In_I2C.writeRegister8(0x43, 0x05, 0x01, 400000);
  meshErr = radio.begin(regionMhz(region), 250, 11, 5, 0x2B, 22, 16, 1.8);
  if (meshErr == RADIOLIB_ERR_NONE) meshErr = radio.setDio2AsRfSwitch(true);
  if (meshErr == RADIOLIB_ERR_NONE) meshErr = radio.setCurrentLimit(140);
  if (meshErr == RADIOLIB_ERR_NONE) meshErr = radio.setRxBoostedGainMode(true);
  if (meshErr != RADIOLIB_ERR_NONE) { meshState = M_ERR; return; }
  radio.setPacketReceivedAction(radioIsr);
  radioFlag = false;
  meshErr = radio.startReceive();
  meshState = meshErr == RADIOLIB_ERR_NONE ? M_ON : M_ERR;
  if (meshState == M_ON) meshAnnounce();
}
static void meshHandle(const uint8_t* b, size_t n, float snr) {
  mt::Packet p;
  if (!mt::decode(b, n, p)) return;
  if (p.from == meshId) { meshSetState(p.id, 2); return; }  // someone repeated our message
  for (auto& s : seen) if (s.first == p.from && s.second == p.id) return;
  seen.push_back({p.from, p.id});
  if (seen.size() > 64) seen.erase(seen.begin());
  if (p.to != mt::ALL && p.to != meshId) return;
  if (p.port == mt::PORT_TEXT) {
    meshAdd({p.from, p.id, fold(String(p.payload.c_str())), false, 0, snr});
    if (!meshOpen) meshUnread++;
  } else if (p.port == mt::PORT_NODEINFO) {
    String nm = fold(String(mt::longName(p.payload).c_str())).substring(0, 12);
    if (nm.length()) {
      bool found = false;
      for (auto& x : nodes) if (x.first == p.from) { x.second = nm; found = true; }
      if (!found) { if (nodes.size() >= 80) nodes.erase(nodes.begin()); nodes.push_back({p.from, nm}); }
      dirty = true;
    }
    if (p.wantResponse && millis() - meshInfoAt > 300000) meshAnnounce();
  }
}
// Runs all the time once started, so messages still arrive while another app is open.
static void meshService() {
  if (meshState != M_ON) return;
  if (radioFlag) {
    radioFlag = false;
    if (meshSending) { radio.finishTransmit(); meshSending = false; meshSetState(outbox[0].id, 1); outbox.erase(outbox.begin()); meshNext = millis() + 500; }
    else {
      uint8_t b[256];
      size_t n = radio.getPacketLength();
      if (n > 0 && n <= 255 && radio.readData(b, n) == RADIOLIB_ERR_NONE) meshHandle(b, n, radio.getSNR());
    }
    radio.startReceive();
  }
  if (meshSending && millis() - meshTxAt > 6000) {  // radio never reported back
    radio.finishTransmit(); meshSending = false;
    meshSetState(outbox[0].id, 3); outbox.erase(outbox.begin());
    radio.startReceive();
  }
  if (!meshSending && !outbox.empty() && (int32_t)(millis() - meshNext) >= 0) {
    Out& o = outbox[0];
    bool clear = radio.scanChannel() == RADIOLIB_CHANNEL_FREE;  // listen before talking
    radioFlag = false;
    if (!clear && ++o.tries < 12) { meshNext = millis() + 200 + esp_random() % 1200; radio.startReceive(); }
    else if (!airOk(radio.getTimeOnAir(o.data.size()) / 1000)) { meshSetState(o.id, 3); outbox.erase(outbox.begin()); radio.startReceive(); meshNote = "hourly limit"; dirty = true; }
    else if (radio.startTransmit(o.data.data(), o.data.size()) == RADIOLIB_ERR_NONE) { meshSending = true; meshTxAt = millis(); }
    else { meshSetState(o.id, 3); outbox.erase(outbox.begin()); radio.startReceive(); }
  }
  if (millis() - meshInfoAt > 3UL * 3600000) meshAnnounce();
}
static void meshEnter() {
  meshOpen = true; meshUnread = 0; meshBack = 0; meshNote = "";
  if (!meshId) {
    meshId = prefs.getUInt("meshid", 0);
    if (!meshId) { meshId = (esp_random() & 0x7FFFFFFF) | 0x1000; prefs.putUInt("meshid", meshId); }
    char def[24]; snprintf(def, sizeof def, "Motherlode %04x", (unsigned)(meshId & 0xFFFF));
    meshName = prefs.getString("meshname", def);
  }
  if (meshState != M_ON) meshState = region < 0 ? M_REGION : M_ASK;
}
static void meshLeave() { meshOpen = false; }
static void meshTick() {
  if (!dirty) return;
  dirty = false;
  char b[40];
  snprintf(b, sizeof b, "%d nodes", (int)nodes.size());
  header("Mesh  LongFast", 0x07F9, meshState == M_ON ? (meshNote.length() ? meshNote.c_str() : b) : nullptr);
  if (meshState != M_ON) {
    cv.setTextColor(FG);
    if (meshState == M_REGION) {
      cv.setTextColor(ACC); cv.drawString("Where are you? It sets the legal radio", 4, 24); cv.drawString("frequency.", 4, 34); cv.setTextColor(FG);
      for (int i = 0; i < REGION_N; i++) { snprintf(b, sizeof b, "%d  %s", i + 1, REGIONS[i].name); cv.drawString(b, 14, 52 + i * 14); }
      cv.setTextColor(DIM); cv.drawString("Somewhere else? Don't use the radio.", 4, 102);
    } else if (meshState == M_ASK) {
      cv.setTextColor(ACC); cv.drawString("Is the ANTENNA screwed onto the cap?", 6, 34);
      cv.setTextColor(FG); cv.drawString("Transmitting without it can kill the", 6, 54); cv.drawString("radio.", 6, 64);
      cv.drawString("Enter = yes, start the radio", 6, 84);
    } else if (meshState == M_NOCAP) {
      cv.setTextColor(ACC); cv.drawString("LoRa cap not found", 6, 34);
      cv.setTextColor(FG); cv.drawString("Power off, plug in the cap, power on.", 6, 54); cv.drawString("Enter = try again", 6, 84);
    } else {
      snprintf(b, sizeof b, "Radio error %d", meshErr);
      cv.setTextColor(BAD); cv.drawString(b, 6, 34); cv.setTextColor(FG); cv.drawString("Enter = try again", 6, 84);
    }
    footer("` back");
    push();
    return;
  }
  struct L { String t; uint16_t c; };
  std::vector<L> lines;
  for (auto& m : msgs) {
    static const char* ST[] = {" ...", " >", " >>", " FAILED"};
    std::vector<String> w;
    wrapText(w, (m.mine ? String("me: ") : nodeName(m.from) + ": ") + m.text + (m.mine ? ST[m.state] : ""), 39);
    for (auto& s : w) lines.push_back({s, m.mine ? (m.state == 3 ? BAD : (uint16_t)0x9FF3) : FG});
  }
  const int rows = rowsFor(11, 9);
  meshBack = constrain(meshBack, 0, std::max(0, (int)lines.size() - rows));
  int end = (int)lines.size() - meshBack, st = std::max(0, end - rows);
  body();
  for (int i = st; i < end; i++) { cv.setTextColor(lines[i].c); cv.drawString(lines[i].t, 2, TOP + (i - st) * lineH(9)); }
  cv.setFont(&fonts::Font0);
  if (msgs.empty()) { cv.setTextColor(DIM); cv.drawString("Listening. This channel is public.", 4, 34); cv.drawString("/name Bob sets your name", 4, 50); cv.drawString("> sent   >> repeated by another node", 4, 66); }
  inputBar(meshDraft);
  push();
}
static void meshKey(const Key& k) {
  dirty = true;
  if (meshState != M_ON) {
    if (navCode(k) == K_ESC) goHome();
    else if (meshState == M_REGION) { if (k.ch >= '1' && k.ch < '1' + REGION_N) { region = k.ch - '1'; prefs.putInt("region", region); meshState = M_ASK; } }
    else if (k.code == K_ENTER) meshStart();
    return;
  }
  switch (k.code) {
    case K_ESC: goHome(); return;
    case K_UP: meshBack++; return;
    case K_DOWN: meshBack--; return;
    case K_BKSP: if (meshDraft.length()) meshDraft.remove(meshDraft.length() - 1); return;
    case K_ENTER: {
      meshDraft.trim();
      if (!meshDraft.length()) return;
      meshNote = "";
      if (meshDraft.startsWith("/name ")) {
        String n = meshDraft.substring(6, 30); n.trim();
        if (n.length()) { meshName = n; prefs.putString("meshname", n); meshAnnounce(); meshNote = "name set"; }
        meshDraft = "";
        return;
      }
      uint32_t id = meshQueue(mt::ALL, mt::PORT_TEXT, std::string(meshDraft.c_str()));
      if (!id) { meshNote = "busy, try again"; return; }
      meshAdd({meshId, id, meshDraft, true, 0, 0});
      meshDraft = ""; meshBack = 0;
      return;
    }
  }
  if (k.ch && !k.ctrl && (int)meshDraft.length() < mt::MAXTEXT) meshDraft += k.ch;
}
