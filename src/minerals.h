// Mineral list and the matching behind the Minerals app. No hardware in here.
// Mostly minerals reported between Buckingham and Mont-Laurier, Quebec, in "Rocks and Minerals for the Collector"
// (A. P. Sabina, Geological Survey of Canada Paper 68-51). Common ones first. local = named in that guide.
#pragma once
#include <string.h>
namespace minerals {
enum { T_HARD, T_LUSTRE, T_COLOUR, T_STREAK, T_VINEGAR, T_MAGNET, T_UV, T_WEIGHT, T_BREAK, T_GEIGER, T_COUNT };
static const char* TEST[] = {"Scratch", "Shine", "Colour", "Streak", "Vinegar", "Magnet", "UV glow", "Weight", "Breaks", "Geiger"};
struct Opt { char c; const char* say; };
static const Opt O_HARD[] = {{'f', "fingernail marks it"}, {'c', "a copper coin marks it"}, {'k', "a knife marks it"}, {'g', "it scratches glass"}, {'q', "it scratches quartz"}, {0, 0}};
static const Opt O_LUSTRE[] = {{'m', "metallic"}, {'g', "glassy"}, {'p', "pearly or silky"}, {'r', "greasy or resin"}, {'d', "dull, earthy"}, {0, 0}};
static const Opt O_COLOUR[] = {{'w', "white or clear"}, {'g', "grey or silver"}, {'k', "black"}, {'n', "brown"}, {'r', "red"}, {'o', "orange"}, {'y', "yellow or gold"}, {'e', "green"}, {'b', "blue"}, {'v', "purple"}, {'p', "pink"}, {0, 0}};
static const Opt O_STREAK[] = {{'w', "white or pale"}, {'k', "black or grey"}, {'n', "brown"}, {'r', "red-brown"}, {'y', "yellow, orange"}, {'e', "greenish"}, {0, 0}};
static const Opt O_VINEGAR[] = {{'n', "no fizz"}, {'w', "weak fizz"}, {'s', "strong fizz"}, {0, 0}};
static const Opt O_MAGNET[] = {{'n', "no pull"}, {'w', "weak pull"}, {'s', "strong pull"}, {0, 0}};
static const Opt O_UV[] = {{'n', "no glow"}, {'r', "red or pink"}, {'o', "orange"}, {'y', "yellow"}, {'e', "green"}, {'b', "blue or white"}, {0, 0}};
static const Opt O_WEIGHT[] = {{'l', "normal for a rock"}, {'h', "heavy"}, {'v', "very heavy"}, {0, 0}};
static const Opt O_BREAK[] = {{'s', "thin flat sheets"}, {'b', "flat steps, blocks"}, {'c', "uneven or curved"}, {'f', "fibres, needles"}, {0, 0}};
static const Opt O_GEIGER[] = {{'n', "no clicks"}, {'y', "clicks fast"}, {0, 0}};
static const Opt* OPT[] = {O_HARD, O_LUSTRE, O_COLOUR, O_STREAK, O_VINEGAR, O_MAGNET, O_UV, O_WEIGHT, O_BREAK, O_GEIGER};
struct Mineral { const char* name; unsigned char lo, hi; const char* t[9]; bool local; const char* tip; const char* warn; };  // hardness in half steps; t = shine colour streak vinegar magnet uv weight breaks geiger
#define ASB "Fibres can be asbestos. Don't crush, rub or breathe the dust."
#define RAD "Radioactive. Wash your hands, keep it out of the house and pockets, don't breathe the dust."
static const Mineral LIST[] = {
  {"Quartz", 14, 14, {"gr", "wgkvpyn", "w", "n", "n", "n", "l", "c", "n"}, true, "Never breaks flat. Smoky or black quartz often sits near radioactive minerals.", ""},
  {"Calcite", 6, 6, {"gp", "wyopbegnr", "w", "ws", "n", "nroybe", "l", "b", "n"}, true, "Breaks into leaning boxes. Glows pink under short-wave UV at some local spots.", ""},
  {"Microcline feldspar", 12, 12, {"gp", "wpgober", "w", "n", "n", "nrb", "l", "b", "n"}, true, "Two flat breaks at nearly 90 degrees. The green kind is amazonite.", ""},
  {"Plagioclase, albite", 12, 13, {"gp", "wgbe", "w", "n", "n", "nrb", "l", "b", "n"}, true, "Look for fine straight grooves on a flat face. Peristerite flashes blue.", ""},
  {"Apatite", 10, 10, {"gr", "egbnrvywp", "w", "n", "n", "nyobr", "lh", "c", "ny"}, true, "Six-sided crystals with rounded, melted-looking edges, often in pink calcite.", ""},
  {"Phlogopite mica", 4, 6, {"pgm", "nkgeyr", "w", "n", "n", "ny", "l", "s", "n"}, true, "Amber to brown mica. Thin sheets bend and spring back.", ""},
  {"Biotite mica", 5, 6, {"pgm", "kn", "wk", "n", "nw", "n", "l", "s", "n"}, true, "Black mica. Sheets bend and spring back.", ""},
  {"Muscovite mica", 4, 5, {"pg", "wgyenp", "w", "n", "n", "n", "l", "s", "n"}, true, "Pale, see-through sheets that spring back.", ""},
  {"Pyroxene, diopside", 11, 13, {"g", "ewgkn", "we", "n", "n", "nb", "lh", "b", "n"}, true, "Stubby crystals. Flat breaks meet at about 90 degrees; hornblende's meet at 120.", ""},
  {"Hornblende", 10, 12, {"g", "ken", "wke", "n", "n", "n", "lh", "bf", "n"}, true, "Long black crystals. Flat breaks meet at about 120 degrees.", ""},
  {"Garnet", 13, 15, {"gr", "rnkoyep", "w", "n", "nw", "n", "h", "c", "n"}, true, "Ball-like crystals with many faces.", ""},
  {"Titanite (sphene)", 10, 11, {"gr", "nykegr", "w", "n", "n", "n", "h", "bc", "ny"}, true, "Wedge-shaped brown crystals, very bright shine.", ""},
  {"Scapolite", 10, 12, {"gpr", "wgyevpb", "w", "n", "n", "nyor", "l", "bc", "n"}, true, "Square crystals with a woody look. Often glows yellow or orange.", ""},
  {"Pyrite", 12, 13, {"m", "y", "ke", "n", "n", "n", "v", "c", "n"}, true, "Cubes, brassy. Shatters when hit; gold dents.", ""},
  {"Pyrrhotite", 7, 9, {"m", "yn", "k", "n", "ws", "n", "v", "c", "n"}, true, "Bronze colour, and a magnet pulls it.", ""},
  {"Graphite", 2, 4, {"md", "kg", "k", "n", "n", "n", "l", "s", "n"}, true, "Greasy, light, and draws on paper.", ""},
  {"Tourmaline", 14, 15, {"g", "knebprg", "w", "n", "n", "ny", "lh", "c", "n"}, true, "Long grooved crystals, rounded triangle in cross-section.", ""},
  {"Magnetite", 11, 13, {"md", "k", "k", "n", "s", "n", "v", "c", "n"}, true, "The strongest pull of any common mineral.", ""},
  {"Hematite", 6, 13, {"md", "krgn", "r", "n", "nw", "n", "v", "c", "n"}, true, "Red-brown streak gives it away, even when the rock looks silver.", ""},
  {"Ilmenite", 10, 12, {"md", "k", "kn", "n", "nw", "n", "v", "c", "n"}, true, "Like magnetite, but with little or no pull.", ""},
  {"Goethite, limonite", 4, 11, {"dmp", "nykr", "yn", "n", "n", "n", "h", "cf", "n"}, true, "Rust. Yellow-brown streak.", ""},
  {"Molybdenite", 2, 3, {"m", "gb", "ke", "n", "n", "n", "v", "s", "n"}, true, "Bluish silver flakes, soft, and much heavier than graphite.", ""},
  {"Fluorite", 8, 8, {"g", "vewybgpkn", "w", "n", "n", "nbey", "l", "b", "n"}, true, "Cubes, breaks into eight-sided shapes. Deep purple near radioactive rock.", ""},
  {"Chalcopyrite", 7, 8, {"m", "y", "ke", "n", "n", "n", "h", "c", "n"}, true, "Deeper gold than pyrite and a knife marks it. Tarnishes in rainbow colours.", ""},
  {"Galena", 5, 5, {"m", "g", "k", "n", "n", "n", "v", "b", "n"}, true, "Bright silver cubes, very heavy.", "Contains lead. Wash your hands."},
  {"Sphalerite", 7, 8, {"rgm", "nkyre", "ywn", "n", "n", "no", "h", "b", "n"}, true, "Scratched powder smells of rotten egg.", ""},
  {"Zircon", 15, 15, {"gr", "nrkgywo", "w", "n", "n", "nyo", "hv", "c", "ny"}, true, "Square crystals with pyramid ends. Often a little radioactive.", ""},
  {"Serpentine", 5, 8, {"rdp", "eykgnw", "w", "n", "nw", "ny", "l", "cf", "n"}, true, "Smooth, waxy, mottled green.", "May hold chrysotile asbestos. Don't crush it or breathe the dust."},
  {"Actinolite", 10, 12, {"gp", "eg", "w", "n", "n", "n", "lh", "fb", "n"}, true, "Green blades or needles.", ASB},
  {"Tremolite", 10, 12, {"gp", "wgpen", "w", "n", "n", "noyrb", "l", "fb", "n"}, true, "White to grey blades in marble.", ASB},
  {"Chrysotile asbestos", 5, 6, {"p", "ewgy", "w", "n", "n", "n", "l", "f", "n"}, true, "Silky fibres you can pull apart, in veins through serpentine.", ASB},
  {"Olivine", 13, 14, {"g", "eywn", "w", "n", "n", "n", "lh", "c", "n"}, true, "Green glassy grains.", ""},
  {"Epidote", 12, 13, {"g", "eyk", "wk", "n", "n", "n", "h", "bc", "n"}, true, "Pistachio green.", ""},
  {"Wollastonite", 9, 10, {"gp", "wgp", "w", "n", "n", "nyob", "l", "fb", "n"}, true, "White splintery blades in marble.", ""},
  {"Dolomite", 7, 8, {"gp", "wpgny", "w", "nw", "n", "nrob", "l", "b", "n"}, false, "Like calcite, but only the powder fizzes, and weakly.", ""},
  {"Barite", 6, 7, {"gp", "wybgnr", "w", "n", "n", "nyob", "hv", "b", "n"}, true, "Surprisingly heavy for a pale mineral.", ""},
  {"Spinel", 15, 16, {"g", "kbvrgep", "w", "n", "n", "nr", "h", "c", "n"}, true, "Eight-sided crystals, like two pyramids base to base.", ""},
  {"Rutile", 12, 13, {"mg", "rnk", "nw", "n", "n", "n", "h", "bc", "n"}, true, "Red-brown, very bright, needles or grooved crystals.", ""},
  {"Sillimanite", 13, 15, {"gp", "wgney", "w", "n", "n", "n", "h", "f", "n"}, true, "Fine white to brown needles in gneiss.", ""},
  {"Beryl", 15, 16, {"g", "ebywp", "w", "n", "n", "n", "l", "c", "n"}, true, "Six-sided like apatite, but a knife can't mark it.", ""},
  {"Clinohumite", 12, 12, {"gr", "yonr", "w", "n", "n", "nyo", "lh", "c", "n"}, true, "Yellow to orange grains in marble. Often glows.", ""},
  {"Chlorite", 4, 5, {"pgd", "ek", "we", "n", "n", "n", "l", "s", "n"}, true, "Green flakes that bend but don't spring back.", ""},
  {"Talc", 2, 2, {"pr", "wegp", "w", "n", "n", "n", "l", "s", "n"}, false, "Feels like soap.", ""},
  {"Gypsum", 4, 4, {"gp", "wgnpy", "w", "n", "n", "nybe", "l", "bsf", "n"}, true, "Clear, and a fingernail marks it.", ""},
  {"Wilsonite", 5, 8, {"gdp", "pv", "w", "n", "n", "n", "l", "bc", "n"}, true, "Pink to purple, soft: altered scapolite.", ""},
  {"Uraninite", 10, 12, {"mdr", "kn", "kne", "n", "nw", "n", "v", "c", "y"}, true, "Black cubes or lumps, very heavy. Bright yellow or green crust nearby is a clue.", RAD},
  {"Thorite, uranothorite", 9, 10, {"grd", "knoyer", "ynw", "n", "n", "n", "hv", "c", "y"}, true, "Square crystals, often with a reddish halo in the rock around them.", RAD},
  {"Allanite", 11, 13, {"rgmd", "kn", "nkw", "n", "nw", "n", "h", "c", "ny"}, true, "Black, pitch-like, often with rusty cracks spreading out from it.", RAD},
  {"Euxenite", 11, 13, {"rmg", "kn", "nyr", "n", "n", "n", "v", "c", "y"}, true, "Black with a bright shine on broken faces, in pegmatite.", RAD},
  {"Monazite", 10, 11, {"rg", "nyro", "w", "n", "nw", "n", "v", "bc", "y"}, true, "Small brown to orange tablets in pegmatite.", RAD},
  {"Chabazite", 8, 9, {"g", "wpoyr", "w", "n", "n", "n", "l", "bc", "n"}, true, "Tiny box-like crystals lining cracks.", ""},
  {"Hydrozincite", 4, 5, {"dp", "wg", "w", "ws", "n", "b", "h", "c", "n"}, true, "White crust near zinc ore. Bright bluish white under UV.", ""},
  {"Cerussite", 6, 7, {"grm", "wgk", "w", "nw", "n", "ny", "v", "c", "n"}, true, "Very heavy pale crystals near galena.", "Contains lead. Wash your hands."},
  {"Corundum", 18, 18, {"g", "gbrpnvw", "w", "n", "n", "nro", "h", "c", "n"}, false, "Barrel-shaped crystals. Scratches everything here.", ""},
  {"Kyanite", 9, 14, {"gp", "bwge", "w", "n", "n", "nr", "h", "bf", "n"}, false, "Blue blades. A knife marks them lengthwise but not across.", ""},
  {"Gold", 5, 6, {"m", "y", "y", "n", "n", "n", "v", "c", "n"}, false, "Bends and dents. Same yellow from every angle, even in shade.", ""},
};
static const int COUNT = sizeof LIST / sizeof LIST[0], OUT = 5;
#undef ASB
#undef RAD
inline bool has(const char* s, char c) { return c && strchr(s, c); }
// How badly an answer fits: 0 fits, OUT or more rules it out. Field tests are rough, so near misses cost little.
inline int clash(const Mineral& m, int test, char a) {
  if (!a) return 0;
  if (test == T_HARD) {
    int lo = a == 'f' ? 0 : a == 'c' ? 5 : a == 'k' ? 7 : a == 'g' ? 11 : 14, hi = a == 'f' ? 5 : a == 'c' ? 7 : a == 'k' ? 11 : a == 'g' ? 14 : 20;
    int off = m.lo > hi ? m.lo - hi : lo > m.hi ? lo - m.hi : 0;
    return off == 0 ? 0 : off == 1 ? 1 : off == 2 ? 3 : OUT;
  }
  const char* ok = m.t[test - 1];
  if (has(ok, a)) return 0;
  switch (test) {
    case T_LUSTRE: return a == 'm' || (ok[0] == 'm' && !ok[1]) ? 4 : 1;
    case T_COLOUR: return 2;
    case T_STREAK: return 3;
    case T_VINEGAR: return a == 's' ? OUT : a == 'w' ? 3 : has(ok, 'w') ? 1 : 3;
    case T_MAGNET: return a == 's' ? has(ok, 'w') ? 3 : OUT : a == 'w' ? 2 : has(ok, 's') && !has(ok, 'w') ? OUT : 2;
    case T_UV: return a == 'n' ? 1 : 2;
    case T_WEIGHT: return (a == 'l' && !has(ok, 'h')) || (a == 'v' && !has(ok, 'h')) ? 4 : 2;
    case T_BREAK: return 2;
    case T_GEIGER: return 4;
  }
  return 0;
}
inline int total(const Mineral& m, const char* a) { int t = 0; for (int i = 0; i < T_COUNT; i++) t += clash(m, i, a[i]); return t; }
// The unanswered test that should cut the list down most. -1 when there's nothing left to split.
inline int bestTest(const char* a) {
  int best = -1; float bestLeft = 1e9; int n = 0, at[COUNT]; for (int i = 0; i < COUNT; i++) { at[i] = total(LIST[i], a); n += at[i] < OUT; }
  if (n < 2) return -1;
  for (int t = 0; t < T_COUNT; t++) {
    if (a[t]) continue;
    float left = 0;  // expected number still standing, if the answer is typical for one of them
    for (int i = 0; i < COUNT; i++) { if (at[i] >= OUT) continue; const Mineral& m = LIST[i]; int k = 0; float s = 0; for (const Opt* o = OPT[t]; o->c; o++) if (!clash(m, t, o->c)) { k++; for (int j = 0; j < COUNT; j++) if (at[j] < OUT) { int c = clash(LIST[j], t, o->c); if (at[j] + c < OUT) s += 1.0f / (1 + c); } } if (k) left += s / k; }
    left /= n; if (left < bestLeft) { bestLeft = left; best = t; }
  }
  return bestLeft < n * 0.97f ? best : -1;
}
}  // namespace minerals
