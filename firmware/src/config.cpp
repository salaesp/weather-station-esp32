// config.cpp — see config.h. Thin wrapper over Preferences (NVS).
//
// We open the namespace once and keep it open for the lifetime of the program.
// Reads/writes are cheap; NVS does its own wear-leveling.

#include "config.h"
#include <Preferences.h>

static Preferences prefs;
static bool        opened = false;

static const char* NS = "weather";

void config_begin() {
    if (opened) return;
    // read-write; creates the namespace on first boot.
    prefs.begin(NS, false);
    opened = true;
    Serial.printf("config_begin: namespace '%s' opened\n", NS);
}

bool config_has_wifi() {
    return prefs.isKey("ssid") && prefs.getString("ssid", "").length() > 0;
}

String config_get_ssid() {
    return prefs.getString("ssid", "");
}

String config_get_pass() {
    return prefs.getString("pass", "");
}

void config_set_wifi(const String& ssid, const String& pass) {
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    Serial.printf("config_set_wifi: ssid='%s' (%d char pass) stored\n",
                  ssid.c_str(), (int)pass.length());
}

String config_get_hostname() {
    return prefs.getString("host", "clawd-weather");
}

void config_set_hostname(const String& name) {
    prefs.putString("host", name);
}

float config_get_temp_offset() {
    return prefs.getFloat("toff", 0.0f);
}

void config_set_temp_offset(float celsius) {
    prefs.putFloat("toff", celsius);
    Serial.printf("config_set_temp_offset: %.2f C stored\n", celsius);
}
