#pragma once
//
// power.h — Battery voltage read + LED heartbeat. (Optional: the device is
// always on USB, but the battery reading and a heartbeat LED are handy.)
//
// BAT_ADC (GPIO4) sits behind a 2:1 divider (200K/200K), so the actual battery
// voltage is 2x the pin voltage. LED_G (GPIO3) is active LOW and is shared with
// the charger PMIC STAT line, so treat it as indicative only.

#include <Arduino.h>

void  power_begin();
float power_battery_volts();  // estimated battery voltage
void  power_tick();           // non-blocking LED heartbeat
