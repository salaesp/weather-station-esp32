#pragma once
//
// button.h — BOOT/Key1 (GPIO0, active LOW) short/long press detector.
// Non-blocking: poll button_poll() each loop and act on the returned event.

#include <Arduino.h>

enum ButtonEvent {
    BTN_NONE = 0,
    BTN_SHORT,   // < LONG_PRESS_MS
    BTN_LONG     // >= LONG_PRESS_MS
};

void        button_begin();
ButtonEvent button_poll();
