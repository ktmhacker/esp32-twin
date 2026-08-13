/* ESP32 Deauther (Education Build) - scanner */

#include "Scanner.h"

#include "Attack.h"
#include "Targets.h"
#include "raw80211.h"
#include "utils.h"

#include <WiFi.h>

Scanner scanner;

namespace {
    /* What the sniffer callback hands to loop(). Deliberately small and
       POD so it can be copied into a queue in a few microseconds. */
    struct SniffRecord {
        uint8_t bssid[6];
        uint8_t station[6];
        int8_t  rssi;
        uint8_t channel;
        bool    have_station;
    };

    QueueHandle_t sniff_queue = nullptr;

    // Frame control helpers. payload[0] is the first byte of the 802.11
    // header on the ESP32 (rx_ctrl is a separate struct member).
    inline uint8_t frameType(const uint8_t* p)    { return (p[0] & 0x0C) >> 2; }
    inline uint8_t frameSubtype(const uint8_t* p) { return (p[0] & 0xF0) >> 4; }
    inline bool    toDS(const uint8_t* p)         { return p[1] & 0x01; }
    inline bool    fromDS(const uint8_t* p)       { return p[1] & 0x02; }

    constexpr uint8_t TYPE_MGMT = 0;
    constexpr uint8_t TYPE_DATA = 2;

    constexpr uint8_t SUBTYPE_PROBE_REQ   = 4;
    constexpr uint8_t SUBTYPE_BEACON      = 8;
    constexpr uint8_t SUBTYPE_DISASSOC    = 10;
    constexpr uint8_t SUBTYPE_DEAUTH      = 12;
}

void Scanner::begin() {
    if (!sniff_queue) sniff_queue = xQueueCreate(48, sizeof(SniffRecord));
    esp_wifi_set_promiscuous_rx_cb(&Scanner::snifferCallback);
}

/*
   Runs in the WiFi task. Rules: no Serial, no malloc, no String, no
   blocking. Copy what we need, push it, get out.
 */
void Scanner::snifferCallback(void* buf, wifi_promiscuous_pkt_type_t type) {
    const bool sniffing = (scanner.scan_mode == ScanMode::STATIONS ||
                           scanner.scan_mode == ScanMode::SNIFFER);

    /* The beacon flood needs to hear probe requests so it can answer them,
       and it usually runs with no scan active - so we cannot bail out on
       scan_mode alone or phones would never get a reply. */
    const bool answering = attack.beaconRunning();

    if (!sniffing && !answering) return;

    const wifi_promiscuous_pkt_t* pkt = (wifi_promiscuous_pkt_t*)buf;
    const uint8_t* p = pkt->payload;

    if (pkt->rx_ctrl.sig_len < 24) return; // too short to hold a 3-address header

    if (sniffing) scanner.packet_count++;

    const uint8_t ftype    = frameType(p);
    const uint8_t fsubtype = frameSubtype(p);

    if (ftype == TYPE_MGMT) {
        if (fsubtype == SUBTYPE_DEAUTH || fsubtype == SUBTYPE_DISASSOC) {
            if (sniffing) { scanner.deauth_count++; scanner.deauth_total++; }
        } else if (fsubtype == SUBTYPE_BEACON) {
            if (sniffing) scanner.beacon_count++;
        } else if (fsubtype == SUBTYPE_PROBE_REQ) {
            /*
               Someone is actively scanning. The tagged parameters start at
               offset 24 and the SSID element is always first: tag id 0,
               then a length, then the name. A zero length is a wildcard
               probe - "any network out there?".
             */
            if (pkt->rx_ctrl.sig_len >= 26 && p[24] == 0x00) {
                uint8_t len = p[25];

                if (len <= 32 && pkt->rx_ctrl.sig_len >= 26 + len) {
                    char ssid[33];

                    memcpy(ssid, &p[26], len);
                    ssid[len] = 0;
                    attack.onProbeRequest(p + 10, ssid, pkt->rx_ctrl.channel);
                }
            }
        }
        return; // management frames tell us nothing about who is associated
    }

    if (!sniffing) return;      // only the probe answering runs outside a scan
    if (ftype != TYPE_DATA) return;

    /*
       Address field meaning depends entirely on ToDS/FromDS. Getting this
       right is the difference between a real client list and noise.

         ToDS FromDS   addr1        addr2        addr3
          0     0      dest         source       BSSID     (ad-hoc)
          0     1      dest(STA)    BSSID        source     (AP -> STA)
          1     0      BSSID        source(STA)  dest       (STA -> AP)
          1     1      receiver     transmitter  dest       (WDS, ignored)
     */
    const uint8_t* addr1 = p + 4;
    const uint8_t* addr2 = p + 10;
    const uint8_t* addr3 = p + 16;

    SniffRecord rec;
    rec.rssi         = pkt->rx_ctrl.rssi;
    rec.channel      = pkt->rx_ctrl.channel;
    rec.have_station = true;

    const bool tods = toDS(p);
    const bool frds = fromDS(p);

    if (tods && !frds) {
        memcpy(rec.bssid,   addr1, 6);
        memcpy(rec.station, addr2, 6);
    } else if (!tods && frds) {
        memcpy(rec.bssid,   addr2, 6);
        memcpy(rec.station, addr1, 6);
    } else if (!tods && !frds) {
        memcpy(rec.bssid,   addr3, 6);
        memcpy(rec.station, addr2, 6);
    } else {
        return; // WDS / mesh, out of scope for this lab
    }

    // A group address is never an individual client or a BSSID.
    if (macIsMulticast(rec.station) || macIsMulticast(rec.bssid)) return;
    if (!macIsValid(rec.station) || !macIsValid(rec.bssid)) return;

    // Non-blocking: if loop() has fallen behind we drop the record rather
    // than stall the WiFi task. A dropped frame costs us nothing here.
    xQueueSend(sniff_queue, &rec, 0);
}

void Scanner::drainQueue() {
    SniffRecord rec;

    while (sniff_queue && xQueueReceive(sniff_queue, &rec, 0) == pdTRUE) {
        int apIndex = targets.findAP(rec.bssid);

        // In STATIONS mode we only care about clients of an AP we already
        // know, so the list stays meaningful. The raw SNIFFER mode records
        // the AP too, which is how you spot a rogue that never beacons.
        if (apIndex < 0) {
            if (scan_mode != ScanMode::SNIFFER) continue;
            apIndex = targets.addAP("", rec.bssid, rec.rssi, rec.channel, 0);
        }

        targets.addStation(rec.station, (int8_t)apIndex, rec.rssi);
    }
}

void Scanner::startAPScan() {
    stop();

    targets.clearAPs();

    // The scan drives the radio itself; leaving promiscuous on during it
    // just floods our callback with frames we are about to get anyway.
    esp_wifi_set_promiscuous(false);

    scan_mode  = ScanMode::APS;
    start_time = millis();
    duration   = 0;

    Serial.println(F("[scan] access point scan started"));
    WiFi.scanNetworks(true, true); // async, include hidden
}

void Scanner::finishAPScan() {
    int n = WiFi.scanComplete();

    if (n == WIFI_SCAN_RUNNING) return;

    if (n < 0) {
        // WIFI_SCAN_FAILED. Usually the radio was busy with something else.
        // Bail out rather than spin here forever waiting for a result.
        Serial.println(F("[scan] the driver refused the scan - try again"));
        WiFi.scanDelete();
        scan_mode = ScanMode::OFF;
        esp_wifi_set_promiscuous(true);
        return;
    }

    for (int i = 0; i < n; i++) {
        targets.addAP(WiFi.SSID(i).c_str(),
                      WiFi.BSSID(i),
                      WiFi.RSSI(i),
                      WiFi.channel(i),
                      WiFi.encryptionType(i));
    }

    WiFi.scanDelete();

    Serial.printf("[scan] done, %d access points\r\n", targets.apCount());

    scan_mode = ScanMode::OFF;
    esp_wifi_set_promiscuous(true);
    raw80211::setChannel(ADMIN_AP_CHANNEL, true);
}

void Scanner::startStationScan(uint32_t durationMs, bool hop) {
    if (targets.apCount() == 0) {
        Serial.println(F("[scan] no access points known - run 'scan aps' first"));
        return;
    }

    stop();
    resetCounters();

    scan_mode   = ScanMode::STATIONS;
    duration    = durationMs;
    channel_hop = hop;
    start_time  = millis();
    last_hop    = start_time;

    esp_wifi_set_promiscuous(true);

    Serial.printf("[scan] station scan started (%us, %s)\r\n",
                  durationMs / 1000,
                  hop ? "hopping" : "fixed channel");
}

void Scanner::startSniffer(uint32_t durationMs, bool hop) {
    stop();
    resetCounters();

    scan_mode   = ScanMode::SNIFFER;
    duration    = durationMs;
    channel_hop = hop;
    start_time  = millis();
    last_hop    = start_time;

    esp_wifi_set_promiscuous(true);

    Serial.println(F("[scan] sniffer started"));
}

void Scanner::stop() {
    if (scan_mode == ScanMode::OFF) return;

    if (scan_mode == ScanMode::APS) {
        WiFi.scanDelete();
        esp_wifi_set_promiscuous(true);
    }

    scan_mode = ScanMode::OFF;
    Serial.println(F("[scan] stopped"));
}

void Scanner::hopChannel() {
    uint8_t ch = raw80211::getChannel() + 1;

    if (ch > CHANNEL_MAX) ch = CHANNEL_MIN;
    raw80211::setChannel(ch, true);
}

void Scanner::update() {
    const uint32_t now = millis();

    if (scan_mode == ScanMode::APS) {
        finishAPScan();
        return;
    }

    if (scan_mode == ScanMode::OFF) return;

    drainQueue();

    if (channel_hop && (now - last_hop >= DEFAULT_CHANNEL_HOP_MS)) {
        last_hop = now;
        hopChannel();
    }

    if (now - last_counter >= 1000) {
        last_counter = now;
        packet_rate  = packet_count;
        deauth_rate  = deauth_count;
        beacon_rate  = beacon_count;
        packet_count = 0;
        deauth_count = 0;
        beacon_count = 0;
    }

    if (duration > 0 && (now - start_time >= duration)) {
        Serial.printf("[scan] finished: %d APs, %d stations, %u deauth frames seen\r\n",
                      targets.apCount(), targets.stationCount(), deauth_total);
        stop();
    }
}

uint32_t Scanner::timeLeft() const {
    if (duration == 0 || scan_mode == ScanMode::OFF) return 0;

    uint32_t elapsed = millis() - start_time;

    return elapsed >= duration ? 0 : (duration - elapsed) / 1000;
}

void Scanner::resetCounters() {
    packet_count = packet_rate = 0;
    deauth_count = deauth_rate = 0;
    beacon_count = beacon_rate = 0;
    deauth_total = 0;
}

String Scanner::modeStr() const {
    switch (scan_mode) {
        case ScanMode::APS:      return "AP scan";
        case ScanMode::STATIONS: return "station scan";
        case ScanMode::SNIFFER:  return "sniffer";
        default:                 return "off";
    }
}
