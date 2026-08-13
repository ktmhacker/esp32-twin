/*
   ESP32 Deauther (Education Build) - scanner

   Two very different jobs share this class:

   1. AP scan   - the normal WiFi.scanNetworks() call. Finds access points
                  by listening for their beacons. Fast, no special mode.

   2. Station scan / sniffer - promiscuous mode. Every frame in the air is
                  handed to a callback, and we work out which client is
                  talking to which AP by reading the ToDS/FromDS bits of
                  the frame control field.

   The sniffer callback runs in the WiFi driver task, not in loop(). It is
   not allowed to take a long time or touch the target lists directly, so
   it only copies the few bytes it needs into a queue that update() drains.
 */

#pragma once

#include <Arduino.h>
#include <esp_wifi.h>

#include "config.h"

enum class ScanMode : uint8_t {
    OFF,
    APS,        // beacon scan, then stop
    STATIONS,   // promiscuous, attribute clients to known APs
    SNIFFER     // promiscuous, count everything (blue-team view)
};

class Scanner {
    public:
        void begin();
        void update();

        void startAPScan();
        void startStationScan(uint32_t durationMs = DEFAULT_SCAN_TIME_MS, bool hop = true);
        void startSniffer(uint32_t durationMs = 0, bool hop = true);
        void stop();

        bool     isScanning() const { return scan_mode != ScanMode::OFF; }
        ScanMode mode() const       { return scan_mode; }
        String   modeStr() const;

        // ===== live counters ===== //
        uint32_t packetRate() const     { return packet_rate; }
        uint32_t deauthRate() const     { return deauth_rate; }
        uint32_t deauthsTotal() const   { return deauth_total; }
        uint32_t beaconRate() const     { return beacon_rate; }

        /* Seconds remaining, or 0 when running without a timeout. */
        uint32_t timeLeft() const;

        void resetCounters();

    private:
        static void snifferCallback(void* buf, wifi_promiscuous_pkt_type_t type);

        void drainQueue();
        void hopChannel();
        void finishAPScan();

        ScanMode scan_mode = ScanMode::OFF;

        uint32_t start_time    = 0;
        uint32_t duration      = 0;
        bool     channel_hop   = true;
        uint32_t last_hop      = 0;
        uint32_t last_counter  = 0;

        uint32_t packet_count = 0;
        uint32_t packet_rate  = 0;
        uint32_t deauth_count = 0;
        uint32_t deauth_rate  = 0;
        uint32_t deauth_total = 0;
        uint32_t beacon_count = 0;
        uint32_t beacon_rate  = 0;
};

extern Scanner scanner;
