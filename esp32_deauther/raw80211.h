/*
   ESP32 Deauther (Education Build) - raw 802.11 transmit layer

   This is the one file that is genuinely different from the ESP8266
   version. On the ESP8266 the SDK exposes wifi_send_pkt_freedom(), which
   happily sends any frame you hand it. On the ESP32 the equivalent call is
   esp_wifi_80211_tx(), and it refuses management frames it considers
   forged - including deauthentication and disassociation. See raw80211.cpp
   for how that check is bypassed and why the bypass is legitimate here.
 */

#pragma once

#include <Arduino.h>

namespace raw80211 {
    /* Brings up the radio in AP+STA mode with promiscuous RX enabled.
       Must be called once from setup(), after WiFi.mode(). */
    void begin();

    /* Sends a raw 802.11 frame. Switches to `channel` first unless it is 0.
       Returns true when the driver accepted the frame. */
    bool send(const uint8_t* frame, uint16_t len, uint8_t channel);

    /* Channel control. setChannel() is a no-op if the channel is unchanged
       and force is false, which keeps the radio from resetting constantly. */
    void    setChannel(uint8_t ch, bool force = false);
    uint8_t getChannel();

    /* dBm, clamped to the 2.0 - 20.0 range the ESP32 PHY accepts. Lower it
       if the board browns out when an attack starts. */
    void  setTxPower(float dBm);
    float getTxPower();

    /* True once begin() has run and the injection self-test passed.
       If this is false, deauth frames are being dropped by the driver and
       the sanity-check override did not take effect (see README). */
    bool injectionAvailable();
}
