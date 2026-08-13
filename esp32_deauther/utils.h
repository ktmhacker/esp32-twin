/* ESP32 Deauther (Education Build) - shared helpers */

#pragma once

#include <Arduino.h>

extern const uint8_t BROADCAST_MAC[6];

// ===== MAC helpers ===== //
bool   macEqual(const uint8_t* a, const uint8_t* b);
bool   macIsBroadcast(const uint8_t* mac);
bool   macIsMulticast(const uint8_t* mac);
bool   macIsValid(const uint8_t* mac);
void   macRandom(uint8_t* mac);
String macToStr(const uint8_t* mac);
bool   strToMac(const String& str, uint8_t* mac);

// ===== string helpers ===== //
String bytesToStr(const uint8_t* b, uint32_t size);
String padRight(String s, int len);
String padLeft(String s, int len);
String jsonEscape(const String& s);

/* Strips anything a 128x64 OLED or a serial table cannot render, so a
   hostile/garbled SSID cannot corrupt the UI. */
String sanitizeSSID(const String& s);

// ===== encryption ===== //
String encTypeToStr(uint8_t encType);
