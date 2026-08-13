/* =====================================================================
   ESP32 Deauther - Education Build

   A port of spacehuhntech/esp8266_deauther to the ESP32, with an evil
   twin module added, written for a classroom WiFi-security unit.

   Hardware: ESP32 classic (WROOM-32 / DevKitC), SSD1306 128x64 OLED,
             three push buttons. See config.h for the pin map and README.md
             for the wiring diagram.

   ---------------------------------------------------------------------
   This transmits forged 802.11 management frames. That is legal to do to
   networks and devices you own or have written permission to test, and
   illegal almost everywhere else - including against the campus network,
   the neighbours, and anything a student did not bring in themselves.
   Run it in a lab with a dedicated router and dedicated client devices.
   ---------------------------------------------------------------------

   MIT licensed, same as the ESP8266 project it is derived from.
   ===================================================================== */

#include "config.h"

#include "Attack.h"
#include "CLI.h"
#include "DisplayUI.h"
#include "EvilTwin.h"
#include "Scanner.h"
#include "Targets.h"
#include "WebUI.h"
#include "raw80211.h"
#include "utils.h"

#include <WiFi.h>
#include <LittleFS.h>
#include <esp_wifi.h>

// ===================== STATUS LED ===================== //

namespace {
    uint32_t led_time  = 0;
    bool     led_state = false;

    void ledWrite(bool on) {
#if LED_PIN >= 0
        digitalWrite(LED_PIN, (LED_ACTIVE_HIGH ? on : !on) ? HIGH : LOW);
#endif
    }

    void ledSetup() {
#if LED_PIN >= 0
        pinMode(LED_PIN, OUTPUT);
        ledWrite(false);
#endif
    }

    /* The LED is the only feedback you get with the OLED unplugged, so the
       blink rate encodes what the device is doing:
         solid-ish slow  - idle
         1 Hz            - scanning
         5 Hz            - attacking
         steady on       - evil twin serving a portal                     */
    void ledUpdate() {
#if LED_PIN >= 0
        uint32_t period;

        if (evilTwin.isRunning())      period = 0;      // solid
        else if (attack.anyRunning())  period = 100;
        else if (scanner.isScanning()) period = 500;
        else                           period = 2000;

        if (period == 0) {
            ledWrite(true);
            return;
        }

        if (millis() - led_time >= period) {
            led_time  = millis();
            led_state = !led_state;
            ledWrite(led_state);
        }
#endif
    }

    /* Why the chip last restarted. This is the single most useful line in
       the log when an attack "fails": it distinguishes a firmware crash
       from a watchdog hang from the power supply sagging under TX load. */
    const char* resetReasonStr() {
        switch (esp_reset_reason()) {
            case ESP_RST_POWERON:   return "power-on (normal)";
            case ESP_RST_EXT:       return "reset pin";
            case ESP_RST_SW:        return "software restart (normal after flashing)";
            case ESP_RST_PANIC:     return "PANIC - firmware crashed, see backtrace above";
            case ESP_RST_INT_WDT:   return "interrupt watchdog - firmware hung in an ISR";
            case ESP_RST_TASK_WDT:  return "TASK WATCHDOG - loop() starved the scheduler";
            case ESP_RST_WDT:       return "watchdog";
            case ESP_RST_BROWNOUT:  return "BROWNOUT - supply voltage sagged under load";
            case ESP_RST_DEEPSLEEP: return "deep sleep wake";
            default:                return "unknown";
        }
    }

    void banner() {
        Serial.println();
        Serial.println(F("==================================================="));
        Serial.println(F("  " DEAUTHER_VERSION));
        Serial.println(F("  WiFi security teaching tool"));
        Serial.println(F("==================================================="));
        Serial.printf("  last reset: %s\r\n", resetReasonStr());
        Serial.println(F("==================================================="));
        Serial.println(F("  Transmits forged 802.11 management frames."));
        Serial.println(F("  Use only on networks and devices you own or are"));
        Serial.println(F("  explicitly authorised to test."));
        Serial.println(F("==================================================="));
    }
}

// ===================== SETUP ===================== //

void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(200);

    banner();

    ledSetup();

    // format_on_fail = true: a fresh board has no filesystem yet, and the
    // only thing stored there is the captured-credential log.
    if (!LittleFS.begin(true)) {
        Serial.println(F("[fs] LittleFS unavailable - capture log disabled"));
    }

    /*
       AP+STA is required, not optional:
         - the softAP interface is what esp_wifi_80211_tx() transmits on
         - the STA interface is what WiFi.scanNetworks() needs
     */
    WiFi.mode(WIFI_AP_STA);
    WiFi.setSleep(false);   // sleeping radio drops injected frames

    webUI.begin();          // brings up the admin AP and the dashboard
    raw80211::begin();      // promiscuous + injection, after the AP exists
    scanner.begin();
    attack.begin();
    evilTwin.begin();
    cli.begin();
    displayUI.begin();

    if (!raw80211::injectionAvailable()) {
        Serial.println();
        Serial.println(F("[!] INJECTION SELF-TEST FAILED"));
        Serial.println(F("[!] The WiFi driver rejected a deauth frame. Scanning and the"));
        Serial.println(F("[!] evil twin still work; deauth and beacon flood will not."));
        Serial.println(F("[!] See README.md -> 'Injection self-test failed'."));
        Serial.println();
    }

    Serial.println();
    Serial.println(F("ready. type 'help' for commands."));
    Serial.print(F("> "));
}

// ===================== LOOP ===================== //

void loop() {
    cli.update();        // serial console
    scanner.update();    // AP scan / sniffer bookkeeping
    attack.update();     // frame transmission
    evilTwin.update();   // captive portal + paired deauth
    webUI.update();      // admin dashboard
    displayUI.update();  // OLED + buttons
    ledUpdate();

    const bool busy = scanner.isScanning() || attack.anyRunning() || evilTwin.isRunning();

    /*
       Scanning and attacking move the radio off the admin AP's channel,
       which drops anyone using the web dashboard. Park it back the moment
       the last job finishes so the dashboard becomes reachable again.

       Edge-triggered on purpose: a manual 'channel N' from the console is
       not a transition, so this will not fight it.
     */
    static bool was_busy = false;

    if (was_busy && !busy) raw80211::setChannel(ADMIN_AP_CHANNEL, true);
    was_busy = busy;

    /*
       ALWAYS yield, including mid-attack.

       An earlier version skipped this while attacking, on the theory that
       Attack::update() needed to be called back as fast as possible. That
       was a bug: the Arduino loop task then never sleeps, the idle task on
       its core never runs, and the task watchdog reboots the board a few
       seconds into every attack - which looks exactly like "the attack
       fails and the ESP's WiFi drops".

       It costs nothing. One tick caps the loop at ~1000 Hz, and each pass
       can emit up to 4 frames, so the ceiling is ~4000 frames/s - far more
       than the radio will actually push out.
     */
    delay(1);
}
