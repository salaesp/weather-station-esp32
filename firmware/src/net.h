#pragma once
//
// net.h — WiFi STA + NTP time + mDNS for LAN discovery.
//
// Always-on device: WiFi power-save is disabled for instant HTTP responses
// (we don't care about consumption on USB — see HANDOFF §9.3). Reconnection is
// handled by the WiFi stack; net_tick() just nudges NTP resync periodically.

#include <Arduino.h>

// Connect using credentials from config and advertise <hostname>.local via mDNS.
void net_begin();

// Maintain WiFi/NTP; call from loop().
void net_tick();

bool   net_connected();
String net_ip();
int    net_rssi();

// True once NTP has set a plausible wall-clock time (epoch > 2021-01-01).
bool net_time_valid();
