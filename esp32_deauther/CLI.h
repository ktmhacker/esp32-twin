/*
   ESP32 Deauther (Education Build) - command interface

   One parser serves both the serial console and the web dashboard, so
   anything a student can click they can also type, and a lab writeup can
   quote exact commands.
 */

#pragma once

#include <Arduino.h>

class CLI {
    public:
        void begin();
        void update();

        /* Runs one command line. Output goes to Serial; the returned string
           is what the web UI shows. */
        String exec(String line);

        void printHelp();
        void printStatus();
        void printAPs();
        void printStations();
        void printSSIDs();

    private:
        String buffer;
};

extern CLI cli;
