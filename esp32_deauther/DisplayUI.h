/*
   ESP32 Deauther (Education Build) - OLED menu

   Three buttons, wired exactly like the ESP8266 circuit (one leg to the
   GPIO, one to GND):

     UP    short = previous item        hold = scroll up fast
     DOWN  short = next item            hold = scroll down fast
     OK    short = select / toggle      hold = back one screen

   The whole UI is a plain state machine rather than a generic menu tree.
   It is more lines of code but a student can read one screen's draw() and
   input() and understand exactly what that screen does.
 */

#pragma once

#include <Arduino.h>

#include "config.h"

enum class Screen : uint8_t {
    INTRO,
    MAIN,
    SCAN,
    AP_LIST,
    STA_LIST,
    ATTACK,
    TWIN_PICK,
    TWIN_RUN,
    CREDS,
    MONITOR,
    INFO
};

class DisplayUI {
    public:
        void begin();
        void update();

        bool available() const { return present; }

        /* Forces a redraw on the next update, e.g. after the CLI changed
           something the screen is showing. */
        void invalidate() { dirty = true; }

    private:
        void readButtons();
        void draw();

        void onUp();
        void onDown();
        void onSelect();
        void onBack();

        void go(Screen s);
        void clampCursor(int count);

        // per-screen drawing
        void drawIntro();
        void drawMenu(const char* title, const char* const* items, int count);
        void drawAPList();
        void drawSTAList();
        void drawAttack();
        void drawTwinPick();
        void drawTwinRun();
        void drawCreds();
        void drawMonitor();
        void drawInfo();

        // helpers
        void header(const String& title);
        void row(int slot, const String& text, bool selected, bool marked);
        void scrollbar(int count);

        bool   present = false;
        bool   dirty   = true;

        Screen screen      = Screen::INTRO;
        bool   twin_with_deauth = false;  // which evil-twin flavour was picked
        int    cursor      = 0;   // highlighted item
        int    top         = 0;   // first visible item
        uint32_t last_draw = 0;
        uint32_t intro_at  = 0;

        struct ButtonState {
            uint8_t  pin;
            bool     down       = false;
            uint32_t changed_at = 0;
            uint32_t repeat_at  = 0;
            bool     hold_fired = false;
        };

        ButtonState btn_up;
        ButtonState btn_down;
        ButtonState btn_ok;
};

extern DisplayUI displayUI;
