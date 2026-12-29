#!/usr/bin/env python3
"""Face AI: a little face for a 480x320 Pi screen, with the brain on another computer.
Type to talk, Enter to send, tap the face to poke it, tap the text for the next page.
/new forgets the chat, Esc quits. A Cardputer running Motherlode can use it from anywhere on the WiFi (Pi Face app). Settings: config.json next to this file.
--fb draws straight on the SPI screen with no desktop running, --window opens a normal window."""
import codecs, fcntl, glob, hmac, http.server, json, math, os, queue, random, re, select, shutil, socket, struct, subprocess, sys
import termios, threading, time, tty
import urllib.error, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
CONF = os.path.join(HERE, "config.json")
DEFAULTS = {
    "name": "Bidule",
    "backend": "ollama",                           # "ollama" or "claude"
    "ollama_url": "http://localhost:11434",
    "ollama_backup_url": "",  # tried when the name does not answer
    "ollama_model": "qwen2.5:7b",                  # empty = first model installed
    "claude_model": "claude-haiku-5-5",
    "claude_key": "",
    "speak": False,                                # needs espeak-ng and a speaker
    "sleep_after_minutes": 5,
    "personality": "Friendly, funny and a bit cheeky.",
    "remote": True,                                # let a Cardputer on the same WiFi use it
    "remote_pin": "",                              # made up on the first run, shown on this screen when asked for
}
MOODS = ["happy", "neutral", "love", "surprised", "sad", "angry", "wink", "confused"]


def load_config():
    cfg = dict(DEFAULTS)
    if os.path.exists(CONF):
        with open(CONF) as f:
            cfg.update(json.load(f))
    else:
        save_config(cfg)
    if cfg["remote"] and not cfg["remote_pin"]:
        cfg["remote_pin"] = "%06d" % random.SystemRandom().randrange(10 ** 6)
        save_config(cfg)
    return cfg


def save_config(cfg):
    with open(os.open(CONF, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), "w") as f:
        json.dump(cfg, f, indent=2)
    os.chmod(CONF, 0o600)


# ---------- remote: the Pi Face app on a Cardputer ----------
class Remote:
    """GET /state, POST /ask /say /mood /poke, all with an X-Pin header. Web threads only touch the queue and self.state."""
    PORT = 8765

    def __init__(self, cfg):
        self.pin, self.name = str(cfg["remote_pin"]), cfg["name"]
        self.queue, self.state = queue.Queue(20), {}
        self.lock, self.wrong, self.until = threading.Lock(), 0, 0

    def check(self, pin):
        """200 = fine, 401 = wrong or missing, 429 = too many wrong ones."""
        with self.lock:
            now = time.time()
            if now < self.until:
                return 429
            if pin and hmac.compare_digest(pin.encode(), self.pin.encode()):
                self.wrong = 0
                return 200
            if pin:
                self.wrong += 1
                if self.wrong >= 8:
                    self.wrong, self.until = 0, now + 60
            return 401

    def put(self, what, data=None):
        try:
            self.queue.put_nowait((what, data))
            return True
        except queue.Full:
            return False

    def start(self):
        remote = self

        class Handler(http.server.BaseHTTPRequestHandler):
            timeout = 5

            def log_message(self, *a):
                pass

            def reply(self, code, body):
                raw = json.dumps(body).encode()
                self.send_response(code)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(raw)))
                self.end_headers()
                self.wfile.write(raw)

            def allowed(self):
                code = remote.check(self.headers.get("X-Pin", ""))
                if code != 200:
                    if code == 401:
                        remote.put("pin")
                    self.reply(code, {"error": "pin"})
                return code == 200

            def do_GET(self):
                if self.path != "/state":
                    return self.reply(404, {})
                if self.allowed():
                    self.reply(200, remote.state)

            def do_POST(self):
                what = self.path.strip("/")
                try:
                    size = int(self.headers.get("Content-Length") or 0)
                    if not 0 <= size <= 4000:
                        return self.reply(413, {})
                    raw = self.rfile.read(size)
                    if not self.allowed():
                        return
                    data = json.loads(raw or b"{}")
                    if what not in ("ask", "say", "mood", "poke") or not isinstance(data, dict):
                        return self.reply(404, {})
                    ok = remote.put(what, data)
                    self.reply(200 if ok else 503, remote.state if ok else {"error": "busy"})
                except (ValueError, OSError):
                    self.reply(400, {"error": "bad request"})

        try:
            server = http.server.ThreadingHTTPServer(("0.0.0.0", self.PORT), Handler)
        except OSError as e:
            return print("remote is off:", e)
        server.daemon_threads = True
        threading.Thread(target=server.serve_forever, daemon=True).start()
        threading.Thread(target=self.beacon, daemon=True).start()
        print("remote is on, port", self.PORT)

    def beacon(self):
        """Answers "motherlode?" shouted on the network, so nobody has to type an address."""
        try:
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.bind(("0.0.0.0", self.PORT))
        except OSError:
            return
        while True:
            try:
                data, who = s.recvfrom(64)
                if data == b"motherlode?":
                    s.sendto(b"face! " + self.name.encode()[:40], who)
            except OSError:
                time.sleep(1)


# ---------- brain ----------
class Brain:
    def __init__(self, cfg):
        self.cfg, self.history, self.out = cfg, [], queue.Queue()
        self.model = cfg["ollama_model"]
        self.system = (
            f"You are {cfg['name']}, a small desk assistant with an animated face on a tiny screen. "
            f"{cfg['personality']} Start every reply with exactly one mood tag from: "
            + " ".join(f"[{m}]" for m in MOODS)
            + ", brackets included, like this: [happy] Hi there! Pick the mood that fits what was said. "
            "Then answer in plain text, at most 50 words unless asked for more. No markdown, no emoji. "
            "Reply in the language the person uses (English or Quebec French). "
            "If you are not sure about something, say so.")

    def base(self):
        urls = [u.rstrip("/") for u in (self.cfg["ollama_url"], self.cfg["ollama_backup_url"]) if u]
        for u in urls:
            try:
                urllib.request.urlopen(u + "/api/version", timeout=5).read()
                return u
            except urllib.error.HTTPError:
                return u
            except OSError:
                pass
        return urls[0]                                     # let the real call report the error

    def warm_up(self):
        """Load the model ahead of time: the first load can take minutes."""
        def go():
            try:
                self._post(self.base() + "/api/generate",
                           {"model": self.model, "keep_alive": "30m"}).read()
            except Exception:
                pass                                       # asking will show the real error
        if self.cfg["backend"] == "ollama" and self.model:
            threading.Thread(target=go, daemon=True).start()

    def ask(self, text):
        self.history.append({"role": "user", "content": text})
        threading.Thread(target=self._run, daemon=True).start()

    def _post(self, url, body, headers=None):
        req = urllib.request.Request(url, json.dumps(body).encode(),
                                     {"content-type": "application/json", **(headers or {})})
        return urllib.request.urlopen(req, timeout=300)

    def _run(self):
        try:
            text = self._claude() if self.cfg["backend"] == "claude" else self._ollama()
            text = re.sub(r"<think>.*?</think>", "", text, flags=re.S).strip()
            if not text:
                raise RuntimeError("The AI sent back an empty answer.")
            self.history.append({"role": "assistant", "content": text})
            self.history = self.history[-12:]
            self.out.put(("reply", text))
        except urllib.error.HTTPError as e:
            self._fail(f"The AI said no: error {e.code}. {e.read(200).decode(errors='replace')}")
        except (urllib.error.URLError, TimeoutError, OSError) as e:
            where = "Claude" if self.cfg["backend"] == "claude" else self.cfg["ollama_url"]
            self._fail(f"I can't reach my brain at {where}. ({getattr(e, 'reason', e)})")
        except Exception as e:
            self._fail(str(e))

    def _fail(self, msg):
        if self.history and self.history[-1]["role"] == "user":
            self.history.pop()
        self.out.put(("error", msg))

    def _ollama(self):
        base = self.base()
        if not self.model:
            with urllib.request.urlopen(base + "/api/tags", timeout=10) as r:
                models = [m["name"] for m in json.load(r)["models"] if "embed" not in m["name"]]
            if not models:
                raise RuntimeError("Ollama has no model yet. On the PC run: ollama pull llama3.2")
            self.model = models[0]
        with self._post(base + "/api/chat", {
                "model": self.model, "stream": False, "keep_alive": "30m",
                "messages": [{"role": "system", "content": self.system}] + self.history}) as r:
            return json.load(r)["message"]["content"]

    def _claude(self):
        if not self.cfg["claude_key"]:
            raise RuntimeError("Put your Claude API key in config.json first.")
        while self.history and self.history[0]["role"] != "user":
            self.history.pop(0)
        with self._post("https://api.anthropic.com/v1/messages", {
                "model": self.cfg["claude_model"], "max_tokens": 1000,
                "system": self.system, "messages": self.history},
                {"x-api-key": self.cfg["claude_key"], "anthropic-version": "2023-06-01"}) as r:
            return "".join(b.get("text", "") for b in json.load(r)["content"])


def split_mood(text):
    bare = re.match(r"[\s\W]*(%s)\b[\s\])*:,.-]*" % "|".join(MOODS), text)   # small models forget the brackets
    if bare:
        text = f"[{bare[1]}] " + text[bare.end():]
    tags = re.findall(r"\[(\w+)\]", text)
    mood = next((t.lower() for t in tags if t.lower() in MOODS), "neutral")
    text = re.sub(r"^(\s*\[\w+\])+", "", text)             # models invent tags too, like [joke]
    text = re.sub(r"\[(%s)\]\s*" % "|".join(MOODS), "", text, flags=re.I)
    return mood, re.sub(r"\s+", " ", text.replace("*", "")).strip()


# ---------- face ----------
W, H, FACE_H = 480, 320, 200
BG, INK, DIM = (10, 14, 24), (235, 240, 250), (120, 135, 160)
COLOR = {"happy": (255, 205, 60), "neutral": (90, 200, 255), "love": (255, 120, 170),
         "surprised": (255, 170, 70), "sad": (100, 140, 255), "angry": (255, 90, 80),
         "wink": (120, 230, 150), "confused": (190, 150, 255), "thinking": (190, 150, 255),
         "listening": (120, 230, 150), "sleep": (90, 105, 140)}


def draw_face(pg, s, mood, t, blink, look, talk):
    """Eyes and mouth only, big and simple. talk is 0..1 mouth opening."""
    s.fill(BG, (0, 0, W, FACE_H))
    c = COLOR[mood]
    cx, ey, my = W // 2, 78, 150
    lx, ly = int(look[0] * 12), int(look[1] * 8)
    eyes = (cx - 85, cx + 85)

    def arc(x, y, w, h, up, th=11):
        pts = []
        for i in range(25):
            a = math.pi * i / 24
            pts.append((x - w * math.cos(a), y + (-h if up else h) * math.sin(a)))
        pg.draw.lines(s, c, False, pts, th)
        for p in pts:
            pg.draw.circle(s, c, p, th // 2)

    def pill(x, y, w, h):
        pg.draw.rect(s, c, (x - w // 2, y - h // 2, w, h), border_radius=min(w, h) // 2)

    def heart(x, y, r):
        pg.draw.circle(s, c, (x - r // 2, y - r // 4), r * 6 // 10)
        pg.draw.circle(s, c, (x + r // 2, y - r // 4), r * 6 // 10)
        pg.draw.polygon(s, c, [(x - r, y + r // 10), (x + r, y + r // 10), (x, y + r * 12 // 10)])

    for i, x in enumerate(eyes):
        x, y = x + lx, ey + ly
        if mood == "sleep":
            arc(x, y, 28, 12, False)
        elif mood == "love":
            heart(x, y - 4, 28 + int(3 * math.sin(t * 5)))
        elif blink or (mood == "wink" and i == 1):
            pill(x, y, 56, 11)
        elif mood == "happy":
            arc(x, y + 12, 28, 30, True)
        elif mood == "surprised":
            pg.draw.circle(s, c, (x, y), 36)
            pg.draw.circle(s, BG, (x, y), 24)
        elif mood == "thinking":
            pill(x + 8, y - 10, 42, 48)
        elif mood == "confused":
            pill(x, y, 46, 66 if i else 34)
        else:
            pill(x, y, 46, 66)
            if mood in ("angry", "sad"):       # slanted lid cut out of the eye
                inner, outer = (22, -6) if mood == "angry" else (-6, 22)
                a, b = (outer, inner) if i == 0 else (inner, outer)
                pg.draw.polygon(s, BG, [(x - 30, y - 40), (x + 30, y - 40),
                                        (x + 30, y - 33 + b), (x - 30, y - 33 + a)])
    if talk > 0.05:
        pill(cx, my, 74, 12 + int(34 * talk))
    elif mood in ("happy", "love", "wink"):
        arc(cx, my - 10, 48, 28, False)
    elif mood in ("sad", "angry"):
        arc(cx, my + 14, 42, 22, True)
    elif mood == "surprised":
        pg.draw.circle(s, c, (cx, my), 18, 9)
    elif mood == "confused":
        pts = [(cx - 44 + i * 4, my + 8 * math.sin(i * .85)) for i in range(23)]
        pg.draw.lines(s, c, False, pts, 9)
    elif mood == "thinking":
        for i in range(3):
            pg.draw.circle(s, c, (cx - 34 + i * 34, my), 11 if int(t * 3) % 3 == i else 6)
    elif mood == "sleep":
        pill(cx, my, 26, 9)
    elif mood == "listening":
        arc(cx, my - 6, 30, 14, False)
    else:
        pill(cx, my, 64, 10)


def wrap(font, text, width):
    lines, cur = [], ""
    for word in text.split():
        while font.size(word)[0] > width:                 # very long word or link
            n = len(word)
            while font.size(word[:n])[0] > width:
                n -= 1
            if cur:
                lines.append(cur)
                cur = ""
            lines.append(word[:n])
            word = word[n:]
        trial = (cur + " " + word).strip()
        if font.size(trial)[0] <= width:
            cur = trial
        else:
            lines.append(cur)
            cur = word
    return lines + [cur] if cur else lines


class App:
    LINES = 3

    def __init__(self, pg, cfg, screen, present=None):
        self.present = present or pg.display.flip
        self.pg, self.cfg, self.screen, self.brain = pg, cfg, screen, Brain(cfg)
        self.font, self.small = pg.font.Font(None, 28), pg.font.Font(None, 22)
        self.typed, self.mood, self.busy = "", "happy", False
        self.pages, self.page, self.page_at, self.shown = [], 0, 0, 0
        self.last_use = self.mood_until = time.time()
        self.next_blink, self.look, self.next_look = time.time() + 3, (0, 0), 0
        self.last_key, self.voice = None, None
        self.text, self.remote = "", None
        if cfg.get("remote"):
            self.remote = Remote(cfg)
            self.remote.start()
        self.brain.warm_up()
        self.say(f"Hi, I'm {cfg['name']}! Type something and press Enter.")

    def say(self, text, mood="happy"):
        self.text = text
        lines = wrap(self.font, text, W - 24)
        self.pages = [lines[i:i + self.LINES] for i in range(0, len(lines), self.LINES)] or [[""]]
        self.page, self.shown, self.page_at = 0, 0, time.time()
        self.mood, self.mood_until = mood, time.time() + 20
        if self.cfg["speak"] and shutil.which("espeak-ng"):
            if self.voice and self.voice.poll() is None:
                self.voice.terminate()
            self.voice = subprocess.Popen(["espeak-ng", "--", text],
                                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def next_page(self):
        if self.page < len(self.pages) - 1:
            self.page, self.shown, self.page_at = self.page + 1, 0, time.time()
            return True
        return False

    def send(self):
        text, self.typed = self.typed.strip(), ""
        if not text or self.busy:
            return
        if text == "/new":
            self.brain.history.clear()
            return self.say("Okay, clean slate!")
        self.busy = True
        self.brain.ask(text)

    def from_remote(self):
        while not self.remote.queue.empty():
            what, data = self.remote.queue.get()
            if what == "pin":                              # only someone who can see this screen gets in
                if not self.busy and not self.text.startswith("Cardputer PIN"):
                    self.say(f"Cardputer PIN: {self.remote.pin}", "wink")
                self.last_use = time.time()
                continue
            text = " ".join(str(data.get("text", "")).split())[:500]
            self.last_use = time.time()
            if what == "poke":
                self.poke()
            elif what == "mood" and data.get("mood") in MOODS:
                self.mood, self.mood_until = data["mood"], time.time() + 20
            elif what == "say" and text:
                self.say(text, data["mood"] if data.get("mood") in MOODS else "happy")
            elif what == "ask" and text and not self.busy:
                self.typed, keep = text, self.typed        # don't lose what's half typed here
                self.send()
                self.typed = keep
        text = "" if self.text.startswith("Cardputer PIN") else self.text
        self.remote.state = {"name": self.cfg["name"], "mood": self.now_mood(), "busy": self.busy, "text": text}

    def now_mood(self):
        if self.asleep():
            return "sleep"
        return self.mood if time.time() < self.mood_until else "neutral"

    def poke(self):
        self.mood = random.choice(["surprised", "wink", "love", "happy", "confused"])
        self.mood_until = time.time() + 3

    def event(self, e):
        pg = self.pg
        if e.type == pg.QUIT or (e.type == pg.KEYDOWN and e.key == pg.K_ESCAPE):
            return False
        if e.type in (pg.KEYDOWN, pg.TEXTINPUT, pg.MOUSEBUTTONDOWN):
            asleep, self.last_use = self.asleep(), time.time()
            if asleep and e.type == pg.MOUSEBUTTONDOWN:
                self.mood, self.mood_until = "surprised", time.time() + 2
                self.brain.warm_up()
                return True
        if e.type == pg.TEXTINPUT and len(self.typed) < 500:
            self.typed += e.text
        elif e.type == pg.KEYDOWN and e.key == pg.K_BACKSPACE:
            self.typed = self.typed[:-1]
        elif e.type == pg.KEYDOWN and e.key in (pg.K_RETURN, pg.K_KP_ENTER):
            self.send()
        elif e.type == pg.MOUSEBUTTONDOWN:
            if e.pos[1] < FACE_H:
                self.poke()
            elif not self.next_page():
                self.page, self.shown, self.page_at = 0, 0, time.time()
        return True

    def asleep(self):
        return not self.busy and time.time() - self.last_use > self.cfg["sleep_after_minutes"] * 60

    def update(self):
        if self.remote:
            self.from_remote()
        now = time.time()
        while not self.brain.out.empty():
            kind, text = self.brain.out.get()
            self.busy, self.last_use = False, now
            if kind == "reply":
                mood, text = split_mood(text)
                self.say(text, mood)
            else:
                self.say(text, "sad")
        total = sum(len(l) for l in self.pages[self.page])
        if self.shown < total:
            self.shown = min(total, int((now - self.page_at) * 35))
        elif now - self.page_at > total / 35 + 4:
            self.next_page()
        if now > self.next_blink + .15:
            self.next_blink = now + random.uniform(2, 6)
        if now > self.next_look:
            self.look = random.choice([(0, 0), (0, 0), (-1, 0), (1, 0), (0, -1), (.6, .6)])
            self.next_look = now + random.uniform(1.5, 4)
        return self.shown < total

    def draw(self, talking):
        now = time.time()
        if self.busy:
            mood = "thinking"
        elif self.asleep():
            mood = "sleep"
        elif self.typed:
            mood = "listening"
        elif now < self.mood_until:
            mood = self.mood
        else:
            mood = "neutral"
        blink = now > self.next_blink
        talk = (int(now * 8) % 3) / 2 if talking and not self.busy else 0
        look = (0, 0) if mood == "sleep" else (0, .5) if mood == "listening" else self.look
        anim = int(now * 3) if mood == "thinking" else int(now * 6) if mood == "love" else 0
        key = (mood, blink, talk, look, anim, self.typed, self.page, self.shown,
               id(self.pages), bool(self.typed) and int(now * 2) % 2)
        if key == self.last_key:                          # nothing moved: leave the slow screen alone
            return
        self.last_key = key
        s = self.screen
        draw_face(self.pg, s, mood, now, blink, look, talk)
        s.fill(BG, (0, FACE_H, W, H - FACE_H))
        left = self.shown
        for i, line in enumerate(self.pages[self.page]):
            s.blit(self.font.render(line[:max(0, left)], True, INK), (12, FACE_H + 2 + i * 26))
            left -= len(line)
        if len(self.pages) > 1:
            r = self.small.render(f"{self.page + 1}/{len(self.pages)}", True, DIM)
            s.blit(r, (W - r.get_width() - 8, 6))
        self.pg.draw.rect(s, (26, 34, 52), (6, H - 36, W - 12, 31), border_radius=10)
        if self.typed:
            img = self.font.render(self.typed + ("|" if int(now * 2) % 2 else " "), True, INK)
            over = max(0, img.get_width() - (W - 32))
            s.blit(img, (16, H - 31), (over, 0, W - 32, 28))
        else:
            hint = "thinking... (slow the first time)" if self.busy else "Type to talk"
            s.blit(self.small.render(hint, True, DIM), (16, H - 28))
        self.present()


# ---------- no desktop: draw on the framebuffer, read the console keyboard and the touch panel ----------
class Framebuffer:
    def __init__(self, pg, dev=None, sysfs=None):
        if not dev:
            fbs = sorted(glob.glob("/sys/class/graphics/fb[0-9]*"))
            spi = [f for f in fbs if "ili9486" in open(f + "/name").read()]
            if not spi:
                raise RuntimeError("SPI screen not found, only: "
                                   + ", ".join(open(f + "/name").read().strip() for f in fbs))
            sysfs, dev = spi[0], "/dev/" + os.path.basename(spi[0])
        read = lambda n: open(os.path.join(sysfs, n)).read().strip()
        self.bpp, self.stride = int(read("bits_per_pixel")), int(read("stride"))
        masks = (0xF800, 0x7E0, 0x1F, 0) if self.bpp == 16 else (0xFF0000, 0xFF00, 0xFF, 0)
        self.surface = pg.Surface((W, H), 0, self.bpp, masks)
        self.file = open(dev, "r+b", buffering=0)

    def show(self):
        raw, pitch, row = self.surface.get_buffer().raw, self.surface.get_pitch(), W * self.bpp // 8
        if pitch == self.stride:
            self.file.seek(0)
            self.file.write(raw)
        else:
            for y in range(H):
                self.file.seek(y * self.stride)
                self.file.write(raw[y * pitch:y * pitch + row])


def read_keys(pg, fd, out):
    dec = codecs.getincrementaldecoder("utf-8")("ignore")
    while True:
        data = os.read(fd, 64)
        if not data:
            return
        if data == b"\x1b":                                # Esc alone; arrows and co. come as longer codes
            if not select.select([fd], [], [], .05)[0]:
                out.put(pg.event.Event(pg.KEYDOWN, key=pg.K_ESCAPE))
                continue
            data += os.read(fd, 64)
        data = re.sub(rb"\x1b(\[[0-9;]*[@-~\[]?[A-E]?|O.|.)", b"", data)
        for ch in dec.decode(data):
            if ch in "\r\n":
                out.put(pg.event.Event(pg.KEYDOWN, key=pg.K_RETURN))
            elif ch in "\x7f\x08":
                out.put(pg.event.Event(pg.KEYDOWN, key=pg.K_BACKSPACE))
            elif ch.isprintable():
                out.put(pg.event.Event(pg.TEXTINPUT, text=ch))


def read_touch(pg, out):
    try:
        dev = next(d for d in glob.glob("/sys/class/input/event*")
                   if "ADS7846" in open(d + "/device/name").read())
        f = open("/dev/input/" + os.path.basename(dev), "rb", buffering=0)
        rng = [struct.unpack("6i", fcntl.ioctl(f, 0x80184540 + a, bytes(24)))[1:3] for a in (0, 1)]
    except (StopIteration, OSError) as e:
        return print("no touch:", e)
    m = [1, 0, 0, 0, 1, 0]
    try:                                                    # made by touchcal.py
        found = re.search(r'MATRIX}="([^"]+)"', open("/etc/udev/rules.d/99-touch-calibration.rules").read())
        m = [float(v) for v in found[1].split()]
    except (OSError, TypeError, ValueError):
        pass
    pos, fresh = [None, None], False
    while True:
        _, _, t, c, v = struct.unpack("llHHi", f.read(24))
        if t == 1 and c == 330 and v == 1:
            fresh = True
        elif t == 3 and c in (0, 1):
            pos[c] = (v - rng[c][0]) / (rng[c][1] - rng[c][0] + 1)
        elif t == 0 and fresh and None not in pos:
            fresh = False
            x = m[0] * pos[0] + m[1] * pos[1] + m[2]
            y = m[3] * pos[0] + m[4] * pos[1] + m[5]
            out.put(pg.event.Event(pg.MOUSEBUTTONDOWN, button=1, pos=(int(x * W), int(y * H))))


def main_fb(pg, cfg):
    fb, events, fd = Framebuffer(pg), queue.Queue(), sys.stdin.fileno()
    old = termios.tcgetattr(fd)
    try:
        tty.setraw(fd)
        fcntl.ioctl(fd, 0x4B3A, 1)                          # KD_GRAPHICS: keep console text off the face
    except OSError as e:
        print("console:", e)
    threading.Thread(target=read_keys, args=(pg, fd, events), daemon=True).start()
    threading.Thread(target=read_touch, args=(pg, events), daemon=True).start()
    app, clock, run = App(pg, cfg, fb.surface, fb.show), pg.time.Clock(), True
    print("Bidule is on the screen")
    try:
        while run:
            while run and not events.empty():
                run = app.event(events.get())
            app.draw(app.update())
            clock.tick(12)
    finally:
        try:
            fcntl.ioctl(fd, 0x4B3A, 0)
        except OSError:
            pass
        termios.tcsetattr(fd, termios.TCSADRAIN, old)


def main():
    if "--fb" in sys.argv:
        os.environ["SDL_VIDEODRIVER"] = "dummy"
    import pygame as pg
    cfg = load_config()
    if "--fb" in sys.argv:
        pg.display.init()
        pg.font.init()
        return main_fb(pg, cfg)
    pg.display.init()
    pg.font.init()
    window = "--window" in sys.argv
    screen = pg.display.set_mode((W, H), 0 if window else pg.FULLSCREEN)
    pg.display.set_caption("Face AI")
    pg.mouse.set_visible(window)
    pg.key.start_text_input()
    pg.key.set_repeat(400, 40)
    app, clock, run = App(pg, cfg, screen), pg.time.Clock(), True
    while run:
        for e in pg.event.get():
            run = app.event(e) and run
        app.draw(app.update())
        clock.tick(12)
    pg.quit()


if __name__ == "__main__":
    main()
