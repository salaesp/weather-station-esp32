// button.cpp — debounced short/long press on BOOT. See button.h.

#include "button.h"
#include "pins.h"

static const uint32_t DEBOUNCE_MS   = 25;
static const uint32_t LONG_PRESS_MS = 800;

static bool     pressed     = false;
static uint32_t down_at     = 0;
static uint32_t last_change = 0;

void button_begin() {
    pinMode(PIN_BUTTON, INPUT_PULLUP);  // active LOW
}

ButtonEvent button_poll() {
    bool down = (digitalRead(PIN_BUTTON) == LOW);
    uint32_t now = millis();

    if (down != pressed && (now - last_change) > DEBOUNCE_MS) {
        last_change = now;
        pressed = down;
        if (down) {
            down_at = now;          // press started
        } else {
            uint32_t held = now - down_at;  // released -> emit event
            return (held >= LONG_PRESS_MS) ? BTN_LONG : BTN_SHORT;
        }
    }
    return BTN_NONE;
}
