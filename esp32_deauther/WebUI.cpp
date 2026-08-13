/* ESP32 Deauther (Education Build) - admin web interface */

#include "WebUI.h"

#include "Attack.h"
#include "CLI.h"
#include "EvilTwin.h"
#include "Scanner.h"
#include "Targets.h"
#include "config.h"
#include "raw80211.h"
#include "utils.h"
#include "webui_page.h"

#include <WiFi.h>
#include <WebServer.h>

WebUI webUI;

namespace {
    WebServer adminServer(80);

    const IPAddress ADMIN_IP(192, 168, 4, 1);
    const IPAddress ADMIN_MASK(255, 255, 255, 0);
}

void WebUI::begin() {
    start();
}

void WebUI::start() {
    if (running) return;

    WiFi.softAPConfig(ADMIN_IP, ADMIN_IP, ADMIN_MASK);

    const char* pass = strlen(ADMIN_AP_PASSWORD) >= 8 ? ADMIN_AP_PASSWORD : nullptr;

    if (!WiFi.softAP(ADMIN_AP_SSID, pass, ADMIN_AP_CHANNEL, ADMIN_AP_HIDDEN, 8)) {
        Serial.println(F("[web] could not start the admin access point"));
        return;
    }

    if (!routes_done) {
        setupRoutes();
        routes_done = true;
    }

    adminServer.begin();
    running = true;

    Serial.printf("[web] admin AP \"%s\" up, console at http://%s/\r\n",
                  ADMIN_AP_SSID, ADMIN_IP.toString().c_str());
}

void WebUI::stop() {
    if (!running) return;

    adminServer.stop();
    running = false;
    Serial.println(F("[web] admin interface stopped"));
}

void WebUI::update() {
    if (running) adminServer.handleClient();
}

void WebUI::setupRoutes() {
    adminServer.on("/", HTTP_GET, []() {
        adminServer.send_P(200, "text/html", WEBUI_HTML);
    });

    /* Every button in the dashboard funnels through here, which means the
       web UI can never do something the serial console cannot. */
    adminServer.on("/cmd", HTTP_GET, []() {
        String result = cli.exec(adminServer.arg("c"));

        adminServer.send(200, "text/plain", result);
    });

    adminServer.on("/api/state", HTTP_GET, [this]() {
        adminServer.send(200, "application/json", stateJSON());
    });

    adminServer.onNotFound([]() {
        adminServer.send(404, "text/plain", "not found");
    });
}

String WebUI::stateJSON() {
    String j;

    j.reserve(4096);

    j += "{\"version\":\"" DEAUTHER_VERSION "\"";
    j += ",\"uptime\":" + String(millis() / 1000);
    j += ",\"heap\":" + String(ESP.getFreeHeap());
    j += ",\"channel\":" + String(raw80211::getChannel());
    j += ",\"injection\":" + String(raw80211::injectionAvailable() ? "true" : "false");

    j += ",\"counts\":{\"aps\":" + String(targets.apCount())
         + ",\"stations\":" + String(targets.stationCount())
         + ",\"ssids\":" + String(targets.ssidCount()) + "}";

    j += ",\"scan\":{\"mode\":\"" + scanner.modeStr() + "\""
         + ",\"active\":" + String(scanner.isScanning() ? "true" : "false")
         + ",\"pps\":" + String(scanner.packetRate())
         + ",\"deauthPps\":" + String(scanner.deauthRate())
         + ",\"deauthTotal\":" + String(scanner.deauthsTotal()) + "}";

    j += ",\"attack\":" + attack.statusJSON();

    /* Everything the settings tab edits, plus the target counts the attack
       table shows next to each rate. */
    j += ",\"cfg\":{\"deauthRate\":" + String(attack.getDeauthRate())
         + ",\"txPower\":" + String(raw80211::getTxPower(), 1)
         + ",\"apSel\":" + String(targets.apSelectedCount())
         + ",\"staSel\":" + String(targets.stationSelectedCount())
         + ",\"adminSsid\":\"" ADMIN_AP_SSID "\""
         + ",\"adminCh\":" + String(ADMIN_AP_CHANNEL) + "}";

    // ---- access points ----
    j += ",\"aps\":[";
    for (int i = 0; i < targets.apCount(); i++) {
        AccessPoint* a = targets.ap(i);

        if (i) j += ",";
        j += "{\"ssid\":\"" + jsonEscape(sanitizeSSID(String(a->ssid))) + "\"";
        j += ",\"bssid\":\"" + macToStr(a->bssid) + "\"";
        j += ",\"ch\":" + String(a->channel);
        j += ",\"rssi\":" + String(a->rssi);
        j += ",\"enc\":\"" + encTypeToStr(a->enc) + "\"";
        j += ",\"sel\":" + String(a->selected ? "true" : "false") + "}";
    }
    j += "]";

    // ---- stations ----
    j += ",\"stations\":[";
    for (int i = 0; i < targets.stationCount(); i++) {
        Station*     s = targets.station(i);
        AccessPoint* a = targets.ap(s->ap);

        if (i) j += ",";
        j += "{\"mac\":\"" + macToStr(s->mac) + "\"";
        j += ",\"ap\":\"" + jsonEscape(a ? sanitizeSSID(String(a->ssid)) : String("<unknown>")) + "\"";
        j += ",\"pkts\":" + String(s->packets);
        j += ",\"rssi\":" + String(s->rssi);
        j += ",\"sel\":" + String(s->selected ? "true" : "false") + "}";
    }
    j += "]";

    // ---- fake SSIDs ----
    j += ",\"ssids\":[";
    for (int i = 0; i < targets.ssidCount(); i++) {
        FakeSSID* s = targets.ssid(i);

        if (i) j += ",";
        j += "{\"ssid\":\"" + jsonEscape(String(s->ssid)) + "\",\"wpa2\":"
             + String(s->wpa2 ? "true" : "false") + "}";
    }
    j += "]";

    // ---- evil twin ----
    j += ",\"twin\":{\"running\":" + String(evilTwin.isRunning() ? "true" : "false");
    j += ",\"ssid\":\"" + jsonEscape(evilTwin.targetSSID()) + "\"";
    j += ",\"ch\":" + String(evilTwin.targetChannel());
    j += ",\"clients\":" + String(evilTwin.clientCount()) + "}";

    j += ",\"creds\":" + evilTwin.credsJSON();

    j += "}";
    return j;
}
