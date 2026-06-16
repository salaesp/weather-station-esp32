#pragma once
//
// config.h — Persistent configuration in NVS (Preferences namespace "weather").
//
// Stores WiFi credentials, the mDNS/host name, and the empirical temperature
// calibration offset (the SHTC3 self-heats on this board; see HANDOFF §11).
// Keeping the offset in NVS means it can be tuned over the serial CLI without
// reflashing.
//
// All getters return sane defaults when a key is unset.

#include <Arduino.h>

// Open the NVS namespace. Call once early in setup().
void config_begin();

// WiFi credentials. config_has_wifi() is false until an SSID has been stored.
bool   config_has_wifi();
String config_get_ssid();
String config_get_pass();
void   config_set_wifi(const String& ssid, const String& pass);

// Host / mDNS name (defaults to "clawd-weather" -> http://clawd-weather.local).
String config_get_hostname();
void   config_set_hostname(const String& name);

// Temperature calibration offset in °C, applied as (raw + offset). Default 0.
// Typically negative to compensate for board self-heating.
float config_get_temp_offset();
void  config_set_temp_offset(float celsius);
