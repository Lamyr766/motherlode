// Rover: readings, stop and driving for a La Taupe rover. Uses the rover's own services, unchanged:
// readings arrive as JSON on UDP 5005, driving is POST :5001/drive {"throttle","steer"} and :5001/stop, lights and camera :5000/api.
// The rover stops by itself when drive messages stop for half a second, and the Cardputer only sends them while a key is held.
#pragma once
static String rvSsid, rvPass, rvHost, rvIp, rvMsg; static bool rvSetup = false, rvArmed = false, rvUdpUp = false; static int rvField = 0, rvSpeed = 3;
static uint32_t rvHeard = 0, rvMsgAt = 0; static JsonDocument rvDoc; static bool rvLed = false, rvIr = false; static int rvPan = 0;
// shared with the sender
static volatile float rvThrottle = 0, rvSteer = 0; static volatile uint32_t rvHeldAt = 0, rvOkAt = 0; static volatile int rvStops = 0, rvFails = 0; static volatile bool rvQuit = false, rvOnceReady = false;
static String rvOnceUrl, rvOnceBody, rvBase; static char rvBaseC[90] = ""; static portMUX_TYPE rvMux = portMUX_INITIALIZER_UNLOCKED;  // the sender reads its own copy
static void rvSetBase(const String& s) { if (s == rvBase) return; rvBase = s; portENTER_CRITICAL(&rvMux); strncpy(rvBaseC, s.c_str(), sizeof rvBaseC - 1); portEXIT_CRITICAL(&rvMux); }
static void rvSay(const String& s) { rvMsg = s; rvMsgAt = millis(); dirty = true; }
static int rvPost(const String& url, const String& body) {
  WiFiClient c; HTTPClient h; h.setConnectTimeout(400); h.setTimeout(400); h.begin(c, url); h.addHeader("Content-Type", "application/json"); int r = h.POST(body); h.end(); return r;
}
static uint32_t rvPump() {  // one round of the sender. Returns how long to rest
  char bc[90]; portENTER_CRITICAL(&rvMux); memcpy(bc, rvBaseC, sizeof bc); portEXIT_CRITICAL(&rvMux);
  String base = bc; if (!base.length()) { rvStops = 0; return 50; }
  if (rvStops > 0) { int r = rvPost(base + ":5001/stop", "{}"); if (r == 200) rvOkAt = millis(); rvStops = rvStops - 1; return 40; }  // stops go first, always
  float t = rvThrottle, s = rvSteer;
  if ((t != 0 || s != 0) && millis() - rvHeldAt < 250) {  // if the screen side hangs, this goes quiet and the rover stops itself
    char b[64]; snprintf(b, sizeof b, "{\"throttle\":%.2f,\"steer\":%.2f}", t, s); int r = rvPost(base + ":5001/drive", b); if (r == 200) { rvOkAt = millis(); rvFails = 0; } else rvFails = rvFails + 1; return 100;
  }
  if (rvOnceReady) { int r = rvPost(base + rvOnceUrl, rvOnceBody); if (r == 200) rvOkAt = millis(); rvOnceReady = false; return 30; }
  return 30;
}
#ifndef MOTHERLODE_SIM
static WiFiUDP rvUdp;
static void rvTask(void*) { while (!rvQuit || rvStops > 0) delay(rvPump()); rvBusy = false; vTaskDelete(nullptr); }
static bool rvTaskOn() { return xTaskCreatePinnedToCore(rvTask, "rover", 6144, nullptr, 2, nullptr, 0) == pdPASS; }
static void rvUdpBegin() { rvUdp.begin(5005); }
static void rvUdpEnd() { rvUdp.stop(); }
static String rvPacket(String& from) { int n = rvUdp.parsePacket(); if (n <= 0) return ""; char b[1100]; n = rvUdp.read(b, sizeof b - 1); b[std::max(0, n)] = 0; from = rvUdp.remoteIP().toString(); return b; }
#else
static String simUdp; static bool rvTaskOn() { return true; } static void rvUdpBegin() {} static void rvUdpEnd() {} static String rvPacket(String& f) { String s = simUdp; simUdp = ""; f = "192.168.4.1"; return s; }
#endif
static void rvStopNow() { rvThrottle = rvSteer = 0; rvStops = 3; }
static void rvDisarm(const char* why) { rvStopNow(); rvArmed = false; rvSay(why); }
static bool rvLink() { return (rvHeard && millis() - rvHeard < 2500) || (rvOkAt && millis() - rvOkAt < 1500); }
static void rvEnter() {
  rvSsid = prefs.getString("rvssid", "LaTaupe-AP"); rvPass = prefs.getString("rvpass", ""); rvHost = prefs.getString("rvhost", ""); rvIp = ""; rvSetBase(""); rvArmed = false; rvHeard = 0; rvOkAt = 0; rvFails = 0; rvUdpUp = false; rvMsg = ""; rvDoc.clear(); rvThrottle = rvSteer = 0; rvStops = 0; rvOnceReady = false;
  rvSetup = !prefs.getBool("rvset", false); rvField = 0;
  if (!rvSetup) { if (rvSsid.length()) netStart(rvSsid, rvPass); else if (wifiSsid.length()) netStart(wifiSsid, wifiPass); }
  if (!rvBusy) { rvQuit = false; rvBusy = true; if (!rvTaskOn()) { rvBusy = false; rvSay("Not enough memory to drive"); } } else rvQuit = false;
}
static void rvLeave() { rvStopNow(); if (!rvBase.length()) rvStops = 0; rvArmed = false; rvQuit = true; if (rvUdpUp) rvUdpEnd(); rvUdpUp = false; netStop(); 
#ifdef MOTHERLODE_SIM
  while (rvStops > 0) rvPump(); rvBusy = false;
#endif
}
static String rvVal(const char* k) { JsonVariant v = rvDoc[k]; if (v.isNull()) return ""; String s = v.as<String>(); return s == "None" || s == "null" ? String("") : s; }
static bool rvYes(const char* k) { return rvVal(k) == "True" || rvVal(k) == "true"; }
static bool rvOld(const char* k) { for (JsonVariant v : rvDoc["old"].as<JsonArray>()) if (v.as<String>() == k) return true; return false; }  // only newer rover software sends this
static void rvDrive() {  // reads the held keys straight from the keyboard, so letting go always counts
  bool up = false, down = false, left = false, right = false, stop = false;
  for (auto& p : M5Cardputer.Keyboard.keyList()) { char c = M5Cardputer.Keyboard.getKeyValue(p).value_first; if (p.y == 2 && p.x == 13) continue; if (c == ';') up = true; if (c == '.') down = true; if (c == ',') left = true; if (c == '/') right = true; if (c == ' ') stop = true; }
  bool was = rvThrottle != 0 || rvSteer != 0; float v = rvSpeed * 0.2f, t = up == down ? 0 : up ? v : -v, s = left == right ? 0 : left ? -v : v; if (t != 0) s *= 0.5f;
  if (stop) { rvDisarm("STOPPED. d = drive again"); return; }
  if ((t != 0 || s != 0) && rvFails >= 4) { rvFails = 0; rvDisarm("Rover isn't answering. Stopped"); M5Cardputer.Speaker.tone(300, 500, 3); return; }
  if (t != rvThrottle || s != rvSteer) dirty = true;
  rvThrottle = t; rvSteer = s; if (t != 0 || s != 0) rvHeldAt = millis(); else if (was) rvStops = 3;
}
static void rvTick() {
  static uint32_t last = 0, beep = 0;
  if (!rvSetup && netUp()) {
    if (!rvUdpUp) { rvUdpBegin(); rvUdpUp = true; dirty = true; }
    String from, s; for (int i = 0; i < 4 && (s = rvPacket(from)).length(); i++) { JsonDocument d; if (deserializeJson(d, s) || !d.is<JsonObject>() || (d["geiger_cpm"].isNull() && d["gas_raw"].isNull() && d["tilt_deg"].isNull())) continue; rvDoc = d; if (!rvHeard) rvMsg = ""; rvHeard = millis(); if (!rvHost.length()) rvIp = from; dirty = true; }
    String ip = rvHost.length() ? rvHost : rvIp; rvSetBase(ip.length() ? "http://" + ip : String(""));
  } else if (rvArmed) rvDisarm("WiFi lost. The rover stops itself");
  if (rvArmed) rvDrive();
#ifdef MOTHERLODE_SIM
  static uint32_t pump = 0; if (millis() >= pump || pump > millis() + 1000) pump = millis() + rvPump();
#endif
  if (rvMsg.length() && millis() - rvMsgAt > 6000) { rvMsg = ""; dirty = true; }
  bool alert = rvLink() && (rvYes("gas_alert") || rvYes("tilt_alert") || rvYes("geiger_alert")); if (alert && millis() - beep > 2000) { beep = millis(); M5Cardputer.Speaker.tone(1400, 120, 3); }
  if (!dirty && millis() - last < 500) return;
  dirty = false; last = millis(); char b[56];
  if (rvSetup) {
    header("Rover setup", 0xC618); static const char* L[] = {"WiFi name", "Password", "Address", "SAVE"}; String v[] = {rvSsid, rvPass, rvHost, ""};
    static const char* T[][2] = {{"The rover's own WiFi. Leave it empty", "to use your home network instead."}, {"The one you set on the rover.", ""}, {"Leave empty: it's found by itself. On the", "tether, type the rover's IP address."}, {"Enter = save and connect", ""}};
    for (int i = 0; i < 4; i++) { int y = 20 + i * 16; if (i == rvField) cv.fillRect(0, y - 3, W, 15, i == 3 ? 0x0480 : SEL); cv.setTextColor(i == 3 ? GOOD : i == rvField ? ACC : DIM); cv.drawString(L[i], 6, y); cv.setTextColor(FG); String s = v[i].length() > 24 ? "<" + v[i].substring(v[i].length() - 23) : v[i]; if (i == 3) continue; cv.setTextColor(v[i].length() || i == rvField ? FG : DIM); cv.drawString(s + (i == rvField ? "_" : v[i].length() ? "" : i == 2 ? "automatic" : i ? "none" : "home WiFi"), 72, y); }
    cv.setTextColor(DIM); cv.drawString(T[rvField][0], 6, 92); cv.drawString(T[rvField][1], 6, 103); footer("Fn+up/down move   Fn+esc back"); push(); return;
  }
  bool link = rvLink(); if (link) snprintf(b, sizeof b, "linked"); else if (rvHeard) snprintf(b, sizeof b, "NO LINK %lu s", (unsigned long)((millis() - rvHeard) / 1000)); else snprintf(b, sizeof b, netUp() ? "listening" : "joining WiFi");
  header(rvArmed ? "Rover: DRIVING" : "Rover", rvArmed ? BAD : 0xC618, b);
  if (!rvHeard) {
    cv.setTextColor(FG); cv.drawString(netUp() ? "On the WiFi. Waiting for readings..." : "Joining " + (rvSsid.length() ? rvSsid : wifiSsid.length() ? wifiSsid : String("(no WiFi set)")).substring(0, 28), 6, 30);
    cv.setTextColor(DIM); cv.drawString("The rover sends them twice a second", 6, 46); cv.drawString("once it's running.", 6, 57); cv.drawString("s = setup", 6, 74); if (rvBase.length()) cv.drawString("d = drive without readings", 6, 85);
  } else {
    uint16_t on = link ? FG : DIM; auto cell = [&](int x, int y, const char* k, const String& val, const char* unit, bool bad, const char* key) { if (!val.length()) return; bool old = rvOld(key); cv.setFont(&fonts::Font0); cv.setTextColor(bad ? BAD : DIM); cv.drawString(String(k) + (old ? " (old)" : ""), x, y); cv.setFont(&fonts::Font4); cv.setTextColor(bad ? BAD : old ? DIM : on); cv.drawString(val, x, y + 10); int w = cv.textWidth(val.c_str()); cv.setFont(&fonts::Font0); cv.setTextColor(DIM); cv.drawString(unit, x + w + 3, y + 22); };
    cell(6, 17, "Radiation", rvVal("geiger_cpm"), "cpm", rvYes("geiger_alert"), "geiger_cpm"); cell(128, 17, rvYes("gas_alert") ? "GAS ALERT" : "Gas sensor", rvVal("gas_raw"), "raw", rvYes("gas_alert"), "gas_raw");
    cell(6, 53, rvYes("tilt_alert") ? "TILT ALERT" : "Tilt", rvVal("tilt_deg"), "deg", rvYes("tilt_alert"), "tilt_deg"); cell(128, 53, "Temperature", rvVal("temp_c"), "C", false, "temp_c");
    String x; String l = rvVal("tof_left_mm"), r = rvVal("tof_right_mm"); if (l.length() || r.length()) { char q[40], c[2][10]; const String* v[] = {&l, &r}; for (int i = 0; i < 2; i++) if (v[i]->length()) snprintf(c[i], sizeof c[i], "%.1f", atof(v[i]->c_str()) / 1000); else strcpy(c[i], "-"); snprintf(q, sizeof q, "ahead %s / %s m   ", c[0], c[1]); x += q; } if (rvYes("bump_hit")) x += "BUMP  "; if (rvVal("battery_voltage").length()) x += rvVal("battery_voltage") + " V  "; if (!x.length() && rvVal("humidity").length()) x = "humidity " + rvVal("humidity") + "%   " + rvVal("geiger_usv_hr") + " uSv/h";
    cv.setTextColor(rvYes("bump_hit") ? BAD : DIM); cv.drawString(x, 6, 89);
  }
  if (rvArmed) { cv.fillRect(0, 100, W, 22, 0x4000); cv.setTextColor(FG); snprintf(b, sizeof b, "%s  speed %d of 5", rvThrottle > 0 ? "FORWARD" : rvThrottle < 0 ? "BACK" : rvSteer != 0 ? "TURNING" : "hold an arrow key", rvSpeed); cv.drawString(b, 6, 103); cv.drawString(rvMsg.length() ? rvMsg : String("let go = stop   1-5 speed"), 6, 113); footer("SPACE = STOP    d = done driving"); }
  else { if (rvMsg.length()) { cv.setTextColor(ACC); cv.drawString(rvMsg, 6, 112); } footer("SPC stop d drive v video l i light [] s"); }
  push();
}
static void cmRover(const String& ip, const String& net, const String& pass);
static void rvOnce(const String& path, const String& body) { if (rvOnceReady || !rvBase.length()) return; rvOnceUrl = path; rvOnceBody = body; rvOnceReady = true; }
static void rvKey(const Key& k) {
  dirty = true;
  if (rvSetup) {
    if (k.code == K_ESC) { if (prefs.getBool("rvset", false)) { rvLeave(); rvEnter(); } else goHome(); return; }
    if (k.code == K_UP) { rvField = (rvField + 3) % 4; return; } if (k.code == K_DOWN || k.code == K_TAB) { rvField = (rvField + 1) % 4; return; }
    if (k.code == K_ENTER) { if (rvField < 3) { rvField++; return; } rvHost.trim(); prefs.putString("rvssid", rvSsid); prefs.putString("rvpass", rvPass); prefs.putString("rvhost", rvHost); prefs.putBool("rvset", true); rvLeave(); rvEnter(); return; }
    if (rvField > 2) return; String& t = rvField == 0 ? rvSsid : rvField == 1 ? rvPass : rvHost; if (k.code == K_BKSP) { if (t.length()) t.remove(t.length() - 1); } else if (k.ch && !k.ctrl && t.length() < 63) t += k.ch; return;
  }
  if (k.ch == ' ') { rvStopNow(); rvArmed = false; rvSay(rvBase.length() ? "STOP sent" : "No rover to stop yet"); return; }
  if (k.ch >= '1' && k.ch <= '5') { rvSpeed = k.ch - '0'; return; }
  if (rvArmed) { if (k.ch == 'd' || k.ch == '`' || k.code == K_ESC || k.code == K_ENTER) rvDisarm("Stopped"); return; }
  if (navCode(k) == K_ESC) { goHome(); return; }
  if (k.ch == 'd') { if (!rvBase.length()) rvSay("No rover found yet"); else { rvArmed = true; rvFails = 0; rvMsg = ""; } }
  else if (k.ch == 'v') { String ip = rvHost.length() ? rvHost : rvIp; if (!ip.length()) rvSay("No rover found yet"); else { String n = rvSsid.length() ? rvSsid : wifiSsid, p = rvSsid.length() ? rvPass : wifiPass; cmRover(ip, n, p); } }
  else if (k.ch == 's') { rvSetup = true; rvField = 0; }
  else if (k.ch == 'l') { rvLed = !rvLed; rvOnce(":5000/api/light", String("{\"led_on\":") + (rvLed ? "true}" : "false}")); rvSay(rvLed ? "Light on" : "Light off"); }
  else if (k.ch == 'i') { rvIr = !rvIr; rvOnce(":5000/api/light", String("{\"ir_on\":") + (rvIr ? "true}" : "false}")); rvSay(rvIr ? "Infrared on" : "Infrared off"); }
  else if (k.ch == '[' || k.ch == ']' || k.ch == 'c') { rvPan = k.ch == 'c' ? 0 : constrain(rvPan + (k.ch == ']' ? 15 : -15), -90, 90); rvOnce(":5000/api/pan", "{\"angle\":" + String(rvPan) + "}"); rvSay("Camera " + String(rvPan) + " deg"); }
}
