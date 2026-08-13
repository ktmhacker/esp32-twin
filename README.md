# esp32-twin

**ESP32 WiFi security tool — deauthentication, beacon flooding, and a full evil-twin captive portal.**

An ESP32 port of the [ESP8266 Deauther](https://github.com/SpacehuhnTech/esp8266_deauther)
with an evil-twin module added, written as teaching material for a university
WiFi-security unit.

Driven from a serial console, a web dashboard, or an OLED screen with three
buttons — all issuing the same command set.

> ### ⚠️ Authorised use only
> This transmits forged 802.11 management frames. Doing that to a network you
> do not own or have **written permission** to test is illegal in most
> jurisdictions. Run it in a lab, against your own router and your own client
> devices — not the campus network, not the neighbours.

---

## Features

### Reconnaissance
- Access-point scan, and client discovery by promiscuous sniffing with proper
  ToDS/FromDS address decoding
- Deauth-frame detector with a `DEAUTH STORM` warning

### Attacks
| | |
|---|---|
| **Deauthentication** | Targeted or broadcast, ~100 frames/s, tunable at runtime |
| **Beacon flood** | Fake networks with stable BSSIDs that persist in scanners |
| **Probe flood** | Fabricated clients hunting for networks |
| **Evil twin** | Three flavours — see below |

### Evil twin
- **Open + captive portal** — the sign-in page appears on the victim's phone by
  itself, and whatever they type is captured
- **WPA2 with a known key** — victims associate **silently**; no portal, no
  prompt, nothing visibly different
- **Clone a scanned AP** — optionally with paired deauth to displace clients
  off the real network

Captures land on serial, the OLED, the web dashboard, and `/creds.txt` on flash.

---

## Hardware

ESP32 classic (WROOM-32 / DevKitC), SSD1306 128×64 OLED, three buttons.

![wiring](circuit_esp32.png)

| Function | Pin |
|---|---|
| OLED SDA / SCL | GPIO21 / GPIO22 |
| Button UP / DOWN / OK | GPIO14 / GPIO27 / GPIO13 |
| Status LED | GPIO2 (onboard) |

Buttons wire one leg to the GPIO and one to GND — internal pull-ups, no
resistors needed.

> **GPIO12 is deliberately unused.** It's a strapping pin (MTDI); held high at
> boot it selects 1.8 V flash and the board won't start. The ESP8266 version
> used it for a button — don't carry that over.

The display is optional; the firmware runs headless if it isn't found.

---

## Quick start

```bash
cd esp32_deauther/tools
./flash.sh --monitor
```

Installs `arduino-cli`, the ESP32 core and libraries, applies the required
linker flag, flashes the board, and opens the serial console.

Then:

```
twin manual "Free_WiFi" 1     open twin with a captive portal
twin creds                    show captured passwords
twin stop
```

Full command reference and a demo runbook: **[DEMO.md](DEMO.md)**
Build details and troubleshooting: **[esp32_deauther/BUILD.md](esp32_deauther/BUILD.md)**

---

## The one build gotcha

`esp_wifi_80211_tx()` refuses to send deauth frames — the SDK validates every
frame through `ieee80211_raw_frame_sanity_check()` inside `libnet80211.a`.
This firmware defines its own permissive version of that symbol, which needs
one linker flag:

```
-Wl,-zmuldefs
```

- **PlatformIO** — already in `platformio.ini`
- **Arduino IDE** — run `esp32_deauther/tools/enable_injection.sh` once

Without it the build fails with *multiple definition of
`ieee80211_raw_frame_sanity_check`*. Verified on Arduino-ESP32 **2.0.14** and
**3.3.11**.

That the protection is one vendor's driver policy — not anything in 802.11 —
is itself worth a slide.

---

## Interfaces

**Serial** (115200) — never disconnects, whatever the radio does. Use this
during a demo.

**Web dashboard** — join `esp32-lab` / `deauther`, open `http://192.168.4.1/`.
Tabs for Scan / SSIDs / Attack / Evil twin / Settings / Console. Drops out
when the radio changes channel; while an evil twin is running the console
moves to `http://192.168.4.1/admin`.

**OLED** — `UP`/`DOWN` move, `OK` selects, **hold `OK` to go back**. Includes
two zero-setup evil-twin demos so the whole thing runs from three buttons on
a power bank.

---

## Teaching notes

- **Deauth** — 802.11 management frames carry no authentication, so any radio
  can forge them. Run the same attack against WPA2 and then WPA3: it stops
  working. That's 802.11w / PMF, and it's the most valuable thing to show.
- **Evil twin, open** — no encryption was broken. The user typed the password
  into a page that looked official. The tell is that the network stopped
  asking for a password and started asking for it in a web form.
- **Evil twin, WPA2** — the passphrase proves the network knows a shared
  secret; it does *not* prove this AP is the legitimate one. Anyone holding
  the key is a perfect impersonator, and there is no tell at all. That's the
  argument for WPA3-SAE or 802.1X.
- **Beacon flood** — a network name proves nothing about who is running it.

---

## Status

Verified on ESP32-D0WD-V3 with Arduino-ESP32 3.3.11: injection available,
deauth transmitting, evil twin capturing end to end, beacons visible and
persistent in third-party scanners.

Known limits, and why they're not bugs, are in [CHANGELOG.md](CHANGELOG.md).

---

## Credits

Derived from **[SpacehuhnTech/esp8266_deauther](https://github.com/SpacehuhnTech/esp8266_deauther)**
by Stefan Kremser. The 802.11 frame templates are byte-for-byte the originals.

MIT — see [LICENSE](LICENSE).
