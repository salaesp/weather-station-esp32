// ui.cpp — e-paper UI rendering. See ui.h.

#include "ui.h"
#include "epd.h"
#include "sampler.h"
#include "net.h"
#include <Fonts/FreeSansBold24pt7b.h>
#include <Fonts/FreeSans9pt7b.h>
#include <time.h>

static const uint32_t REFRESH_PERIOD_MS = 5UL * 60 * 1000;  // 5 min
static const int      FULL_EVERY        = 12;               // 1 full per 12 (~1/h)

static uint32_t last_refresh_ms = 0;
static int      refresh_count   = 0;
static bool     first_done      = false;

void ui_begin() {
    last_refresh_ms = millis() - REFRESH_PERIOD_MS;  // refresh soon after boot
}

bool ui_due() {
    return !first_done || (millis() - last_refresh_ms) >= REFRESH_PERIOD_MS;
}

static void draw_centered(const char* s, int16_t y) {
    int16_t bx, by; uint16_t bw, bh;
    canvas.getTextBounds(s, 0, y, &bx, &by, &bw, &bh);
    int16_t x = (200 - (int16_t)bw) / 2 - bx;
    canvas.setCursor(x, y);
    canvas.print(s);
}

void ui_refresh() {
    last_refresh_ms = millis();
    first_done = true;

    canvas.fillScreen(0);
    canvas.setTextColor(1);

    char line[32];

    if (!sampler_has_reading()) {
        canvas.setFont(&FreeSans9pt7b);
        draw_centered("waiting for", 90);
        draw_centered("sensor...", 115);
    } else {
        // Big temperature value.
        canvas.setFont(&FreeSansBold24pt7b);
        snprintf(line, sizeof(line), "%.1f", sampler_last_t());
        draw_centered(line, 90);

        // Unit "°C". The FreeSans fonts only carry ASCII (0x20-0x7E), so the
        // degree symbol is drawn by hand as a small ring.
        canvas.setFont(&FreeSans9pt7b);
        int16_t bx, by; uint16_t bw, bh;
        canvas.getTextBounds("C", 0, 118, &bx, &by, &bw, &bh);
        const int ring_d = 7;
        int total = ring_d + 3 + (int)bw;
        int x0 = (200 - total) / 2;
        canvas.drawCircle(x0 + ring_d / 2, 110, ring_d / 2, 1);
        canvas.setCursor(x0 + ring_d + 3 - bx, 118);
        canvas.print("C");

        // Humidity.
        snprintf(line, sizeof(line), "RH  %.0f %%", sampler_last_rh());
        draw_centered(line, 152);
    }

    // Footer: clock + IP, small.
    canvas.setFont(&FreeSans9pt7b);
    if (net_time_valid()) {
        time_t now = time(nullptr);
        struct tm tm_local;
        localtime_r(&now, &tm_local);
        strftime(line, sizeof(line), "%H:%M", &tm_local);
        canvas.setCursor(6, 192);
        canvas.print(line);
    }
    if (net_connected()) {
        String ip = net_ip();
        int16_t bx, by; uint16_t bw, bh;
        canvas.getTextBounds(ip.c_str(), 0, 192, &bx, &by, &bw, &bh);
        canvas.setCursor(194 - (int16_t)bw, 192);
        canvas.print(ip);
    }

    // Title rule.
    canvas.setFont(nullptr);  // built-in 5x7
    canvas.setCursor(6, 8);
    canvas.print("WEATHER STATION");
    canvas.drawFastHLine(0, 20, 200, 1);

    bool full = (refresh_count % FULL_EVERY) == 0;
    refresh_count++;
    epd_display_canvas(full);
    Serial.printf("ui_refresh: %s\n", full ? "full" : "partial");
}
