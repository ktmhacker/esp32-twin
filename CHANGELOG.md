# Changelog

Versioning follows [Semantic Versioning](https://semver.org): `MAJOR.MINOR.PATCH`.

- **MAJOR** — a change that breaks existing wiring, commands or config
- **MINOR** — new capability, backwards compatible
- **PATCH** — fixes only

The firmware reports its own version on boot and in `status`; it is defined by
`DEAUTHER_VERSION` in `esp32_deauther/config.h`. **Keep that string and the
git tag in step with each other.**

---

## [1.0.0] — 2026-08-13

First working release. Verified on ESP32-D0WD-V3 with Arduino-ESP32 3.3.11.

### Added
- **ESP32 port** of the ESP8266 Deauther: scanner, deauth, beacon and probe
  floods, rebuilt for ESP-IDF
- **Evil twin** module, in three flavours:
  - open AP + captive portal that captures the passphrase
  - WPA2 AP with a known key — victims associate silently, no portal
  - clone of a scanned AP, optionally with paired deauth
- **Probe-response engine** so fake networks appear on phones, which scan
  actively rather than passively
- **Tabbed web dashboard** — Scan / SSIDs / Attack / Evil twin / Settings /
  Console, with live counters and checkbox selection
- **OLED menu** on 3 buttons, including two zero-setup evil-twin demos
- **Deauth detector** — counts deauth frames and flags a storm
- Admin console reachable at `/admin` while the twin holds port 80
- `tools/flash.sh` one-command build+flash, `tools/selftest.py` end-to-end
  verification, `DEMO.md` runbook, wiring diagram
- Boot banner reports the reset reason (brownout / watchdog / panic), which
  is the first thing to read when something misbehaves

### Fixed during bring-up
- Beacon BSSIDs were rerolled every second, so fake networks appeared as an
  endless parade of one-off APs and never settled in a scanner. Now stable
  per network.
- Deauth counter reported *rounds*, not frames — under-reporting by 2–4×.
- `loop()` never yielded during an attack, starving the idle task until the
  task watchdog rebooted the board seconds into every attack.
- Evil twin with a cloned BSSID was deauthing its own clients: the broadcast
  came *from* the BSSID victims were associated with, so they were evicted
  the moment they joined. BSSID cloning and paired deauth are now mutually
  exclusive.
- Captive-portal probes answered with `200 + HTML`; some Android builds read
  that as a broken network and showed no sign-in prompt. Now a `302`.
- Attacks could target the device's own AP, kicking off the operator.

### Known limitations
- Deauth has no effect on WPA3 or any network with 802.11w PMF enabled.
  This is the defence working, not a bug — and it is the most valuable thing
  to demonstrate.
- The web dashboard drops out whenever the radio changes channel; use the
  serial console during attacks.

---

## [Unreleased]

### Planned
- Laptop-side blue-team detector (deauth floods, evil twins, beacon spam)
