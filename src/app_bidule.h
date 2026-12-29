// Bidule: a face that answers, using Ollama on your PC over home WiFi.
#pragma once
static const char* AI_HOST = "";  // set on the device with /ai
static const char* AI_MODEL = "qwen2.5:7b";             // change on the device with /model
enum { MO_NEUTRAL, MO_HAPPY, MO_SAD, MO_ANGRY, MO_LOVE, MO_WINK, MO_CONFUSED, MO_SURPRISED, MO_COUNT };
static const char* MOODS[] = {"neutral", "happy", "sad", "angry", "love", "wink", "confused", "surprised"};
struct Turn { bool user; String text; };
static std::vector<Turn> biTurns;
static std::vector<String> biLines;
static String biHost, biModel, biDraft, biReply;
static bool biOk = false;
static volatile int biJob = 0;  // 0 idle, 1 working, 2 answer ready
static int biMood = MO_HAPPY, biTop = 0;
static uint32_t biAt = 0, biDrawn = 0, biWifiAt = 0;
static String biBody;

static void biSay(const String& s, int mood) {
  biLines.clear(); wrapText(biLines, fold(s), 39);
  biTop = 0; biMood = mood; biAt = millis(); dirty = true;
}
static int biSplitMood(String& t) {  // "[happy] Hi" -> mood + "Hi"
  int th = t.indexOf("</think>");
  if (th >= 0) t = t.substring(th + 8);
  t.trim();
  String low = t.substring(0, 16); low.toLowerCase();
  int s = 0;
  while (s < (int)low.length() && strchr("[(* ", low[s])) s++;
  for (int m = 0; m < MO_COUNT; m++) {
    int n = strlen(MOODS[m]);
    if (low.substring(s, s + n) != MOODS[m]) continue;
    char after = s + n < (int)t.length() ? t[s + n] : ']';
    if (s == 0 && !strchr("]:,.", after)) continue;  // "Happy birthday" is a sentence, not a tag
    int e = s + n;
    while (e < (int)t.length() && strchr("])*: ,.-", t[e])) e++;
    t = t.substring(e);
    return m;
  }
  return MO_NEUTRAL;
}
static String biRequest() {
  JsonDocument d;
  d["model"] = biModel; d["stream"] = false; d["keep_alive"] = "30m";
  d["options"]["num_predict"] = 160;
  JsonArray a = d["messages"].to<JsonArray>();
  JsonObject s = a.add<JsonObject>();
  s["role"] = "system";
  s["content"] = "You are Bidule, a small witty robot living in a pocket computer . Start every reply with your mood in brackets, one of "
                 "[neutral] [happy] [sad] [angry] [love] [wink] [confused] [surprised]. Then answer in plain text, one to three short sentences, "
                 "no emoji and no markdown. Reply in the language you are spoken to.";
  for (auto& t : biTurns) { JsonObject m = a.add<JsonObject>(); m["role"] = t.user ? "user" : "assistant"; m["content"] = t.text; }
  String out;
  serializeJson(d, out);
  return out;
}
static bool biParse(const String& body, String& out) {
  JsonDocument d;
  if (deserializeJson(d, body)) return false;
  const char* c = d["message"]["content"] | (const char*)nullptr;
  if (!c) return false;
  out = c;
  return out.length() > 0;
}
static void biTask(void*) {
  String host = biHost; int port = 11434, colon = host.indexOf(':');
  if (colon > 0) { port = host.substring(colon + 1).toInt(); host = host.substring(0, colon); }
  biOk = false;
  host = resolveHost(host);
  if (!host.length()) biReply = "I can't find your PC on the WiFi. Is it on? You can also give me its address: /ai 10.0.0.x";
  else {
    WiFiClient c; HTTPClient h;
    h.setConnectTimeout(5000); h.setTimeout(60000);
    h.begin(c, host, port, "/api/chat");
    h.addHeader("Content-Type", "application/json");
    int code = h.POST(biBody);
    if (code == 200) { String b = h.getString(); biOk = biParse(b, biReply); if (!biOk) biReply = "I got an answer I couldn't read."; }
    else if (code == 404) biReply = "Ollama doesn't have " + biModel + ". Pick another with /model name";
    else if (code == HTTPC_ERROR_READ_TIMEOUT) biReply = "My brain is still waking up. Ask me again in a minute.";
    else if (code < 0) biReply = "I can't reach Ollama. Check that it's running and exposed to the network.";
    else biReply = "Ollama gave error " + String(code) + ".";
    h.end();
  }
  netBusy = false;
  biJob = 2;
#ifndef MOTHERLODE_SIM
  vTaskDelete(nullptr);
#endif
}
static void biEnter() {
  biHost = prefs.getString("aihost", AI_HOST); biModel = prefs.getString("aimodel", AI_MODEL);
  biWifiAt = millis();
  if (!wifiSsid.length()) biSay("I need WiFi first. Open the WiFi app and pick your network.", MO_SAD);
  else { netStart(wifiSsid, wifiPass); if (!biJob) { if (biHost.length()) biSay("Hey! Type something and hit Enter.", MO_HAPPY); else biSay("Hi! I need a brain. Run Ollama on a PC on this WiFi, then type /ai and its address, like: /ai 192.168.1.50", MO_WINK); } }
}
static void biLeave() { netStop(); }
static void biFace(uint32_t t) {
  int cx = W / 2, cy = 42, dx = 34;
  uint16_t c = 0x07FF;
  bool think = biJob == 1, blink = t % 4100 < 130;
  int look = think ? (int)(sinf(t / 400.0f) * 7) : 0;
  auto eye = [&](int x, bool left) {
    if (biMood == MO_LOVE && !think) { cv.fillCircle(x - 5, cy - 9, 6, BAD); cv.fillCircle(x + 5, cy - 9, 6, BAD); cv.fillTriangle(x - 11, cy - 6, x + 11, cy - 6, x, cy + 7, BAD); return; }
    if (blink || (biMood == MO_WINK && !left && !think)) { cv.fillRect(x - 10, cy - 7, 20, 4, c); return; }
    if (biMood == MO_HAPPY && !think) { cv.fillArc(x, cy, 12, 8, 180, 360, c); return; }
    int h = biMood == MO_SURPRISED ? 14 : (biMood == MO_CONFUSED && left) ? 7 : 11;
    cv.fillEllipse(x + look, cy - 5, 8, h, c);
    if (biMood == MO_ANGRY && !think) cv.fillTriangle(x - 12, cy - 18, x + 12, cy - 18, left ? x + 12 : x - 12, cy - 6, BG);
    if (biMood == MO_SAD && !think) cv.fillTriangle(x - 12, cy - 18, x + 12, cy - 18, left ? x - 12 : x + 12, cy - 6, BG);
  };
  eye(cx - dx, true); eye(cx + dx, false);
  int my = cy + 17;
  if (think) { for (int i = 0; i < 3; i++) cv.fillCircle(cx - 12 + i * 12, my, (t / 250) % 3 == (uint32_t)i ? 4 : 2, c); }
  else if (biJob == 0 && millis() - biAt < 1800 && biMood != MO_SURPRISED) cv.fillEllipse(cx, my, 10, 2 + (t / 90) % 3 * 2, c);  // talking
  else switch (biMood) {
    case MO_HAPPY: case MO_LOVE: case MO_WINK: cv.fillArc(cx, my - 8, 15, 11, 20, 160, c); break;
    case MO_SAD: case MO_ANGRY: cv.fillArc(cx, my + 12, 15, 11, 210, 330, c); break;
    case MO_SURPRISED: cv.fillEllipse(cx, my, 6, 7, c); break;
    case MO_CONFUSED: cv.drawWideLine(cx - 11, my + 3, cx + 11, my - 3, 2, c); break;
    default: cv.fillRect(cx - 11, my - 1, 22, 4, c);
  }
}
static void biTick() {
  if (biJob == 2) {
    biJob = 0;
    if (biOk) {
      String t = biReply;
      int m = biSplitMood(t);
      biTurns.push_back({false, t});
      while (biTurns.size() > 10) biTurns.erase(biTurns.begin(), biTurns.begin() + 2);
      biSay(t, m);
    } else { if (!biTurns.empty()) biTurns.pop_back(); biSay(biReply, MO_SAD); }
  }
  if (!dirty && millis() - biDrawn < 60) return;
  dirty = false; biDrawn = millis();
  header("Bidule", 0x07FF, !wifiSsid.length() ? "no WiFi" : netUp() ? "online" : millis() - biWifiAt < 15000 ? "connecting" : "offline");
  biFace(millis());
  const int rows = bigText ? 3 : 5;
  body();
  cv.setTextColor(FG);
  for (int i = 0; i < rows && biTop + i < (int)biLines.size(); i++) cv.drawString(biLines[biTop + i], 3, bigText ? 69 + i * 16 : 74 + i * 9);
  if (biTop + rows < (int)biLines.size()) { cv.setTextColor(ACC); cv.drawString("v", W - 8, bigText ? 107 : 110); }
  inputBar(biDraft);
  push();
}
static void biAsk() {
  if (!biHost.length()) { biSay("Tell me where Ollama is first, like: /ai 192.168.1.50", MO_CONFUSED); return; }
  if (!netUp()) { biSay("I'm not on the WiFi yet. Give me a sec and try again.", MO_CONFUSED); return; }
  biTurns.push_back({true, biDraft});
  biDraft = "";
  biBody = biRequest();
  biLines.clear();
  biJob = 1; netBusy = true;
#ifdef MOTHERLODE_SIM
  biTask(nullptr);
#else
  if (xTaskCreatePinnedToCore(biTask, "bidule", 10240, nullptr, 1, nullptr, 0) != pdPASS) { netBusy = false; biOk = false; biReply = "I'm out of memory."; biJob = 2; }
#endif
}
static void biKey(const Key& k) {
  dirty = true;
  switch (k.code) {
    case K_ESC: goHome(); return;
    case K_UP: biTop = std::max(0, biTop - 1); return;
    case K_DOWN: biTop = std::max(0, std::min((int)biLines.size() - (bigText ? 3 : 5), biTop + 1)); return;
    case K_BKSP: if (biDraft.length()) biDraft.remove(biDraft.length() - 1); return;
    case K_ENTER:
      biDraft.trim();
      if (!biDraft.length() || biJob) return;
      if (biDraft == "/new") { biTurns.clear(); biSay("Fresh start!", MO_HAPPY); biDraft = ""; }
      else if (biDraft.startsWith("/ai ")) { biHost = biDraft.substring(4); prefs.putString("aihost", biHost); biSay("My brain is now at " + biHost, MO_WINK); biDraft = ""; }
      else if (biDraft.startsWith("/model ")) { biModel = biDraft.substring(7); prefs.putString("aimodel", biModel); biSay("Now using " + biModel, MO_WINK); biDraft = ""; }
      else biAsk();
      return;
  }
  if (k.ch && !k.ctrl && biDraft.length() < 300) biDraft += k.ch;
}
