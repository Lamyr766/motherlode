# Motherlode

**A field OS for prospectors and cavers, on the M5Stack Cardputer ADV.**

Log finds to a map, measure a shaft with a rock, survey a cave and get the way back out, and map radiation as you walk. Plus mesh chat, SSH, music, GPS and the everyday stuff, all in one firmware.

![Screens](docs/screens.png)

*Simulator screenshots with sample data.*

> [!CAUTION]
> **Motherlode is not a safety device.** It can't detect bad air, which kills without warning in old mines and caves. Carry a proper gas meter, tell someone when you'll be back, and never trust your life to a depth, a map or a route from this firmware. Get permission before entering any site. Many old mines are closed for good reason.

> [!NOTE]
> **Status: early alpha.** Version 0.7 boots and runs on a real Cardputer ADV. Version 0.8 passes simulator tests but hasn't been tried on real hardware yet, and most apps have had little testing there. Please report what breaks.

## Field apps

| App | What it does |
|---|---|
| **Prospect** | Logs a find: position, minerals, vinegar, hardness, UV, radiation, rock slope, voice note. Saves CSV and KML. |
| **Shaft** | Drop a rock, let go of a key, and it hears the landing and works out the depth. Allows for air drag and the speed of sound. |
| **Cave** | Survey with distance, bearing and slope. Draws the map, shows depth, lists the way out, and has a turn-around alarm. Closes loops, shows how far off you are, and points at the shot that's probably wrong. Exports to Survex and Therion. |
| **Rad map** | Reads a MightyOhm Geiger counter and draws a coloured track. Only marks spots that are statistically above background. |
| **Minerals** | Answer the field tests you can do (scratch, streak, vinegar, magnet, UV and more) and see which of 56 minerals still fit, and which test to try next. |
| **Phone map** | The Cardputer makes its own WiFi and shows your phone a map of finds, caves, tracks and radiation. No internet needed. |
| **Rover** | Readings, a stop button and hold-to-drive for a Raspberry Pi scouting rover. |
| **GPS** | Position, saved spots with an arrow back to them, GPX tracks. |
| **Mesh** | Off-grid text chat on Meshtastic's public LongFast channel. |

## Everything else

SSH, Network scan, BT Keys (Bluetooth keyboard), Pi Term (serial console), Bidule (a talking face that uses your own Ollama), Pi Face (use a Bidule face running on a Raspberry Pi), Music and web radio, Remote (infrared, reads Flipper `.ir` files), Calc (feet, inches, fractions, concrete), Weather, Notes, Files, Share (WiFi file transfer), Person (senses movement through WiFi), Record, Clock, Level, Spectrum, Games, Torch, BT Scan, WiFi, Settings, Update, Self Test, System.

## Hardware

- M5Stack **Cardputer ADV**. The original Cardputer isn't supported: its keyboard is different.
- microSD card, FAT32
- **Cap LoRa-1262** for GPS and Mesh. Screw the antenna on before powering up, or you can damage the radio.
- Optional: MightyOhm Geiger counter for Rad map

## Install

**With M5Launcher:** copy `Motherlode.bin` to the SD card, or send it over WiFi from Launcher's WUI, and install it.

**Over USB:** flash `Motherlode-full-flash.bin` at address `0x0`. This replaces everything on the device. If it isn't detected, switch it off, hold **G0** while plugging in, then let go.

**After that, over WiFi:** open the **Update** app and send it a newer `Motherlode.bin` from a browser, or put the file on the SD card. The old version stays in the spare slot: if the new one crashes at startup, the Cardputer goes back to it by itself. (Under M5Launcher, update through Launcher instead. Coming from 0.7 or older, flash the full image once.)

**From source:** install [PlatformIO](https://platformio.org), then `pio run -t upload`.

## First run

1. **Settings**, then **Tab**: set your radio region, time zone and compass error (magnetic declination).
2. **WiFi**: join your network, if you want the online apps.
3. **Self Test**: two minutes, and it saves a report to `/motherlode/selftest.txt`. Please attach it, and `crash.txt` if there is one, when you report a problem.
4. **Bidule**: type `/ai` and the address of a PC running Ollama. `/model` picks the model, `/new` clears the chat.

## Keys

- **G0 button**: home, from anywhere
- **Menu**: arrows and Enter, 1-9, or type the first letters of an app
- **Back key (top left)**: back. While typing, it's Fn + that key
- **opt**: tap for a 2x magnifier in any app, tap again to turn it off. Hold opt and press the arrows to look around. (In BT Keys, opt is the Windows key instead.)
- **Ctrl + arrows** in the menu: move an app to a new spot

## Make it yours

In **Settings**:

- **Look:** normal, night red, amber, green, or sunlight (black on white). Plus 8 accent colours.
- **Text size:** normal or large, for the menu, lists, chat, notes and files. The terminals, meters and maps keep their size, so use the magnifier there.
- **Screen saver:** lantern, gems, code rain, stars, clock, a random one, or just dim. Press `p` to preview. After that the screen turns off to save battery. You pick both delays. Apps you watch, like GPS and Shaft, stay on.

For your own boot picture, put a 240x135 `boot.png` or `boot.jpg` in `/motherlode` on the SD card.

## SD card

| Folder or file | For |
|---|---|
| `/prospect` | `log.csv`, `log.kml` and voice notes |
| `/caves` | One `.csv` per cave, plus a `.kml` if the entrance had a GPS fix, and `.svx` and `.th` when you press x |
| `/rad` | One `.csv` and one `.kml` per walk |
| `/tracks`, `/rec` | GPX tracks and recordings |
| `/music` | MP3 and WAV files |
| `/radio.txt` | Your own stations, one `Name|http://address` per line, MP3 streams only |
| `/ir` | Flipper `.ir` files |
| `/motherlode` | `notes.txt`, `waypoints.csv` and your own `boot.png` or `boot.jpg`, `selftest.txt`, `crash.txt` |

## Field notes

- **Shaft** measures to the first thing the rock hits, which may be water or a ledge. Make sure nobody is below and stay back from the edge. Your timing matters: expect about 2 m either way at 20 m.
- **Prospect slope** is the angle of the rock face from level. Lay the back flat on the rock; with the cap on, put a clipboard on the rock first.
- **Cave** takes metres or feet (`41' 6"`). Iron in the rock, rails and pipes throw a compass off. When a passage comes back to a station you know, set **To station** on that last shot. A loop under 2% off is good. The error is spread over the loop's shots, longer shots taking more. The way out is the shortest surveyed route, which isn't always the easiest; press `r` for the way you came.
- **Rad map:** press `b` away from the rocks for a 2-minute background, then `t` and walk slowly. Each reading is the last 15 seconds, placed where you were in the middle of them. `m` types in a reading from any other meter. It can't detect radon, and it isn't a dose meter.
- **Minerals** narrows things down. It doesn't identify them, and a mineral that isn't in the list won't show up. The list is mostly minerals reported between Buckingham and Mont-Laurier, Quebec, in *Rocks and Minerals for the Collector* by Ann P. Sabina (Geological Survey of Canada, Paper 68-51). For somewhere else, edit `src/minerals.h`.
- **Phone map** is read only, and only shows field data. Your phone will say "no internet": stay connected.
- **Rover** gas readings are raw sensor values, not a safety reading.
- **Mesh** has no private messages, private channels or relaying. The channel is public.

## Wiring

Both use the Grove port. **Leave the red 5V wire disconnected.**

| | Grove black (GND) | G1 | G2 |
|---|---|---|---|
| MightyOhm Geiger, header J7 | pin 1 | pin 5 (TX) | not used |
| Raspberry Pi header | pin 6 | pin 8 (TXD) | pin 10 (RXD) |

For the Pi, turn on the serial login shell in `raspi-config`.

## Rover link

Works with any rover that does this on the same WiFi:

- **Readings:** a JSON object by UDP broadcast on port 5005, about twice a second. Keys: `geiger_cpm`, `geiger_usv_hr`, `gas_raw`, `tilt_deg`, `temp_c`, `humidity`, `tof_left_mm`, `tof_right_mm`, `battery_voltage`, `bump_hit`, `geiger_alert`, `gas_alert`, `tilt_alert`, and `old` (a list of keys that stopped updating). All are optional, but it needs one of the first, third or fourth. See `tools/telemetry_broadcast.py`.
- **Driving:** `POST :5001/drive` with `{"throttle": -1..1, "steer": -1..1}` and `POST :5001/stop`. The Cardputer sends about ten a second while a key is held and nothing otherwise. **The rover must stop by itself when messages stop**, within about half a second. Give it a physical emergency stop too: WiFi can fail.
- **Extras:** `POST :5000/api/light` with `led_on` or `ir_on`, and `:5000/api/pan` with `angle`.

There's no password on the drive commands, so keep the rover on its own WiFi with a good one.

## Pi Face

Run `tools/face_ai.py` on a Raspberry Pi (it needs `python3-pygame`, and Ollama somewhere on your network: set the address in `config.json`). The Cardputer finds it by itself and asks once for the PIN shown on the Pi's screen.

## Privacy

WiFi passwords are stored unencrypted on the device. SSH passwords are never stored. Share, Update and Pi Face use plain HTTP with a PIN, so use them only on a network you trust. Weather sends your town to open-meteo.com.

## Add an app

Write enter, tick, key and leave functions, then add one line to `APPS[]` in `src/main.cpp`. The Phone map page is `tools/phone.html`; run `tools/pack_page.py` after editing it.

## Credits

Made by Jay, with Claude (Anthropic's AI), which wrote most of the code.

Built on [M5Cardputer, M5Unified and M5GFX](https://github.com/m5stack), [RadioLib](https://github.com/jgromes/RadioLib), [ESP8266Audio](https://github.com/earlephilhower/ESP8266Audio), [LibSSH-ESP32](https://github.com/ewpa/LibSSH-ESP32), [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino), [TinyGPSPlus](https://github.com/mikalhart/TinyGPSPlus) and [ArduinoJson](https://github.com/bblanchon/ArduinoJson). Weather by [Open-Meteo](https://open-meteo.com). Default radio stations are from listener-supported [SomaFM](https://somafm.com).

Not affiliated with or endorsed by M5Stack, Meshtastic, MightyOhm, Flipper Devices or any TV brand.

## License

[GPL-3.0](LICENSE). If you share a modified version, share its source too. The firmware comes with no warranty.
