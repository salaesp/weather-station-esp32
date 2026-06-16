#pragma once
//
// epd.h — e-paper driver for the Waveshare 1.54" 200x200 panel (SSD1681 V2).
//
// The 200x200 1-bit `canvas` is the single source of truth: draw into it with
// Adafruit_GFX calls (color 1 = ink/black, 0 = background/white), then push it
// to the panel with epd_display_canvas(). This indirection lets us screenshot
// the exact pixels over serial without a camera.
//
// Hardware power-up order is strict (see epd.cpp / HANDOFF §9.1): VBAT_PWR HIGH,
// then EPD3V3_EN LOW, then pre-register CS/RST/DC as OUTPUT *before* init.

#include <Arduino.h>
#include <Adafruit_GFX.h>

// 200x200 monochrome canvas. Ink = color 1.
extern GFXcanvas1 canvas;

// Power up the panel and initialise the driver. Safe to call once in setup().
void epd_init();

// Push the current canvas to the panel.
//   full == true  -> full refresh (slow, flashes, clears ghosting)
//   full == false -> partial/fast refresh (quick, accumulates ghosting)
void epd_display_canvas(bool full);

// Convenience bring-up screen ("hello") to confirm wiring.
void epd_hello();

// Dump the raw canvas buffer as hex for host-side PNG reconstruction:
//   SCREENSHOT BEGIN <w> <h>\n<hex>\nSCREENSHOT END
void epd_screenshot(Stream& out);
