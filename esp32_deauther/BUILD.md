# ESP32 Deauther — Education Build

An ESP32 port of [spacehuhntech/esp8266_deauther](https://github.com/spacehuhntech/esp8266_deauther) with an **evil twin** module added, written to teach a WiFi-security unit.

Same idea as the ESP8266 original — scan, deauthenticate, flood with fake beacons — plus the rogue-AP + captive-portal attack, an admin web dashboard, and a monitor screen that counts deauth frames (which is the seed of the blue-team half of the course).

> **Authorised use only.** This transmits forged 802.11 management frames. Doing that to a network you do not own or have written permission to test is illegal in most jurisdictions. Run it in a lab with its own router and its own client devices — not against campus WiFi, not against the building next door.

---

## What changed from the ESP8266 version

| | ESP8266 | ESP32 (this build) |
|---|---|---|
| Raw TX | `wifi_send_pkt_freedom()` | `esp_wifi_80211_tx()` + sanity-check override |
| Sniffer | `wifi_set_promiscuous_rx_cb`, 12-byte rx prefix | `esp_wifi_set_promiscuous_rx_cb`, `wifi_promiscuous_pkt_t` |
| Client attribution | source/dest heuristic | proper ToDS/FromDS decoding |
| Storage | EEPROM + SPIFFS | LittleFS (capture log only) |
| Config | runtime `settings` + EEPROM | compile-time `config.h` |
| OLED lib | vendored `esp8266-oled-ssd1306` | Adafruit SSD1306 + GFX |
| Languages | 20+ translation files | English only |
| Evil twin | — | **new** |

The frame templates in `Attack.cpp` are byte-for-byte the ESP8266 ones. What goes out over the air is identical; only the call underneath changed.

---

## Wiring

Your `circuit.png` is a NodeMCU. Two pins had to move for the ESP32:

```
        ESP32 DevKitC                        SSD1306 128x64 OLED
    ┌───────────────────┐                  ┌────────────────────┐
    │              3V3  ├──────────────────┤ VCC                │
    │              GND  ├──────────────────┤ GND                │
    │           GPIO21  ├──────────────────┤ SDA                │
    │           GPIO22  ├──────────────────┤ SCL                │
    │                   │                  └────────────────────┘
    │           GPIO14  ├───────[ UP   ]───┐
    │           GPIO27  ├───────[ DOWN ]───┼──── GND
    │           GPIO13  ├───────[ OK   ]───┘
    │                   │
    │   GPIO2 ── onboard blue LED (status)
    └───────────────────┘
```

| Function | ESP8266 (circuit.png) | ESP32 | Why |
|---|---|---|---|
| OLED SDA | GPIO5 / D1 | **GPIO21** | ESP32 hardware-I2C default |
| OLED SCL | GPIO4 / D2 | **GPIO22** | ESP32 hardware-I2C default |
| Button UP | GPIO14 / D5 | GPIO14 | unchanged |
| Button DOWN | GPIO12 / D6 | **GPIO27** | GPIO12 is a strapping pin (MTDI). Held high at boot it selects 1.8 V flash and the board will not boot. A pull-up button on it bricks startup. |
| Button OK | GPIO13 / D7 | GPIO13 | unchanged |

Buttons are wired the same way as before: one leg to the GPIO, one leg to GND, no resistors (internal pull-ups are enabled in software).

Change any of this in `config.h`.

---

## Build

### Fastest route — one command (Linux/macOS)

```bash
cd esp32_deauther/tools
./flash.sh --monitor
```

Installs `arduino-cli` if missing, installs the ESP32 core and both libraries, applies the linker flag, compiles, flashes the first board it finds, and opens the serial console. First run downloads ~2.5 GB of toolchain; later runs take seconds. Everything goes to the standard Arduino location, so the IDE picks it up too.

`./flash.sh /dev/ttyUSB0` to pick a port, `--build-only` to compile without flashing.

### Arduino IDE

1. **Board support** — File → Preferences → Additional Board Manager URLs:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
   Then Tools → Board → Boards Manager → install **esp32 by Espressif Systems** (2.0.14 is what this was verified against).
2. **Libraries** — Tools → Manage Libraries → install **Adafruit SSD1306** and **Adafruit GFX Library**.
3. **One-time linker setup — the sketch will not link without it:**
   ```bash
   cd esp32_deauther/tools
   ./enable_injection.sh          # Windows: enable_injection.bat
   ```
   Then restart the IDE. See [Required linker flag](#required-linker-flag) for what this does and why.
4. **Board settings**
   - Board: `ESP32 Dev Module`
   - Partition Scheme: `Default 4MB with spiffs`
   - Upload Speed: `921600`
5. Open `esp32_deauther.ino` and upload.

### PlatformIO

```bash
cd esp32_deauther
pio run -t upload
pio device monitor
```

No extra setup — `platformio.ini` already carries the linker flag, and it pins the core and both libraries, which is what you want when a whole class has to end up with the same binary.

### Verified builds

Both Arduino core generations work; the sketch picks the right SDK calls at compile time. Verified on `esp32:esp32:esp32` with Adafruit SSD1306 2.5.17 / GFX 1.12.6:

| Arduino core | IDF | Flash | RAM |
|---|---|---|---|
| 2.0.14 | 4.4 | 881,857 B (67%) | 52,780 B (16%) |
| 3.3.11 | 5.5 | 1,064,608 B (81%) | 56,888 B (17%) |

The `-Wl,-zmuldefs` injection override was confirmed to win the link on **both** — the symbol disassembles to a 7-byte `return 0` in each.

Core 3.x is noticeably larger. It still fits the default 1.31 MB app partition, but if you add much to this firmware on 3.x, switch the partition scheme to `Minimal SPIFFS (1.9MB APP)`.

The headless build (`-DHEADLESS_BUILD`, no OLED) saves about 12 KB.

---

## Using it

Three interfaces, all equivalent — the buttons and the web UI both issue CLI commands.

### Serial console — 115200 baud

```
scan aps                  find access points
scan stations 20          sniff for clients for 20 seconds
scan sniffer              raw sniffer, counts deauth frames

aps                       list access points
stations                  list clients
select ap 3               mark AP #3 as a target
select sta 0              mark client #0 as a target

deauth                    disconnect the marked targets
deauth all                disconnect everything in range
deauth stop

ssid random 12            invent 12 fake network names
beacon                    broadcast them
probe                     fake clients hunting for them

twin start 3              evil twin of AP #3
twin start 3 deauth       ... and deauth the real one to push clients over
twin creds                show captured passwords
twin stop

status                    what is running
stop                      stop everything
help
```

### Web dashboard

Join the AP `esp32-lab` (password `deauther`) and open **http://192.168.4.1/**. Live tables of APs, clients and captures, plus buttons for everything above and a console box.

Change the AP name/password in `config.h`.

> The evil twin and the dashboard both need port 80, so starting the twin takes the dashboard down and stopping it brings the dashboard back. While a twin is running, drive the device over serial or the OLED.

### OLED

```
UP    / DOWN    move            hold = fast scroll
OK              select/toggle   hold = back
```

`Main → Scan / Access points / Stations / Attacks / Evil twin / Monitor / Info`

**Monitor** is the screen to leave up during a demo: packets/s, deauth frames/s, frames transmitted/s, and a `DEAUTH STORM` flag when it sees more than 5 deauths a second.

---

## The evil twin, step by step

```
scan aps                → find the lab router, note its number
twin start 2 deauth     → clone SSID + BSSID + channel, deauth the real AP
```

What the device does:

1. **Clone** — brings up an *open* AP with the target's SSID, its BSSID, on its channel.
2. **Displace** — broadcasts deauth at the real AP ten times a second, so clients keep getting kicked off and keep re-scanning.
3. **Capture** — a wildcard DNS server resolves every hostname to the ESP32, so the victim's captive-portal check fails and their OS pops the "sign in to network" sheet by itself.
4. **Harvest** — whatever gets typed into the form is printed on serial, shown on the OLED and dashboard, and appended to `/creds.txt` on LittleFS.

**The captured passphrase is never tested against the real network.** The point being taught is that a password typed into a page that merely looks official is already gone; validating it would turn a classroom demo into a working credential cracker without adding anything a student needs to see.

The portal (`portal_page.h`) is deliberately generic — no real vendor's name or logo, so it works with any lab router and forges nobody's branding. Edit it freely; `%SSID%` is substituted with the cloned network name.

### The tell students should find

The twin is an **open** network. The ESP32 cannot clone WPA2 without the real key. So during the demo the target network silently stops asking for a password — the single most reliable evil-twin indicator there is, and the reason "it connected without the password, how convenient" should be an alarm.

---

## Required linker flag

This is the one genuinely fiddly part of the ESP32 port, and it is worth understanding rather than just pasting.

`esp_wifi_80211_tx()` runs every frame through `ieee80211_raw_frame_sanity_check()` inside the SDK's `libnet80211.a`. That function rejects deauth and disassoc, and the API returns `ESP_ERR_INVALID_ARG`. Espressif put it there deliberately so their SDK could not be trivially used to knock other people's clients offline.

`raw80211.cpp` defines its own `ieee80211_raw_frame_sanity_check()` that returns 0. Two definitions of one symbol is normally a hard error, so the link needs:

```
-Wl,-zmuldefs
```

which tells the linker to take the first definition instead of stopping. Sketch objects are linked ahead of the SDK archives, so ours is the one kept.

- **PlatformIO** — already in `platformio.ini`.
- **Arduino IDE** — run `tools/enable_injection.sh` (or `.bat`) once. It drops a `platform.local.txt` next to the ESP32 platform's `platform.txt` containing `compiler.c.elf.extra_flags=-Wl,-zmuldefs`. `--undo` removes it.

### Symptom: `multiple definition of 'ieee80211_raw_frame_sanity_check'`

The linker flag is not in place. Run the setup script, restart the IDE.

### Symptom: `[!] INJECTION SELF-TEST FAILED` on boot

It linked, but the driver still rejected a test deauth frame — so the override did not actually win the link. Confirm which definition survived:

```bash
xtensa-esp32-elf-nm <build>/esp32_deauther.ino.elf | grep sanity_check
xtensa-esp32-elf-objdump -d <build>/esp32_deauther.ino.elf | grep -A4 '<ieee80211_raw_frame_sanity_check>'
```

Ours is 7 bytes and disassembles to `entry / movi a2,0 / retw` — literally `return 0`. If you see anything longer, the SDK's version won; try core 2.0.14.

Scanning, beacon flood and the evil twin all work regardless — only deauth needs this.

### The teaching point

Worth a slide on its own: the "protection" here is one vendor's driver policy, not anything in 802.11. Management frames are unauthenticated by design, so any radio that can transmit can forge them. That is exactly why **802.11w / Protected Management Frames** had to be invented — and why exercise 3 below is the important one.

---

## Troubleshooting

### OLED blank

Serial prints the SDA/SCL/address it tried. Most modules are `0x3C`, some are `0x3D` — change `OLED_ADDR`. The firmware runs headless if the display is missing.

### Board will not boot after wiring buttons

You probably used GPIO12. See the pin table.

### Deauth has no effect on the target

Best possible outcome — the AP has PMF enabled. Check the router's WPA3 / "Protected Management Frames" setting and have students toggle it on and off. Modern iPhones and Windows 11 laptops also negotiate PMF opportunistically.

---

## Lab exercises

1. **Baseline** — `scan aps`, `scan stations 30`. Which devices are on which network, and what does the client list leak about the room?
2. **Deauth** — kick one selected client while a video plays on it. Then deauth the AP broadcast and watch everything drop.
3. **Defence** — turn on PMF/WPA3 on the lab router and repeat. Attack fails. Discuss why.
4. **Beacon flood** — `ssid random 20; beacon`, then look at the phone's WiFi list.
5. **Evil twin** — run the full chain against a lab router with a volunteer "victim" laptop. Have them narrate what they saw before they typed the password.
6. **Detection** — leave the Monitor screen up during exercises 2 and 5. What does the deauth counter do? What *doesn't* it catch? (Answer: the twin itself, if you skip the `deauth` flag.)

Exercise 6 is the handoff to the blue-team tool.

---

## Notes for the blue-team version

The pieces already here that the laptop-side detector will mirror:

- `Scanner::snifferCallback` in `Scanner.cpp` — frame-type dispatch and ToDS/FromDS decoding. The same parsing, in Python over a monitor-mode interface, is most of a detector.
- **Deauth rate** is the cheap signal — a handful per hour is normal, tens per second is an attack.
- **What the ESP32 detector cannot see and a laptop can:** the same SSID advertised from two different BSSIDs; a known BSSID appearing on a new channel; a beacon whose RSSI jumps 30 dB between frames; an "open" beacon for an SSID previously seen as WPA2. That last one catches this very tool.
- `/api/state` returns the whole device state as JSON, so the ESP32 can act as a remote sensor feeding the laptop console.

---

## License

MIT, same as the ESP8266 project this derives from.
