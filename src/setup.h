// Settings that depend on where you are: radio region, time zone, compass error. Changed in the Settings app.
#pragma once
struct Region { const char* name; float start, end; int dutyPct; };
static const Region REGIONS[] = {{"US / Canada", 902, 928, 100}, {"Europe 868", 869.4f, 869.65f, 10}, {"Australia / NZ", 915, 928, 100}};
static const int REGION_N = 3;
static int region = -1;  // -1 = not chosen: the radio stays off until it is
static float regionMhz(int r) {  // same slot Meshtastic picks for LongFast (250 kHz wide) in that region
  uint32_t h = 5381; for (const char* p = "LongFast"; *p; p++) h = h * 33 + (uint8_t)*p;
  uint32_t slots = std::max(1, (int)floorf((REGIONS[r].end - REGIONS[r].start) / 0.25f + 0.01f));
  return REGIONS[r].start + 0.125f + (h % slots) * 0.25f;
}
struct Zone { const char *name, *rule; };
static const Zone ZONES[] = {
    {"Newfoundland", "NST3:30NDT,M3.2.0,M11.1.0"}, {"Atlantic", "AST4ADT,M3.2.0,M11.1.0"}, {"Eastern", "EST5EDT,M3.2.0,M11.1.0"}, {"Central", "CST6CDT,M3.2.0,M11.1.0"},
    {"Mountain", "MST7MDT,M3.2.0,M11.1.0"}, {"Arizona", "MST7"}, {"Pacific", "PST8PDT,M3.2.0,M11.1.0"}, {"Alaska", "AKST9AKDT,M3.2.0,M11.1.0"}, {"Hawaii", "HST10"},
    {"UTC", "UTC0"}, {"UK / Ireland", "GMT0BST,M3.5.0/1,M10.5.0"}, {"Central Europe", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"Eastern Europe", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"India", "IST-5:30"}, {"Perth", "AWST-8"}, {"Japan", "JST-9"}, {"Brisbane", "AEST-10"}, {"Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"}, {"New Zealand", "NZST-12NZDT,M9.5.0,M4.1.0/3"}};
static const int ZONE_N = sizeof ZONES / sizeof ZONES[0];
static int zone = 2;
static const int DECL_UNSET = 999;
static int declination = DECL_UNSET;  // degrees, east is +, west is -
static void zoneApply() { setenv("TZ", ZONES[zone].rule, 1); tzset(); }
static String declStr(float d) { char b[16]; if (d == 0) return "0"; snprintf(b, sizeof b, "%.0f %s", fabsf(d), d < 0 ? "W" : "E"); return b; }
static void setupLoad() {
  region = constrain((int)prefs.getInt("region", -1), -1, REGION_N - 1);
  zone = constrain((int)prefs.getInt("zone", 2), 0, ZONE_N - 1);
  declination = prefs.getInt("decl", DECL_UNSET);
  if (declination != DECL_UNSET) declination = constrain(declination, -90, 90);
  zoneApply();
}
