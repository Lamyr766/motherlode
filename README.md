# Motherlode

**A field OS for prospectors and cavers, on the M5Stack Cardputer ADV.**

Log finds to a map, measure a shaft with a rock, survey a cave and get the way back out, and map radiation as you walk. Plus mesh chat, SSH, music, GPS and the everyday stuff, all in one firmware.

![Screens](docs/screens.png)

*Simulator screenshots with sample data.*

> [!CAUTION]
> **Motherlode is not a safety device.** It can't detect bad air, which kills without warning in old mines and caves. Carry a proper gas meter, tell someone when you'll be back, and never trust your life to a depth, a map or a route from this firmware. The first aid notes in Library are a reminder, not training. Tracker check can miss a tag, so finding nothing doesn't prove there isn't one. Get permission before entering any site. Many old mines are closed for good reason.

> [!NOTE]
> **Status: early alpha.** On a real Cardputer ADV, version 0.9.6 passed its whole Self Test: screen, keys, speaker, mic, motion sensor, SD card, WiFi, Bluetooth and infrared. 0.9.7 is up and running on it too. Camera has worked on real hardware too. Most other apps have had little testing outside the simulator, including Map, Radar, Studs, Sun and moon, and Tracker check. GPS and Mesh haven't been tried with the real cap yet. Please report what breaks.

## Field apps

| App | What it does |
|---|---|
| **Prospect** | Logs, reads and deletes finds: position, minerals, vinegar, hardness, UV, radiation, rock slope, voice note. Saves CSV and KML. |
| **Shaft** | Drop a rock, let go of a key, and it hears the landing and works out the depth. Allows for air drag and the speed of sound. |
| **Cave** | Survey with distance, bearing and slope. Draws the map, shows depth, lists the way out, and has a turn-around alarm. Closes loops, shows how far off you are, and points at the shot that's probably wrong. Exports to Survex and Therion. |
| **Rad map** | Reads a MightyOhm Geiger counter and draws a coloured track. Only marks spots that are statistically above background. |
| **Minerals** | Answer the field tests you can do (scratch, streak, vinegar, magnet, UV and more) and see which of 56 minerals still fit, and which test to try next. |
| **Phone map** | The Cardputer makes its own WiFi and shows your phone a map of finds, caves, tracks and radiation. No internet needed. |
| **Rover** | Readings, a stop button and hold-to-drive for a Raspberry Pi scouting rover. |
| **Map** | Offline map of trails, roads, lakes, streams and hills. Shows where you are, and guides you to a saved spot, the nearest road, or back the way you came. |
| **Library** | Field notes that need no internet or SD card: first aid, bad air, bears, ticks, knots, rocks. Add your own text files, and search everything at once. |
| **Sun and moon** | Sunset, daylight left, moon phase, and which way is north from where the sun is. Worked out on the device. |
| **Tracker check** | Watches for a Bluetooth tag (AirTag, SmartTag, Tile and others) that stays with you as you move, then helps you find it. |
| **Camera** | Live video from an ESP32-CAM, a phone, a Raspberry Pi or the rover, with zoom, photos and a motion watch. |
| **GPS** | Position, saved spots with an arrow back to them, GPX tracks. |
| **Mesh** | Off-grid text chat on Meshtastic's public LongFast channel. |

![Menu and newer apps](docs/apps.png)

## Desk apps

| App | What it does |
|---|---|
| **To-do** | A tick list, saved as a plain text file. |
| **Calendar** | Month view with repeating events. Start an event with a time, like `9:30 Dentist` or `14h30 Dentist`, and it rings in any app, as long as the Cardputer is on. |
| **Contacts** | Imports the `.vcf` file your phone or Google exports, and shows a contact as a QR code a phone can scan. |
| **Login codes** | The 6-digit codes that change every 30 seconds (TOTP). Locked with a password that is never stored. Keep your phone's app too: a lost password can't be recovered. |
| **QR code** | Turns text, your WiFi login or your GPS position into a code a phone can scan. |
| **Units** | Length, weight (troy ounces and carats too), ore grade, temperature, volume, area, speed, pressure, torque, power and radiation. |
| **Sketch** | Draw a site plan with lines, boxes, circles and labels. Saves `.bmp` pictures. |
| **Tuner** | Instrument tuner and metronome. |

## Everything else

SSH, Network scan, BT Keys (Bluetooth keyboard), Pi Term (serial console), Bidule (a talking face that uses your own Ollama), Pi Face (use a Bidule face running on a Raspberry Pi), Music and web radio, Remote (infrared: common TVs built in, a searchable library of thousands more, and Flipper `.ir` files), Calc (feet, inches, fractions, concrete), Weather, Notes, Files, Share (WiFi file transfer), Person (senses movement through WiFi, plus a radar view), Studs (finds wall studs by knocking), Record, Clock, Level, Spectrum, Games, Torch, BT Scan, WiFi, Settings, Update, Self Test, System.

## Hardware

- M5Stack **Cardputer ADV**. The original Cardputer isn't supported: its keyboard is different.
- microSD card, FAT32
- **Cap LoRa-1262** for GPS and Mesh. Screw the antenna on before powering up, or you can damage the radio.
- Optional: MightyOhm Geiger counter for Rad map, an HLK-LD2450 radar module for Person, or a GY-271 compass module (QMC5883L, QMC5883P or HMC5883L) for Studs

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
- **Menu**: apps are in groups. Arrows and Enter, 1-9, or just type the first letters of an app from anywhere in the menu. **Recent** holds the last nine you used and **All apps** has everything. G0 or the back key returns to the groups.
- **Back key (top left)**: back. While typing, it's Fn + that key
- **opt**: tap for a 2x magnifier in any app, tap again to turn it off. Hold opt and press the arrows to look around. (In BT Keys, opt is the Windows key instead.)
- **Ctrl + arrows** in the menu: move an app to a new spot in its group

## Make it yours

In **Settings**:

- **Look:** normal, night red, amber, green, or sunlight (black on white). Plus 8 accent colours.
- **Text size:** normal or large, for the menu, lists, chat, notes and files. The terminals, meters and maps keep their size, so use the magnifier there.
- **Screen saver:** lantern, gems, code rain, stars, clock, a random one, or just dim. Press `p` to preview. After that the screen turns off to save battery. You pick both delays. Apps you watch, like GPS and Shaft, stay on.

For your own boot picture, put a 240x135 `boot.png` or `boot.jpg` in `/motherlode` on the SD card.

## SD card

| Folder or file | For |
|---|---|
| `/prospect` | `log.csv`, `log.kml`, voice notes, and `deleted.csv` with anything you deleted |
| `/caves` | One `.csv` per cave, plus a `.kml` if the entrance had a GPS fix, and `.svx` and `.th` when you press x |
| `/rad` | One `.csv` and one `.kml` per walk |
| `/library` | Your own `.txt`, `.md`, `.csv` or `.log` files for Library |
| `/maps` | Offline maps, `.mlm`, from `tools/mapmaker.html` |
| `/sketches` | Drawings from Sketch |
| `/contacts.vcf` | Contacts to import. The original isn't changed. |
| `/otp.txt` | `otpauth://` links to import into Login codes, one per line. Delete it afterwards: anyone who reads it can make your codes. |
| `/photos` | Pictures saved from Camera |
| `/tracks`, `/rec` | GPX tracks and recordings |
| `/music` | MP3 and WAV files |
| `/radio.txt` | Your own stations, one `Name|http://address` per line, MP3 streams only |
| `/ir` | `remotes.mlr` (the remote library) and any Flipper `.ir` files of your own |
| `/motherlode` | `notes.txt`, `waypoints.csv`, `trail.csv` (where you've walked) and your own `boot.png` or `boot.jpg`, `selftest.txt`, `crash.txt` |

## Offline maps

Open `tools/mapmaker.html` in a browser on a computer or phone, pick a place and a size, and save the file. Put it in `/maps` on the SD card, with a card reader or the Share app, and open **Map**. Do it before you leave: making a map needs internet, using one doesn't.

![Map and radar](docs/map.png)

- `b` guides you back along your own trail. The trail records by itself while the GPS is on, and it's kept if the Cardputer restarts. Open Map (or GPS) at the start of the walk so it gets a fix.
- `r` finds the nearest road, `t` the nearest trail or track, `g` a saved spot or find. These arrows are straight lines: they don't know about cliffs, swamps or water, so look at the map.
- The Cardputer has no compass. While you walk, the arrow is relative to the way you're moving. Standing still, up is north.
- Finding yourself needs the GPS cap. Without it you can still look at the map.
- Maps can be wrong or out of date. Carry a paper map and a compass, and tell someone where you're going.

## Camera

Both the camera and the Cardputer need to be on the same WiFi. Press `a`, type the camera's address, and it finds the video by itself. It reads MJPEG streams and JPEG snapshots over plain http:

- **ESP32-CAM** running the CameraWebServer example that comes with the Arduino ESP32 boards. `[` and `]` change the picture size and `l` turns on the light. 320x240 is the smoothest.
- **An old phone** running a WiFi camera app that offers MJPEG, such as IP Webcam on Android.
- **Raspberry Pi** with mjpg-streamer or a similar MJPEG page. In **Rover**, `v` opens the rover's camera.

Keys: `=` `-` zoom, arrows move, `s` photo, space pause, `v` turn the picture a quarter turn right (remembered for each camera), `i` hide the numbers, `m` watch for movement (beeps and saves a photo). Most shop-bought security cameras only offer RTSP, H.264 or a cloud app, and those won't work. A camera's login, if you type one, is stored unencrypted on the device.

## Radar

In **Person**, Tab switches between movement and radar.

- **With an HLK-LD2450 module** on the Grove port it shows up to three people, where they are and whether they're moving, to about 6 m and 60 degrees each side. If left and right are swapped, press `f`.
- **Without it**, hold the Cardputer to your chest, press Enter and turn around once. Your body blocks signals from behind, so it can work out roughly which way each phone, watch or tag is. It finds gadgets, not people, and walls and echoes fool it. When a direction isn't clear it says so.

## Remote library

Samsung, LG, Sony, Roku, TCL, Panasonic, Vizio, Hisense, Toshiba, Philips and Insignia TVs work with no SD card. For everything else, build the library once and put it in `/ir` on the SD card:

```
git clone --depth 1 https://github.com/Lucaslhm/Flipper-IRDB
python3 tools/make_remotes.py Flipper-IRDB remotes.mlr
```

That's about 5,500 remotes in one 5.5 MB file. In **Remote**, press `f`, then type to search or browse by kind and brand. Under each brand, **Find mine** sends its power codes one at a time until your device reacts, then keeps that remote on your Tab list. The Cardputer has no infrared receiver, so it can't learn a button from another remote.

## Field notes

- **Shaft** measures to the first thing the rock hits, which may be water or a ledge. Make sure nobody is below and stay back from the edge. Your timing matters: expect about 2 m either way at 20 m.
- **Prospect slope** is the angle of the rock face from level. Lay the back flat on the rock; with the cap on, put a clipboard on the rock first.
- **Cave** takes metres or feet (`41' 6"`). Iron in the rock, rails and pipes throw a compass off. When a passage comes back to a station you know, set **To station** on that last shot. A loop under 2% off is good. The error is spread over the loop's shots, longer shots taking more. The way out is the shortest surveyed route, which isn't always the easiest; press `r` for the way you came.
- **Rad map:** press `b` away from the rocks for a 2-minute background, then `t` and walk slowly. Each reading is the last 15 seconds, placed where you were in the middle of them. `m` types in a reading from any other meter. It can't detect radon, and it isn't a dose meter.
- **Minerals** narrows things down. It doesn't identify them, and a mineral that isn't in the list won't show up. The list is mostly minerals reported in western Quebec, in *Rocks and Minerals for the Collector* by Ann P. Sabina (Geological Survey of Canada, Paper 68-51). For somewhere else, edit `src/minerals.h`.
- **Studs** listens to a row of knocks, two every 2 inches. Knocks sound higher over a stud, and studs are usually 16 or 24 inches apart, so it looks for the spacing that fits. Go at least 3 feet. It says so when there's no clear pattern. Foam insulation, plaster and tile make it harder. With a compass module, Tab switches to finding the screws instead. **It can't see wires, pipes or gas lines**, and one result isn't proof: check with a small nail first.
- **Phone map** is read only, and only shows field data. Your phone will say "no internet": stay connected.
- **Rover** gas readings are raw sensor values, not a safety reading.
- **Mesh** has no private messages, private channels or relaying. The channel is public.

## Wiring

They all use the Grove port, one at a time. **Leave the red 5V wire disconnected for the Geiger counter and the Pi.** Only the radar and compass modules take their power from it.

| | Grove black (GND) | G1 | G2 |
|---|---|---|---|
| MightyOhm Geiger, header J7 | pin 1 | pin 5 (TX) | not used |
| Raspberry Pi header | pin 6 | pin 8 (TXD) | pin 10 (RXD) |
| HLK-LD2450 radar (red to 5V) | GND | TX | not used |
| GY-271 compass (red to VCC) | GND | SCL | SDA |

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

WiFi passwords are stored unencrypted on the device. SSH passwords are never stored. Share, Update and Pi Face use plain HTTP with a PIN, so use them only on a network you trust. Weather sends your town to open-meteo.com. Map Maker sends the area you pick to OpenStreetMap's servers and Amazon's terrain data. While the GPS is on, your trail is saved to the SD card.

## Map file format

Little endian. Header: `MLMAP1\n\0`, south and west edge (degrees x 1e7, int32), metres per degree of latitude and longitude (float), width and height in metres, name (24 bytes), date, then three levels of squares (2, 8 and 32 km) with an index for each. Features are stored per square in whole metres. `src/mapfile.h` reads it and `tools/mapmaker.html` writes it.

## Add an app

Write enter, tick, key and leave functions, then add one line to `APPS[]` in `src/main.cpp`. The Phone map page is `tools/phone.html`; run `tools/pack_page.py` after editing it.

## Credits

Made by Jay, with Claude (Anthropic's AI), which wrote most of the code.

Built on [M5Cardputer, M5Unified and M5GFX](https://github.com/m5stack), [RadioLib](https://github.com/jgromes/RadioLib), [ESP8266Audio](https://github.com/earlephilhower/ESP8266Audio), [LibSSH-ESP32](https://github.com/ewpa/LibSSH-ESP32), [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino), [TinyGPSPlus](https://github.com/mikalhart/TinyGPSPlus) and [ArduinoJson](https://github.com/bblanchon/ArduinoJson). Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL. Hills from [Terrain Tiles](https://registry.opendata.aws/terrain-tiles/). Weather by [Open-Meteo](https://open-meteo.com). Remote codes come from the community's [Flipper-IRDB](https://github.com/Lucaslhm/Flipper-IRDB) (CC0). Default radio stations are from listener-supported [SomaFM](https://somafm.com).

Not affiliated with or endorsed by M5Stack, Meshtastic, MightyOhm, Flipper Devices or any TV brand.

## License

[GPL-3.0](LICENSE). If you share a modified version, share its source too. The firmware comes with no warranty.
