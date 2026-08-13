/* ESP32 Deauther (Education Build) - target lists */

#include "Targets.h"

#include "utils.h"

#include <esp_system.h>

Targets targets;

// ===================== ACCESS POINTS ===================== //

int Targets::addAP(const char* ssid, const uint8_t* bssid, int32_t rssi, uint8_t channel, uint8_t enc) {
    int existing = findAP(bssid);

    if (existing >= 0) {
        // Refresh the volatile fields, keep the student's selection intact.
        aps[existing].rssi    = rssi;
        aps[existing].channel = channel;
        return existing;
    }

    if (ap_count >= MAX_APS) return -1;

    AccessPoint& a = aps[ap_count];

    strncpy(a.ssid, ssid ? ssid : "", 32);
    a.ssid[32] = 0;
    memcpy(a.bssid, bssid, 6);
    a.rssi     = rssi;
    a.channel  = channel;
    a.enc      = enc;
    a.selected = false;

    return ap_count++;
}

int Targets::findAP(const uint8_t* bssid) const {
    for (int i = 0; i < ap_count; i++) {
        if (macEqual(aps[i].bssid, bssid)) return i;
    }
    return -1;
}

int Targets::apSelectedCount() const {
    int n = 0;

    for (int i = 0; i < ap_count; i++) {
        if (aps[i].selected) n++;
    }
    return n;
}

AccessPoint* Targets::ap(int i) {
    if (i < 0 || i >= ap_count) return nullptr;
    return &aps[i];
}

const AccessPoint* Targets::ap(int i) const {
    if (i < 0 || i >= ap_count) return nullptr;
    return &aps[i];
}

void Targets::clearAPs() {
    ap_count = 0;
    // Station->AP indices are now dangling, so the stations have to go too.
    clearStations();
}

// ===================== STATIONS ===================== //

int Targets::addStation(const uint8_t* mac, int8_t apIndex, int32_t rssi) {
    int existing = findStation(mac);

    if (existing >= 0) {
        Station& s = stations[existing];

        s.packets++;
        s.lastSeen = millis();
        s.rssi     = rssi;
        if (s.ap < 0 && apIndex >= 0) s.ap = apIndex;
        return existing;
    }

    if (station_count >= MAX_STATIONS) return -1;

    Station& s = stations[station_count];

    memcpy(s.mac, mac, 6);
    s.ap       = apIndex;
    s.rssi     = rssi;
    s.packets  = 1;
    s.lastSeen = millis();
    s.selected = false;

    return station_count++;
}

int Targets::findStation(const uint8_t* mac) const {
    for (int i = 0; i < station_count; i++) {
        if (macEqual(stations[i].mac, mac)) return i;
    }
    return -1;
}

int Targets::stationSelectedCount() const {
    int n = 0;

    for (int i = 0; i < station_count; i++) {
        if (stations[i].selected) n++;
    }
    return n;
}

Station* Targets::station(int i) {
    if (i < 0 || i >= station_count) return nullptr;
    return &stations[i];
}

const Station* Targets::station(int i) const {
    if (i < 0 || i >= station_count) return nullptr;
    return &stations[i];
}

void Targets::clearStations() {
    station_count = 0;
}

// ===================== FAKE SSIDS ===================== //

bool Targets::addSSID(const char* ssid, bool wpa2) {
    if (ssid_count >= MAX_SSIDS) return false;

    FakeSSID& s = ssids[ssid_count];

    strncpy(s.ssid, ssid, 32);
    s.ssid[32] = 0;
    s.wpa2     = wpa2;

    // Stable for the life of the entry - see the note on FakeSSID.
    macRandom(s.bssid);

    ssid_count++;
    return true;
}

bool Targets::removeSSID(int i) {
    if (i < 0 || i >= ssid_count) return false;

    for (int j = i; j < ssid_count - 1; j++) ssids[j] = ssids[j + 1];
    ssid_count--;
    return true;
}

FakeSSID* Targets::ssid(int i) {
    if (i < 0 || i >= ssid_count) return nullptr;
    return &ssids[i];
}

void Targets::clearSSIDs() {
    ssid_count = 0;
}

void Targets::randomSSIDs(int n, bool wpa2) {
    static const char charset[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

    clearSSIDs();

    if (n > MAX_SSIDS) n = MAX_SSIDS;

    for (int i = 0; i < n; i++) {
        char name[7];

        for (int j = 0; j < 6; j++) name[j] = charset[esp_random() % (sizeof(charset) - 1)];
        name[6] = 0;
        addSSID(name, wpa2);
    }
}

// ===================== SELECTION ===================== //

void Targets::selectAP(int i, bool state) {
    if (i >= 0 && i < ap_count) aps[i].selected = state;
}

void Targets::selectAllAPs(bool state) {
    for (int i = 0; i < ap_count; i++) aps[i].selected = state;
}

void Targets::selectStation(int i, bool state) {
    if (i >= 0 && i < station_count) stations[i].selected = state;
}

void Targets::selectAllStations(bool state) {
    for (int i = 0; i < station_count; i++) stations[i].selected = state;
}

void Targets::clearAll() {
    clearAPs();
    clearStations();
    clearSSIDs();
}
