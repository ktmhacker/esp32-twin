/* ESP32 Deauther (Education Build) - shared helpers */

#include "utils.h"

#include <WiFi.h>
#include <esp_system.h>

const uint8_t BROADCAST_MAC[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };

bool macEqual(const uint8_t* a, const uint8_t* b) {
    return memcmp(a, b, 6) == 0;
}

bool macIsBroadcast(const uint8_t* mac) {
    return macEqual(mac, BROADCAST_MAC);
}

bool macIsMulticast(const uint8_t* mac) {
    // Any frame whose first octet has the I/G bit set is group-addressed.
    // See IEEE 802-2014 8.1. This catches IPv4/IPv6 multicast, STP, LLDP, ...
    return (mac[0] & 0x01) != 0;
}

bool macIsValid(const uint8_t* mac) {
    for (uint8_t i = 0; i < 6; i++) {
        if (mac[i] != 0x00) return true;
    }
    return false;
}

void macRandom(uint8_t* mac) {
    for (uint8_t i = 0; i < 6; i++) mac[i] = esp_random() & 0xFF;
    mac[0] &= 0xFE; // clear I/G bit -> unicast
    mac[0] |= 0x02; // set U/L bit   -> locally administered
}

String macToStr(const uint8_t* mac) {
    char buf[18];

    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return String(buf);
}

bool strToMac(const String& str, uint8_t* mac) {
    String s = str;

    s.replace(":", "");
    s.replace("-", "");
    s.replace(" ", "");

    if (s.length() != 12) return false;

    for (uint8_t i = 0; i < 6; i++) {
        char   part[3] = { s[i * 2], s[i * 2 + 1], 0 };
        char*  end     = nullptr;
        long   val     = strtol(part, &end, 16);

        if (*end != 0) return false;
        mac[i] = (uint8_t)val;
    }
    return true;
}

String bytesToStr(const uint8_t* b, uint32_t size) {
    String str;

    str.reserve(size * 3);

    for (uint32_t i = 0; i < size; i++) {
        if (b[i] < 0x10) str += '0';
        str += String(b[i], HEX);
        if (i < size - 1) str += ':';
    }
    return str;
}

String padRight(String s, int len) {
    while ((int)s.length() < len) s += ' ';
    return s.substring(0, len);
}

String padLeft(String s, int len) {
    while ((int)s.length() < len) s = ' ' + s;
    return s.substring(0, len);
}

String jsonEscape(const String& s) {
    String out;

    out.reserve(s.length() + 8);

    for (size_t i = 0; i < s.length(); i++) {
        char c = s[i];

        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if ((uint8_t)c < 0x20) {
                    char buf[7];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    return out;
}

String sanitizeSSID(const String& s) {
    String out;

    out.reserve(s.length());

    for (size_t i = 0; i < s.length(); i++) {
        char c = s[i];
        out += (c >= 32 && c <= 126) ? c : '.';
    }

    if (out.length() == 0) return String("<hidden>");
    return out;
}

String encTypeToStr(uint8_t encType) {
    switch (encType) {
        case WIFI_AUTH_OPEN:            return "OPEN";
        case WIFI_AUTH_WEP:             return "WEP";
        case WIFI_AUTH_WPA_PSK:         return "WPA";
        case WIFI_AUTH_WPA2_PSK:        return "WPA2";
        case WIFI_AUTH_WPA_WPA2_PSK:    return "WPA/2";
        case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-E";
        case WIFI_AUTH_WPA3_PSK:        return "WPA3";
        case WIFI_AUTH_WPA2_WPA3_PSK:   return "WPA2/3";
        default:                        return "?";
    }
}
