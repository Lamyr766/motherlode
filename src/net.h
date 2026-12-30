// Shared home-WiFi connection plus one background web request at a time.
#pragma once
static String wifiSsid, wifiPass;
static volatile bool netBusy = false, httpBusy = false, sshBusy = false, lanBusy = false, radioOn = false, rvBusy = false;
extern volatile bool cmBusy;
static bool muPending = false;  // a radio station is waiting for WiFi
static bool netOff = false, ntpAsked = false;
static bool netUp() { return WiFi.status() == WL_CONNECTED; }
static bool netInUse() { return netBusy || httpBusy || sshBusy || lanBusy || radioOn || rvBusy || cmBusy || muPending; }
static void netStart(const String& ssid, const String& pass) {
  netOff = false;
  if (netUp() && WiFi.SSID() == ssid) return;  // already there
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  WiFi.setSleep(false);
  esp_wifi_set_bandwidth(WIFI_IF_STA, WIFI_BW_HT20);
  WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
}
static void netStop() { netOff = true; }  // happens in netTick, once nothing is using it
static void netTick() {
  if (netOff && !netInUse()) { netOff = false; WiFi.disconnect(); WiFi.mode(WIFI_OFF); }
  if (!ntpAsked && netUp()) { ntpAsked = true; configTzTime(ZONES[zone].rule, "pool.ntp.org", "time.google.com"); }
}
static bool clockSet() { return time(nullptr) > 1750000000; }
// Accepts an address, a name or name.local. Returns "" if it can't be found. Blocks: call from a task.
static String resolveHost(String host) {
  if (!host.endsWith(".local")) return host;
  static bool mdns = false;
  if (!mdns) mdns = MDNS.begin("motherlode");
  IPAddress ip = MDNS.queryHost(host.substring(0, host.length() - 6), 3000);
  return (uint32_t)ip ? ip.toString() : String("");
}
static String httpUrl, httpBody, httpSend, httpPin; static bool httpIsPost = false;
static volatile int httpCode = 0;
static volatile bool httpDone = false;
static void httpTask(void*) {
  { WiFiClient c; HTTPClient h;
    h.setConnectTimeout(5000); h.setTimeout(10000);
    h.begin(c, httpUrl);
    if (httpPin.length()) h.addHeader("X-Pin", httpPin.c_str());
    if (httpIsPost) h.addHeader("Content-Type", "application/json");
    int r = httpIsPost ? h.POST(httpSend) : h.GET();
    httpBody = r == 200 ? h.getString() : String("");
    httpCode = r;
    h.end(); }
  httpDone = true; httpBusy = false;
#ifndef MOTHERLODE_SIM
  vTaskDelete(nullptr);
#endif
}
static bool httpStart(const String& url, const String& pin, bool post, const String& body) {
  if (httpBusy) return false;
  httpUrl = url; httpPin = pin; httpIsPost = post; httpSend = body; httpDone = false; httpBusy = true;
#ifdef MOTHERLODE_SIM
  httpTask(nullptr);
#else
  if (xTaskCreatePinnedToCore(httpTask, "http", 8192, nullptr, 1, nullptr, 0) != pdPASS) { httpBusy = false; return false; }
#endif
  return true;
}
static bool httpGet(const String& url, const String& pin = "") { return httpStart(url, pin, false, ""); }
static bool httpPost(const String& url, const String& body, const String& pin = "") { return httpStart(url, pin, true, body); }
