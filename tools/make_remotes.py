#!/usr/bin/env python3
"""Packs a folder of Flipper .ir files into one file for Motherlode's Remote app.

  git clone --depth 1 https://github.com/Lucaslhm/Flipper-IRDB
  python3 make_remotes.py Flipper-IRDB remotes.mlr      then copy remotes.mlr to /ir on the SD card

Raw recordings of common signal types are turned back into clean codes, damaged and duplicate remotes are left out, and
_Converted_/CSV is skipped: those files are all labelled NECext whatever they really were, so most can't work.
"""
import collections, datetime, os, re, struct, sys, unicodedata

CATS = [("TVs", ["TVs", "Universal_TV_Remotes"]), ("TV boxes, streaming", ["Cable_Boxes", "Streaming_Devices", "DVB-T", "TV_Tuner", "Multimedia"]),
        ("Sound", ["Audio_and_Video_Receivers", "SoundBars", "Speakers", "CD_Players", "MiniDisc"]), ("DVD, Blu-ray, VCR", ["Blu-Ray", "DVD_Players", "VCR", "Laserdisc"]),
        ("Projectors", ["Projectors", "Whiteboards"]), ("Air conditioners", ["ACs"]), ("Fans, heat, air", ["Fans", "Heaters", "Humidifiers", "Fireplaces", "Air_Purifiers"]),
        ("Lights", ["LED_Lighting"]), ("Monitors, signs", ["Monitors", "Touchscreen_Displays", "Digital_Signs", "Picture_Frames", "Videoconferencing"]),
        ("Car", ["Car_Multimedia", "Head_Units"]), ("Cameras", ["Cameras", "CCTV"]), ("Toys, games", ["Toys", "Consoles"]), ("Everything else", []), ("Older, type unknown", [])]
OTHER, OLD = len(CATS) - 2, len(CATS) - 1
PROTO = {p: i + 1 for i, p in enumerate(["NEC", "NECext", "Samsung32", "SIRC", "SIRC15", "SIRC20", "RC5", "RC5X", "RC6", "Kaseikyo", "RCA", "Pioneer", "NEC42", "NEC42ext"])}
(POWER, VUP, VDN, MUTE, CUP, CDN, UP, DOWN, LEFT, RIGHT, OK, HOME, BACK, INPUT, MENU, ON, OFF), DIGIT = range(1, 18), 20
NAMES = {POWER: "power pwr poweronoff onoff powertoggle togglepower powerbutton powerbtn standby stby powerstandby standbyon onstandby tvpower powertv poweronstandby standbyonoff onoffstandby",
         VUP: "volup volumeup vol+ volume+ volplus vup vol+up volumeplus +vol volu tvvolup tvvolumeup volinc", VDN: "voldn voldown volumedown volumedn vol- volume- volminus vdn vdown volumeminus -vol vold tvvoldn tvvolumedown voldec",
         MUTE: "mute muting mutetoggle muteonoff mutetv volmute audiomute", CUP: "chnext chup channelup ch+ channel+ chan+ chanup chplus prog+ p+ pr+ progup programup pup cup channelplus programmeup chu",
         CDN: "chprev chdn chdown channeldown channeldn ch- channel- chan- chandown chminus prog- p- pr- progdown programdown pdown pdn cdn channelminus programmedown chd",
         UP: "up arrowup cursorup navup upcursor uparrow menuup dpadup curup joystickup", DOWN: "down dn arrowdown cursordown navdown downarrow menudown dpaddown curdown dwn joystickdown", LEFT: "left arrowleft cursorleft navleft leftarrow menuleft dpadleft curleft lft joystickleft",
         RIGHT: "right arrowright cursorright navright rightarrow menuright dpadright curright rght joystickright", OK: "ok enter select okenter enterok selectok okselect navok confirm menuselect cursorenter ent sel arrowok center",
         HOME: "home homemenu smarthub smart homepage homesmart vieralink", BACK: "back return backreturn returnback exitback exit", INPUT: "input source inputselect sourceselect tvav avtv tvvideo inputsource sources inputs av inp src inputtoggle tvinput",
         MENU: "menu setup mainmenu", ON: "poweron on pwron discreteon poweronly", OFF: "poweroff off pwroff discreteoff"}
FUNC = {n: f for f, ns in NAMES.items() for n in ns.split()}


def func(name):
    k = re.sub(r"[^a-z0-9+-]", "", name.lower().replace("key_", ""))
    if re.fullmatch(r"(digit|num|number|btn|key)?\d", k): return DIGIT + int(k[-1])
    return FUNC.get(k) or FUNC.get(re.sub(r"[+-]", "", k)) or 0


def near(x, v, tol=0.27): return abs(x - v) <= max(v * tol, 170)


def frames(d):  # cut a recording into bursts at the long gaps
    out, cur = [], []
    for i, x in enumerate(d):
        if i & 1 and x > 7000: out.append(cur); cur = []
        else: cur.append(x)
    if cur: out.append(cur)
    return [f for f in out if f]


def distance(f, mark, zero, one):
    bits = []
    for i in range(0, len(f) - 1, 2):
        if not near(f[i], mark, .5): return None
        if near(f[i + 1], one, .25): bits.append(1)
        elif near(f[i + 1], zero, .5): bits.append(0)
        else: return None
    return bits if near(f[-1], mark, .5) and len(f) & 1 else None


def halves(f, unit):  # Manchester: a list of on/off half bits
    h = []
    for i, x in enumerate(f):
        n = round(x / unit)
        if n < 1 or n > 6 or abs(x - n * unit) > unit * .42: return None
        h += [1 - (i & 1)] * n
    return h


num = lambda b: sum(v << i for i, v in enumerate(b))


def one(f):
    """One burst -> (protocol, address, command), or None if it isn't cleanly one we know."""
    if len(f) == 67 and near(f[0], 9000, .15) and near(f[1], 4500, .15):
        b = distance(f[2:], 560, 560, 1690)
        if b:
            v = num(b); a, c = v & 0xFFFF, v >> 16
            ones = [x for x in f[3::2] if x > 1000]; inv = (a >> 8) ^ (a & 255) == 255 and (c >> 8) ^ (c & 255) == 255
            if f[0] < 8750 and ones and sum(ones) / len(ones) < 1590: return ("Pioneer", a & 255, c & 255) if inv else None  # slightly quicker than NEC
            return ("NEC", a & 255, c & 255) if (a >> 8) ^ (a & 255) == 255 and (c >> 8) ^ (c & 255) == 255 else ("NECext", a, c)
    if len(f) == 67 and near(f[0], 4500, .12) and near(f[1], 4500, .12):
        b = distance(f[2:], 550, 550, 1650)
        if b:
            v = num(b); a, a2, c, c2 = v & 255, v >> 8 & 255, v >> 16 & 255, v >> 24
            if a == a2 and c ^ c2 == 255: return "Samsung32", a, c
    if len(f) == 99 and near(f[0], 3456, .15) and near(f[1], 1728, .15):
        b = distance(f[2:], 432, 432, 1296)
        if b:
            d = [num(b[i:i + 8]) for i in range(0, 48, 8)]; p = d[0] ^ d[1]; p = (p ^ p >> 4) & 15
            if d[2] & 15 == p and d[5] == d[2] ^ d[3] ^ d[4]: return "Kaseikyo", (d[4] >> 6) << 24 | d[1] << 16 | d[0] << 8 | (d[2] >> 4) << 4 | d[3] & 15, d[3] >> 4 | (d[4] & 63) << 4
    if len(f) in (25, 31, 41) and near(f[0], 2400, .15) and all(near(x, 600, .4) for x in f[1::2]):
        b = [1 if x > 900 else 0 for x in f[2::2]]
        if all(near(x, 1200 if v else 600, .3) for x, v in zip(f[2::2], b)): return {12: "SIRC", 15: "SIRC15", 20: "SIRC20"}[len(b)], num(b[7:]), num(b[:7])
    if near(f[0], 2666, .12) and len(f) > 10:
        h = halves([f[1]] + f[2:], 444) if near(f[1], 889, .3) else None
        if h:
            h = [1 - x for x in h[2:]]; h += [0] * (44 - len(h)) if len(h) >= 42 else []
            if len(h) == 44 and h[:8] == [1, 0, 0, 1, 0, 1, 0, 1] and h[8] == h[9] != h[10] == h[11]:
                b = [h[i] for i in range(12, 44, 2)]
                if all(h[i] != h[i + 1] for i in range(12, 44, 2)): v = int("".join(map(str, b)), 2); return "RC6", v >> 8, v & 255
    h = halves(f, 889) if len(f) > 8 and f[0] < 2300 else None
    if h:
        h = [0] + h; h += [0] * (28 - len(h)) if len(h) == 27 else []
        if len(h) == 28 and all(h[i] != h[i + 1] for i in range(0, 28, 2)):
            b = [h[i + 1] for i in range(0, 28, 2)]; v = int("".join(map(str, b)), 2)
            return ("RC5" if b[1] else "RC5X"), v >> 6 & 31, v & 63 | (0 if b[1] else 64)
    return None


def clean(khz, d):
    if not 34 <= khz <= 42: return None
    fs = frames(d); s = one(fs[0]) if fs else None
    if not s: return None
    for f in fs[1:]:
        if one(f) != s and not (s[0].startswith("NEC") and len(f) == 3 and near(f[0], 9000, .15) and near(f[1], 2250, .2)): return None
    if s[0].startswith("SIRC") and len(fs) < 1: return None
    return s


def quantise(d):  # group the times: a recording really only has a handful of different ones
    d = [min(max(x, 40), 200000) for x in d]; groups = []
    for x in sorted(set(d)):
        if groups and x <= groups[-1][0] * 1.22 + 40: groups[-1].append(x)
        else: groups.append([x])
    if len(groups) > 16: return None
    n = collections.Counter(d); mid = {}
    for i, g in enumerate(groups):
        for x in g: mid[x] = i
    return [round(sum(x * n[x] for x in g) / sum(n[x] for x in g) / 4) for g in groups], [mid[x] for x in d]


def pack(sig):
    if sig[0] != "raw": return struct.pack("<BII", PROTO[sig[0]], sig[1] & 0xFFFFFFFF, sig[2] & 0xFFFFFFFF)
    _, khz, levels, idx = sig; idx = list(idx)
    out = struct.pack("<BBHB", 0, khz, len(idx), len(levels)) + struct.pack(f"<{len(levels)}H", *levels)
    if len(idx) & 1: idx.append(0)
    return out + bytes(a | b << 4 for a, b in zip(idx[::2], idx[1::2]))


text = lambda s: re.sub(r"[\s|]+", " ", "".join(c for c in unicodedata.normalize("NFKD", s.replace("_", " ")) if 32 <= ord(c) < 127)).strip()
key = lambda s: re.sub(r"[^a-z0-9]", "", s.lower())
stats = collections.Counter()


def read(path):
    out, b = [], None
    def done():
        if not b or "name" not in b: return
        try:
            if b.get("type") == "raw":
                d = [int(x) for x in b["data"].split()][:1200]; khz = round(int(b["frequency"]) / 1000)
                if len(d) < 7 or not 20 <= khz <= 60: stats["bad"] += 1; return
                s = clean(khz, d)
                if s: stats["cleaned"] += 1
                else:
                    q = quantise(d)
                    if not q: stats["bad"] += 1; return
                    s = ("raw", khz, tuple(q[0]), tuple(q[1])); stats["raw"] += 1
            else:
                le = lambda v: sum(int(x, 16) << 8 * i for i, x in enumerate(v.split()[:4]))
                s = (b["protocol"], le(b["address"]), le(b["command"]))
                if s[0] not in PROTO: stats["proto " + s[0]] += 1; return
                stats["parsed"] += 1
        except (KeyError, ValueError): stats["bad"] += 1; return
        n = text(b["name"])[:20] or "?"; out.append((func(n), n, s))
    for l in open(path, encoding="utf-8", errors="replace"):
        l = l.strip()
        if l.startswith("name:"): done(); b = {"name": l[5:].strip()}
        elif b is not None and ":" in l and not l.startswith("#"): k, v = l.split(":", 1); b[k.strip()] = v.strip()
    done()
    return out


def guess(model, btns):  # the older collections don't say what kind of thing each remote is for
    m = " " + model.lower() + " "
    for c, w in ((4, r"projector|beamer"), (3, r"vcr|dvd|blu-?ray|laser ?disc|\bld\b|\bbd|dmr|dmp|video cassette|\bvtr"), (1, r"satellite|\bsat\b|cable|dvb|receiver box|decoder|\bstb\b|\bdss\b|\bdvr\b|tivo"), (2, r"receiver|\bcd\b|\bcd-|amp\b|amplifier|tuner|audio|tape|cassette|\bavr|sound|preamp|minidisc|\brx-|\bhtb|stereo|surround|hi-?fi"), (5, r"air ?con|\bac\b|climate"), (0, r"\btv\b|tv\d|\w+tv\b|plasma|\blcd\b|\bled\b|bravia|viera|television")):
        if re.search(w, m): return c
    f = {b[0] for b in btns}; names = " ".join(b[1].lower() for b in btns)
    if re.search(r"dvd|eject|open", names) and not {CUP, CDN} <= f: return 3
    if re.search(r"phono|tuner|\bcd\b|surround|\bdsp", names): return 2
    if {VUP, VDN, CUP, CDN} <= f and re.search(r"text|picture|hdmi|aspect|sleep|format", names) and not re.search(r"\bepg\b|guide|\bdvr\b|rewind|\brew", names): return 0
    return None


def main(src, dst):
    where = {f: i for i, (_, fs) in enumerate(CATS) for f in fs}; brands, show, rem, seen = {}, {}, [], set()
    paths = sorted(os.path.relpath(os.path.join(r, f), src) for r, _, fs in os.walk(src) for f in fs if f.endswith(".ir"))
    known = collections.defaultdict(set)  # (brand, protocol, address) -> kind of device
    for old in (False, True):
        for p in paths:
            x = p.split(os.sep)
            if (x[0] == "_Converted_") != old or (old and (len(x) < 5 or x[1] == "CSV")) or "power_off" in p.lower() or "universal_power" in p.lower(): continue
            b = x[3] if old else x[1] if len(x) > 2 else "Generic"; b = text(b); model = text(" ".join(x[4 if old else 2 if len(x) > 2 else 1:])[:-3]); k = key(b) or "generic"
            if model.lower().startswith(b.lower() + " "): model = model[len(b) + 1:]
            if not old or k not in show: show.setdefault(k, b if not b.isupper() or len(b) < 5 else b.title())
            btns = read(os.path.join(src, p)); same = set(); btns = [t for t in btns if not ((t[1], t[2]) in same or same.add((t[1], t[2])))][:250]
            if not btns: stats["empty"] += 1; continue
            sig = (k, frozenset(t[2] for t in btns))
            if sig in seen: stats["duplicates"] += 1; continue
            seen.add(sig); dev = {(k, t[2][0], t[2][1]) for t in btns if t[2][0] != "raw"}
            if old:
                hits = collections.Counter(c for d in dev for c in known[d]); c = guess(model, btns); c = c if c is not None else hits.most_common(1)[0][0] if len(hits) == 1 else OLD
            else:
                c = where.get(x[0], OTHER)
                for d in dev: known[d].add(c)
            rem.append((c, k, old, model[:38] or "Remote", btns))
    rem.sort(key=lambda r: (r[0], show[r[1]].lower(), r[1], r[2], r[3].lower()))
    head = 32 + len(CATS) * 40; data = bytearray(head); sigs, idx, rec = {}, bytearray(), []
    for r in rem:
        off = len(data); pos = []
        for f, n, s in r[4]: data += bytes([f, len(n)]) + n.encode(); pos.append(len(data)); data += pack(s)
        rec.append((off, pos))
    ipos = []
    for r, (off, _) in zip(rem, rec): b = show[r[1]][:24].encode(); m = r[3].encode(); ipos.append(len(idx)); idx += struct.pack("<IBB", off, len(r[4]), r[0]) + bytes([len(b)]) + b + bytes([len(m)]) + m
    base = len(data); data += idx; ipos = [base + p for p in ipos] + [len(data)]; cats = []
    for c in range(len(CATS)):
        at = [i for i, r in enumerate(rem) if r[0] == c]; table, n = bytearray(), 0; i = at[0] if at else 0
        while at and i <= at[-1]:
            j = i
            while j <= at[-1] and rem[j][1] == rem[i][1]: j += 1
            use = collections.defaultdict(list)  # each different power code, most common first, with the fullest remote that has it
            for q in range(i, j):
                got = False
                for want in (POWER, OFF, ON):
                    for (f, _, s), pos in zip(rem[q][4], rec[q][1]):
                        if f == want and not got: use[s].append((q, pos)); got = want != POWER or got; got = True
            order = sorted(use.items(), key=lambda t: (-sum(1 if rem[q][2] else 3 for q, _ in t[1]), min(q for q, _ in t[1])))[:400]; po = len(data)
            for s, l in order: q, pos = max(l, key=lambda t: (len({b[0] for b in rem[t[0]][4]} - {0}), -len(rem[t[0]][4]))); data += struct.pack("<II", pos, ipos[q])
            nm = show[rem[i][1]][:24].encode(); table += struct.pack("<IIIHHB", ipos[i], ipos[j], po, len(order), j - i, len(nm)) + nm; n += 1; i = j
        cats.append((c, ipos[at[0]] if at else base, ipos[at[-1] + 1] if at else base, len(data), n)); data += table
    data[:32] = b"MLIR1\n\0\0" + struct.pack("<IIIIII", int(datetime.date.today().strftime("%Y%m%d")), len(rem), base, ipos[-1], len(CATS), len(data))
    for c, a, b, t, n in cats: data[32 + c * 40:72 + c * 40] = struct.pack("<24sIIII", CATS[c][0].encode(), a, b, t, n)
    open(dst, "wb").write(data)
    print(f"{len(rem)} remotes, {sum(len(r[4]) for r in rem)} buttons, {len({r[1] for r in rem})} brands, {len(data)/1e6:.1f} MB"); print(dict(stats))
    for c, *_r in cats: print(f"  {CATS[c][0]:22} {sum(r[0] == c for r in rem):5} remotes {_r[-1]:4} brands")
    return rem


if __name__ == "__main__":
    if len(sys.argv) != 3: sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
