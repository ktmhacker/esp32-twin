/*
   ESP32 Deauther (Education Build)
   Board target: ESP32 classic (WROOM-32 / DevKitC / DevKitV1)

   Pin map is a direct translation of the NodeMCU circuit used by the
   ESP8266 version (see ../circuit.png). Two pins had to move because the
   ESP8266 numbers are unsafe on ESP32:

     Function   ESP8266 (circuit.png)   ESP32 (this build)   Why it changed
     --------   ---------------------   ------------------   ------------------------------
     OLED SDA   GPIO5  (D1)             GPIO21               ESP32 hardware-I2C default
     OLED SCL   GPIO4  (D2)             GPIO22               ESP32 hardware-I2C default
     BTN UP     GPIO14 (D5)             GPIO14               unchanged
     BTN DOWN   GPIO12 (D6)             GPIO27               GPIO12 is a strapping pin (MTDI).
                                                             Held high at boot it selects a
                                                             1.8V flash voltage and the board
                                                             will not boot. Never put a
                                                             pull-up button on it.
     BTN OK     GPIO13 (D7)             GPIO13               unchanged

   Buttons are still wired exactly the same way: one leg to the GPIO, the
   other leg to GND. Internal pull-ups are enabled in software, so no
   external resistors are needed.
 */

#pragma once

#define DEAUTHER_VERSION "ESP32 Deauther 1.0 (edu)"

// ========== SERIAL ========== //
#define SERIAL_BAUD 115200

// ========== ADMIN ACCESS POINT ========== //
// The control interface. Students connect to this to reach the web UI.
#define ADMIN_AP_SSID     "esp32-lab"
#define ADMIN_AP_PASSWORD "deauther"   // min 8 chars, or "" for an open AP
#define ADMIN_AP_CHANNEL  1
#define ADMIN_AP_HIDDEN   false

// ========== DISPLAY ========== //
// Comment out to build without the OLED (buttons are ignored too).
// The PlatformIO "esp32dev-headless" env defines HEADLESS_BUILD to do the
// same thing without editing this file.
#ifndef HEADLESS_BUILD
  #define USE_DISPLAY
#endif

#define OLED_SDA     21
#define OLED_SCL     22
#define OLED_ADDR    0x3C
#define OLED_WIDTH   128
#define OLED_HEIGHT  64
#define OLED_RESET   -1   // SSD1306 modules with no RESET pin

// ========== BUTTONS ========== //
// Wired to GND, active LOW, internal pull-ups.
#define BUTTON_UP    14
#define BUTTON_DOWN  27
#define BUTTON_OK    13

#define BUTTON_DEBOUNCE_MS   35
#define BUTTON_HOLD_MS       600   // press longer than this = "hold"
#define BUTTON_REPEAT_MS     140   // auto-repeat rate while held

// ========== STATUS LED ========== //
// Most DevKitC clones have a blue LED on GPIO2. Set to -1 to disable.
#define LED_PIN          2
#define LED_ACTIVE_HIGH  true

// ========== SCANNER ========== //
#define CHANNEL_MIN       1
#define CHANNEL_MAX       13     // 14 is Japan-only; raise it if your region allows
#define MAX_APS           48
#define MAX_STATIONS      64
#define MAX_SSIDS         32

#define DEFAULT_SCAN_TIME_MS      15000   // station sniff duration
#define DEFAULT_CHANNEL_HOP_MS    250     // dwell time per channel while hopping

// ========== ATTACK ========== //
/* Transmit power in dBm (2.0 - 20.0).

   At 20 dBm the radio draws 250-300 mA in bursts. On a thin USB cable, an
   unpowered hub, or a weak laptop port that sags the 3V3 rail far enough
   for the brownout detector to reset the chip the moment an attack starts
   - which looks like "the attack fails and the ESP disconnects".

   If the boot banner reports BROWNOUT, drop this to 14, use a better
   cable, or power the board from a proper supply. 17 dBm is still plenty
   for a classroom and roughly halves the peak draw versus 20.            */
#define DEFAULT_TX_POWER_DBM 14.0f

#define DEAUTHS_PER_TARGET   50    // deauth rounds per target per second (runtime: "deauthrate")
#define DEAUTH_REASON        1     // 1 = unspecified, 7 = class-3 frame from nonassociated STA
#define BEACON_INTERVAL_MS   100   // 100 or 1000
#define PROBES_PER_SSID      3

// ========== EVIL TWIN ========== //
#define MAX_CREDS            16    // captured entries kept in RAM
#define PORTAL_LOG_FILE      "/creds.txt"
#define EVILTWIN_CLONE_BSSID true  // also spoof the target's MAC on the rogue AP

/* Defaults for "twin demo" - a self-contained WPA2 twin you can stand up
   without needing a real network's key.

   WPA2-PSK has a hard 8-character minimum (IEEE 802.11i); the radio simply
   refuses anything shorter, so "123456" cannot be used. */
#define TWIN_PORTAL_SSID "Free_WiFi"   // instant open/portal twin
#define TWIN_DEMO_SSID "etwin"
#define TWIN_DEMO_KEY  "12345678"
#define WPA2_MIN_KEY_LEN 8

// ========== SAFETY / CLASSROOM ========== //
// Every attack start/stop is timestamped on serial so an instructor can
// follow along and students have an audit trail for their lab report.
#define ATTACK_AUDIT_LOG true
