/*
   ESP32 Deauther (Education Build) - target lists

   Fixed-size arrays rather than the linked list the ESP8266 build used.
   On a device that runs for a whole lab session while a sniffer hammers it
   with callbacks, a preallocated array cannot fragment the heap and cannot
   fail an allocation halfway through an attack.
 */

#pragma once

#include <Arduino.h>

#include "config.h"

struct AccessPoint {
    char     ssid[33];
    uint8_t  bssid[6];
    int32_t  rssi;
    uint8_t  channel;
    uint8_t  enc;
    bool     selected;
};

struct Station {
    uint8_t  mac[6];
    int8_t   ap;         // index into the AP list, -1 = AP unknown
    int32_t  rssi;
    uint32_t packets;
    uint32_t lastSeen;   // millis()
    bool     selected;
};

/* A fake network the beacon/probe flood advertises.

   The BSSID is assigned once, when the entry is created, and never changes
   while the entry lives. That matters more than it looks: a scanner keys a
   network on its BSSID, so a fake AP whose MAC keeps changing shows up as
   an endless parade of one-off networks that flicker in and out. Holding
   the BSSID steady is what makes the fake networks sit in a phone's WiFi
   list and stay there. */
struct FakeSSID {
    char    ssid[33];
    bool    wpa2;
    uint8_t bssid[6];
};

class Targets {
    public:
        // ===== access points ===== //
        int  addAP(const char* ssid, const uint8_t* bssid, int32_t rssi, uint8_t channel, uint8_t enc);
        int  findAP(const uint8_t* bssid) const;
        int  apCount() const { return ap_count; }
        int  apSelectedCount() const;
        AccessPoint* ap(int i);
        const AccessPoint* ap(int i) const;
        void clearAPs();

        // ===== stations ===== //
        int  addStation(const uint8_t* mac, int8_t apIndex, int32_t rssi);
        int  findStation(const uint8_t* mac) const;
        int  stationCount() const { return station_count; }
        int  stationSelectedCount() const;
        Station* station(int i);
        const Station* station(int i) const;
        void clearStations();

        // ===== fake SSIDs (beacon / probe flood) ===== //
        bool addSSID(const char* ssid, bool wpa2);
        bool removeSSID(int i);
        int  ssidCount() const { return ssid_count; }
        FakeSSID* ssid(int i);
        void clearSSIDs();
        /* Fills the list with `n` random 6-char names, like the ESP8266
           build's "random mode". Handy for the beacon-spam demo. */
        void randomSSIDs(int n, bool wpa2);

        // ===== selection ===== //
        void selectAP(int i, bool state);
        void selectAllAPs(bool state);
        void selectStation(int i, bool state);
        void selectAllStations(bool state);

        void clearAll();

    private:
        AccessPoint aps[MAX_APS];
        int         ap_count = 0;

        Station     stations[MAX_STATIONS];
        int         station_count = 0;

        FakeSSID    ssids[MAX_SSIDS];
        int         ssid_count = 0;
};

extern Targets targets;
