// net.cpp — WiFi STA + NTP + mDNS. See net.h.

#include "net.h"
#include "config.h"
#include <WiFi.h>
#include <ESPmDNS.h>

static const time_t   NTP_VALID_AFTER = 1609459200;  // 2021-01-01 UTC
static const uint32_t NTP_RESYNC_MS   = 6UL * 60 * 60 * 1000;  // 6 h

static bool     mdns_up      = false;
static uint32_t last_ntp     = 0;
static String   host;

static void start_ntp() {
    // UTC; timezone is applied at display time, not stored.
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    last_ntp = millis();
}

void net_begin() {
    host = config_get_hostname();

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.setSleep(false);  // always-on + USB: prioritise HTTP latency over power
    WiFi.setHostname(host.c_str());

    if (!config_has_wifi()) {
        Serial.println("net_begin: no WiFi credentials — set with 'wifi <ssid> <pass>'");
        return;
    }

    String ssid = config_get_ssid();
    String pass = config_get_pass();
    Serial.printf("net_begin: connecting to '%s'...\n", ssid.c_str());
    WiFi.begin(ssid.c_str(), pass.c_str());
}

static void on_connected() {
    Serial.printf("net: connected, ip=%s rssi=%d\n", net_ip().c_str(), net_rssi());
    start_ntp();
    if (!mdns_up) {
        if (MDNS.begin(host.c_str())) {
            MDNS.addService("http", "tcp", 80);
            mdns_up = true;
            Serial.printf("net: mDNS http://%s.local\n", host.c_str());
        } else {
            Serial.println("net: mDNS start failed");
        }
    }
}

void net_tick() {
    static bool was_connected = false;
    bool now_connected = (WiFi.status() == WL_CONNECTED);

    if (now_connected && !was_connected) {
        on_connected();
    }
    was_connected = now_connected;

    if (now_connected && (millis() - last_ntp) > NTP_RESYNC_MS) {
        start_ntp();
    }
}

bool   net_connected() { return WiFi.status() == WL_CONNECTED; }
String net_ip()        { return WiFi.localIP().toString(); }
int    net_rssi()      { return WiFi.RSSI(); }

bool net_time_valid() {
    return time(nullptr) > NTP_VALID_AFTER;
}
