/* ESP32 Deauther (Education Build) - OLED menu */

#include "DisplayUI.h"

#include "Attack.h"
#include "EvilTwin.h"
#include "Scanner.h"
#include "Targets.h"
#include "raw80211.h"
#include "utils.h"

DisplayUI displayUI;

#ifdef USE_DISPLAY

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace {
    Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET);

    constexpr int ROW_H     = 10;   // pixels per list row
    constexpr int ROW_TOP   = 14;   // first row starts below the header
    constexpr int ROWS      = 5;    // visible list rows
    constexpr int LIST_W    = 122;  // width left of the scrollbar

    const char* MAIN_ITEMS[]   = { "Scan", "Access points", "Stations", "Attacks",
                                   "Evil twin", "Monitor", "Info" };
    const char* SCAN_ITEMS[]   = { "Scan access points", "Scan stations 20s",
                                   "Sniffer (deauth det.)", "Stop scan" };
    const char* ATTACK_ITEMS[] = { "Deauth selected", "Deauth ALL", "Beacon flood",
                                   "Probe flood", "Stop all attacks" };
    /* The first two need no scan and no setup - they are the demos you can
       run straight from the buttons with the board on a power bank. */
    const char* TWINRUN_ITEMS[]= { "Portal: " TWIN_PORTAL_SSID,
                                   "WPA2 demo: " TWIN_DEMO_SSID,
                                   "Clone AP (quiet)",
                                   "Clone AP + deauth",
                                   "Captured passwords",
                                   "Stop evil twin" };
    constexpr int TWINRUN_COUNT = 6;

    int itemCount(Screen s) {
        switch (s) {
            case Screen::MAIN:      return 7;
            case Screen::SCAN:      return 4;
            case Screen::ATTACK:    return 5;
            case Screen::TWIN_RUN:  return TWINRUN_COUNT;
            case Screen::AP_LIST:   return targets.apCount();
            case Screen::STA_LIST:  return targets.stationCount();
            case Screen::TWIN_PICK: return targets.apCount();
            case Screen::CREDS:     return evilTwin.credCount();
            default:                return 0;
        }
    }
}

// ===================== LIFECYCLE ===================== //

void DisplayUI::begin() {
    btn_up.pin   = BUTTON_UP;
    btn_down.pin = BUTTON_DOWN;
    btn_ok.pin   = BUTTON_OK;

    pinMode(btn_up.pin,   INPUT_PULLUP);
    pinMode(btn_down.pin, INPUT_PULLUP);
    pinMode(btn_ok.pin,   INPUT_PULLUP);

    Wire.begin(OLED_SDA, OLED_SCL);

    if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
        Serial.println(F("[oled] not found at the configured address - running headless"));
        Serial.printf("[oled] checked SDA=%d SCL=%d addr=0x%02X\r\n", OLED_SDA, OLED_SCL, OLED_ADDR);
        present = false;
        return;
    }

    present  = true;
    intro_at = millis();

    oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(1);
    oled.clearDisplay();
    oled.display();

    Serial.println(F("[oled] ready"));
}

void DisplayUI::update() {
    if (!present) return;

    readButtons();

    if (screen == Screen::INTRO && millis() - intro_at > 2000) go(Screen::MAIN);

    // Live screens repaint on a timer; menus only when something changed.
    const bool live = (screen == Screen::MONITOR || screen == Screen::TWIN_PICK ||
                       screen == Screen::AP_LIST || screen == Screen::STA_LIST ||
                       screen == Screen::CREDS   || screen == Screen::INTRO);

    if (dirty || (live && millis() - last_draw > 400)) {
        draw();
        dirty     = false;
        last_draw = millis();
    }
}

// ===================== BUTTONS ===================== //

void DisplayUI::readButtons() {
    const uint32_t now = millis();

    struct Entry { ButtonState* b; void (DisplayUI::*shortPress)(); bool repeats; };

    Entry entries[3] = {
        { &btn_up,   &DisplayUI::onUp,     true  },
        { &btn_down, &DisplayUI::onDown,   true  },
        { &btn_ok,   &DisplayUI::onSelect, false }
    };

    for (auto& e : entries) {
        ButtonState* b = e.b;
        const bool   pressed = (digitalRead(b->pin) == LOW);   // active low

        if (pressed != b->down) {
            if (now - b->changed_at < BUTTON_DEBOUNCE_MS) continue;

            b->changed_at = now;
            b->down       = pressed;

            if (pressed) {
                b->hold_fired = false;
                b->repeat_at  = now + BUTTON_HOLD_MS;
            } else if (!b->hold_fired) {
                // Released before it counted as a hold -> normal click.
                (this->*e.shortPress)();
            }
            continue;
        }

        if (!pressed) continue;

        // Still held down.
        if (b == &btn_ok) {
            if (!b->hold_fired && now - b->changed_at >= BUTTON_HOLD_MS) {
                b->hold_fired = true;
                onBack();
            }
        } else if (e.repeats && now >= b->repeat_at) {
            b->hold_fired = true;              // suppress the click on release
            b->repeat_at  = now + BUTTON_REPEAT_MS;
            (this->*e.shortPress)();
        }
    }
}

// ===================== NAVIGATION ===================== //

void DisplayUI::go(Screen s) {
    screen = s;
    cursor = 0;
    top    = 0;
    dirty  = true;
}

void DisplayUI::clampCursor(int count) {
    if (count <= 0) { cursor = 0; top = 0; return; }

    if (cursor < 0)      cursor = count - 1;
    if (cursor >= count) cursor = 0;

    if (cursor < top)            top = cursor;
    if (cursor >= top + ROWS)    top = cursor - ROWS + 1;
    if (top < 0)                 top = 0;
}

void DisplayUI::onUp() {
    cursor--;
    clampCursor(itemCount(screen));
    dirty = true;
}

void DisplayUI::onDown() {
    cursor++;
    clampCursor(itemCount(screen));
    dirty = true;
}

void DisplayUI::onBack() {
    switch (screen) {
        case Screen::MAIN:
            break;                     // already home
        case Screen::TWIN_PICK:
            go(Screen::TWIN_RUN);
            break;
        case Screen::CREDS:
            go(Screen::TWIN_RUN);
            break;
        default:
            go(Screen::MAIN);
            break;
    }
}

void DisplayUI::onSelect() {
    dirty = true;

    switch (screen) {
        case Screen::INTRO:
            go(Screen::MAIN);
            break;

        case Screen::MAIN:
            switch (cursor) {
                case 0: go(Screen::SCAN);      break;
                case 1: go(Screen::AP_LIST);   break;
                case 2: go(Screen::STA_LIST);  break;
                case 3: go(Screen::ATTACK);    break;
                case 4: go(Screen::TWIN_RUN);  break;
                case 5: go(Screen::MONITOR);   break;
                case 6: go(Screen::INFO);      break;
            }
            break;

        case Screen::SCAN:
            switch (cursor) {
                case 0: scanner.startAPScan();                 break;
                case 1: scanner.startStationScan(20000, true); break;
                case 2: scanner.startSniffer(0, true);         break;
                case 3: scanner.stop();                        break;
            }
            go(Screen::MONITOR);
            break;

        case Screen::AP_LIST: {
            AccessPoint* a = targets.ap(cursor);
            if (a) a->selected = !a->selected;
            break;
        }

        case Screen::STA_LIST: {
            Station* s = targets.station(cursor);
            if (s) s->selected = !s->selected;
            break;
        }

        case Screen::ATTACK:
            switch (cursor) {
                case 0: attack.deauthRunning() ? attack.stopDeauth() : attack.startDeauth(false); break;
                case 1: attack.deauthRunning() ? attack.stopDeauth() : attack.startDeauth(true);  break;
                case 2: attack.beaconRunning() ? attack.stopBeacon() : attack.startBeacon();      break;
                case 3: attack.probeRunning()  ? attack.stopProbe()  : attack.startProbe();       break;
                case 4: attack.stopAll();                                                         break;
            }
            break;

        case Screen::TWIN_RUN:
            switch (cursor) {
                case 0:
                    // Instant open twin with a captive portal - no scan needed.
                    evilTwin.startManual(TWIN_PORTAL_SSID, 1, false, nullptr);
                    break;
                case 1:
                    // Instant WPA2 twin - proves the radio makes a real
                    // encrypted network on demand.
                    evilTwin.startManual(TWIN_DEMO_SSID, 1, false, TWIN_DEMO_KEY);
                    break;
                case 2:
                case 3:
                    // Clone a scanned AP; remember which flavour was picked.
                    twin_with_deauth = (cursor == 3);
                    go(Screen::TWIN_PICK);
                    break;
                case 4: go(Screen::CREDS);  break;
                case 5: evilTwin.stop();    break;
            }
            break;

        case Screen::TWIN_PICK:
            if (targets.ap(cursor)) {
                evilTwin.start(cursor, twin_with_deauth);
                go(Screen::TWIN_RUN);
            }
            break;

        default:
            go(Screen::MAIN);
            break;
    }
}

// ===================== DRAWING PRIMITIVES ===================== //

void DisplayUI::header(const String& title) {
    oled.fillRect(0, 0, OLED_WIDTH, 11, SSD1306_WHITE);
    oled.setTextColor(SSD1306_BLACK);

    /* Back is a long press on OK, which is invisible unless we say so.
       Any screen other than the main menu shows a left chevron, and the
       intro screen spells the gesture out in full. */
    const bool canGoBack = (screen != Screen::MAIN && screen != Screen::INTRO);

    oled.setCursor(2, 2);
    if (canGoBack) oled.print((char)0x11);   // solid left triangle
    oled.setCursor(canGoBack ? 10 : 2, 2);
    oled.print(title.substring(0, canGoBack ? 14 : 15));

    // Channel indicator, top right.
    String ch = "c" + String(raw80211::getChannel());
    oled.setCursor(OLED_WIDTH - (ch.length() * 6) - 2, 2);
    oled.print(ch);

    oled.setTextColor(SSD1306_WHITE);
}

void DisplayUI::row(int slot, const String& text, bool selected, bool marked) {
    const int y = ROW_TOP + slot * ROW_H;

    if (selected) {
        oled.fillRect(0, y - 1, LIST_W, ROW_H, SSD1306_WHITE);
        oled.setTextColor(SSD1306_BLACK);
    } else {
        oled.setTextColor(SSD1306_WHITE);
    }

    oled.setCursor(2, y);
    oled.print(marked ? "*" : " ");
    oled.print(text.substring(0, 19));
    oled.setTextColor(SSD1306_WHITE);
}

void DisplayUI::scrollbar(int count) {
    if (count <= ROWS) return;

    const int trackTop = ROW_TOP - 1;
    const int trackH   = ROWS * ROW_H;
    const int barH     = max(4, (trackH * ROWS) / count);
    const int barY     = trackTop + (trackH - barH) * top / max(1, count - ROWS);

    oled.drawRect(OLED_WIDTH - 4, trackTop, 4, trackH, SSD1306_WHITE);
    oled.fillRect(OLED_WIDTH - 4, barY, 4, barH, SSD1306_WHITE);
}

// ===================== SCREENS ===================== //

void DisplayUI::draw() {
    oled.clearDisplay();

    switch (screen) {
        case Screen::INTRO:     drawIntro();   break;
        case Screen::MAIN:      drawMenu("Main", MAIN_ITEMS, 7);       break;
        case Screen::SCAN:      drawMenu("Scan", SCAN_ITEMS, 4);       break;
        case Screen::ATTACK:    drawAttack();  break;
        case Screen::AP_LIST:   drawAPList();  break;
        case Screen::STA_LIST:  drawSTAList(); break;
        case Screen::TWIN_RUN:  drawTwinRun(); break;
        case Screen::TWIN_PICK: drawTwinPick();break;
        case Screen::CREDS:     drawCreds();   break;
        case Screen::MONITOR:   drawMonitor(); break;
        case Screen::INFO:      drawInfo();    break;
    }

    oled.display();
}

void DisplayUI::drawIntro() {
    oled.setTextSize(2);
    oled.setCursor(6, 12);
    oled.print(F("ESP32"));
    oled.setTextSize(1);
    oled.setCursor(6, 32);
    oled.print(F("Deauther / lab"));
    oled.setCursor(6, 44);
    oled.print(F("OK=select  hold=back"));
    oled.setCursor(6, 55);
    oled.print(F("authorised use only"));
}

void DisplayUI::drawMenu(const char* title, const char* const* items, int count) {
    header(title);
    clampCursor(count);

    for (int i = 0; i < ROWS && top + i < count; i++) {
        row(i, items[top + i], top + i == cursor, false);
    }
    scrollbar(count);
}

void DisplayUI::drawAPList() {
    header("APs (" + String(targets.apCount()) + ")");

    if (targets.apCount() == 0) {
        oled.setCursor(4, 26);
        oled.print(F("empty - run a scan"));
        return;
    }

    clampCursor(targets.apCount());

    for (int i = 0; i < ROWS && top + i < targets.apCount(); i++) {
        AccessPoint* a = targets.ap(top + i);
        String label = sanitizeSSID(String(a->ssid));

        label = padRight(label.substring(0, 13), 13) + padLeft(String(a->rssi), 4);
        row(i, label, top + i == cursor, a->selected);
    }
    scrollbar(targets.apCount());
}

void DisplayUI::drawSTAList() {
    header("Clients (" + String(targets.stationCount()) + ")");

    if (targets.stationCount() == 0) {
        oled.setCursor(4, 26);
        oled.print(F("empty - scan clients"));
        return;
    }

    clampCursor(targets.stationCount());

    for (int i = 0; i < ROWS && top + i < targets.stationCount(); i++) {
        Station* s = targets.station(top + i);
        // Last three MAC octets are enough to tell devices apart on screen.
        String label = macToStr(s->mac).substring(9) + " " + padLeft(String(s->rssi), 4);

        row(i, label, top + i == cursor, s->selected);
    }
    scrollbar(targets.stationCount());
}

void DisplayUI::drawAttack() {
    header("Attacks");
    clampCursor(5);

    const bool state[5] = {
        attack.deauthRunning(), attack.deauthRunning(),
        attack.beaconRunning(), attack.probeRunning(), false
    };

    for (int i = 0; i < ROWS && top + i < 5; i++) {
        int idx = top + i;
        String label = padRight(String(ATTACK_ITEMS[idx]), 15);

        if (idx < 4) label += state[idx] ? " ON" : "off";
        row(i, label, idx == cursor, state[idx]);
    }
}

void DisplayUI::drawTwinRun() {
    /* Six entries fill every row, so the running state goes in the title
       bar rather than a bottom strip that would overlap the last item. */
    if (evilTwin.isRunning()) {
        header("RUN " + String(evilTwin.clientCount()) + "cl "
               + String(evilTwin.credCount()) + "pw");
    } else {
        header("Evil twin");
    }

    clampCursor(TWINRUN_COUNT);

    for (int i = 0; i < ROWS && top + i < TWINRUN_COUNT; i++) {
        row(i, TWINRUN_ITEMS[top + i], top + i == cursor,
            evilTwin.isRunning() && top + i == 5);
    }
    scrollbar(TWINRUN_COUNT);
}

void DisplayUI::drawTwinPick() {
    header("Clone which AP?");

    if (targets.apCount() == 0) {
        oled.setCursor(4, 26);
        oled.print(F("empty - run a scan"));
        return;
    }

    clampCursor(targets.apCount());

    for (int i = 0; i < ROWS && top + i < targets.apCount(); i++) {
        AccessPoint* a = targets.ap(top + i);
        String label = padRight(sanitizeSSID(String(a->ssid)).substring(0, 14), 14)
                       + "c" + String(a->channel);

        row(i, label, top + i == cursor, false);
    }
    scrollbar(targets.apCount());
}

void DisplayUI::drawCreds() {
    header("Captured (" + String(evilTwin.credCount()) + ")");

    if (evilTwin.credCount() == 0) {
        oled.setCursor(4, 26);
        oled.print(F("nothing captured"));
        return;
    }

    clampCursor(evilTwin.credCount());

    // One capture per two rows: network on top, password below.
    int slot = 0;

    for (int i = top; i < evilTwin.credCount() && slot < ROWS - 1; i++, slot += 2) {
        Credential* c = evilTwin.cred(i);

        row(slot,     sanitizeSSID(String(c->ssid)), i == cursor, false);
        row(slot + 1, " " + String(c->password), false, false);
    }
    scrollbar(evilTwin.credCount());
}

void DisplayUI::drawMonitor() {
    header("Monitor");

    oled.setCursor(2, 14);
    oled.printf("scan  %s", scanner.modeStr().c_str());

    oled.setCursor(2, 24);
    oled.printf("pkt/s %lu", (unsigned long)scanner.packetRate());

    oled.setCursor(2, 34);
    oled.printf("deauth %lu/s (%lu)",
                (unsigned long)scanner.deauthRate(),
                (unsigned long)scanner.deauthsTotal());

    oled.setCursor(2, 44);
    oled.printf("tx    %lu f/s", (unsigned long)attack.totalPps());

    oled.setCursor(2, 54);
    oled.printf("AP %d  STA %d", targets.apCount(), targets.stationCount());

    // A deauth storm is the one thing worth shouting about on a tiny screen.
    if (scanner.deauthRate() > 5) {
        oled.fillRect(84, 42, 44, 22, SSD1306_WHITE);
        oled.setTextColor(SSD1306_BLACK);
        oled.setCursor(88, 46);
        oled.print(F("DEAUTH"));
        oled.setCursor(88, 55);
        oled.print(F("STORM"));
        oled.setTextColor(SSD1306_WHITE);
    }
}

void DisplayUI::drawInfo() {
    header("Info");

    oled.setCursor(2, 14);
    oled.print(F(DEAUTHER_VERSION));
    oled.setCursor(2, 24);
    oled.printf("AP  %s", ADMIN_AP_SSID);
    oled.setCursor(2, 34);
    oled.print(F("http://192.168.4.1"));
    oled.setCursor(2, 44);
    oled.printf("inject %s", raw80211::injectionAvailable() ? "OK" : "BLOCKED");
    oled.setCursor(2, 54);
    oled.printf("heap %u  up %lus", ESP.getFreeHeap(), (unsigned long)(millis() / 1000));
}

#else  // USE_DISPLAY not defined

void DisplayUI::begin()  { present = false; }
void DisplayUI::update() {}
void DisplayUI::readButtons() {}
void DisplayUI::draw() {}
void DisplayUI::onUp() {}
void DisplayUI::onDown() {}
void DisplayUI::onSelect() {}
void DisplayUI::onBack() {}
void DisplayUI::go(Screen s) { screen = s; }
void DisplayUI::clampCursor(int) {}
void DisplayUI::drawIntro() {}
void DisplayUI::drawMenu(const char*, const char* const*, int) {}
void DisplayUI::drawAPList() {}
void DisplayUI::drawSTAList() {}
void DisplayUI::drawAttack() {}
void DisplayUI::drawTwinPick() {}
void DisplayUI::drawTwinRun() {}
void DisplayUI::drawCreds() {}
void DisplayUI::drawMonitor() {}
void DisplayUI::drawInfo() {}
void DisplayUI::header(const String&) {}
void DisplayUI::row(int, const String&, bool, bool) {}
void DisplayUI::scrollbar(int) {}

#endif // USE_DISPLAY
