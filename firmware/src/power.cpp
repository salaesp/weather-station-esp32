// power.cpp — battery ADC + LED heartbeat. See power.h.

#include "power.h"
#include "pins.h"

static const uint32_t HEARTBEAT_MS = 3000;  // blink period
static const uint32_t BLINK_MS     = 30;    // on-time
static uint32_t       last_beat    = 0;

void power_begin() {
    pinMode(PIN_LED_G, OUTPUT);
    digitalWrite(PIN_LED_G, HIGH);  // active LOW -> HIGH is off
    // ADC pin needs no pinMode; analogReadMilliVolts handles attenuation.
}

float power_battery_volts() {
    // 2:1 divider -> multiply pin millivolts by 2.
    uint32_t mv = analogReadMilliVolts(PIN_BAT_ADC);
    return (mv * 2.0f) / 1000.0f;
}

void power_tick() {
    uint32_t now = millis();
    uint32_t phase = now - last_beat;
    if (phase >= HEARTBEAT_MS) {
        last_beat = now;
        digitalWrite(PIN_LED_G, LOW);   // on
    } else if (phase >= BLINK_MS) {
        digitalWrite(PIN_LED_G, HIGH);  // off
    }
}
