/*
   ESP32 Deauther (Education Build) - admin web interface

   Runs on the "control" access point defined in config.h. It is a thin
   shell over the CLI: every button issues the same command a student could
   type, and /api/state is the whole device state as one JSON document.

   The evil twin needs port 80 for its captive portal, so exactly one of
   the two servers is up at a time. EvilTwin::start() calls stop() here and
   EvilTwin::stop() calls start() again.
 */

#pragma once

#include <Arduino.h>

class WebUI {
    public:
        void begin();
        void update();

        void start();
        void stop();

        bool isRunning() const { return running; }

        /* Public because the evil twin's portal server also serves the
           admin console at /admin, so it needs the same state document. */
        String stateJSON();

    private:
        void   setupRoutes();

        bool running = false;
        bool routes_done = false;
};

extern WebUI webUI;
