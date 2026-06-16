// main.cpp — always-on weather station: setup() + loop() + serial QA CLI.
//
// Architecture (see WEATHER_STATION_HANDOFF.md): the device stays awake on USB,
// samples the SHTC3 into a LittleFS ring buffer, serves a web dashboard, and
// shows the current reading on the e-paper. No deep/light sleep (incompatible
// with native USB CDC, and unnecessary on USB power).

#include <Arduino.h>
#include <time.h>

#include "pins.h"
#include "config.h"
#include "shtc3.h"
#include "epd.h"
#include "store.h"
#include "net.h"
#include "sampler.h"
#include "web.h"
#include "ui.h"
#include "power.h"
#include "button.h"

// Local timezone for display (e-paper clock + web "last sample"). NTP stores
// UTC; TZ is applied only at render time. Default: Central European (Spain).
static const char* DEFAULT_TZ = "CET-1CEST,M3.5.0,M10.5.0/3";

// ---------------------------------------------------------------------------
// Serial CLI — QA without external instrumentation (see HANDOFF §8).
// ---------------------------------------------------------------------------
static String line_buf;

static void handle_command(const String& raw) {
    String cmd = raw;
    cmd.trim();
    if (cmd.length() == 0) return;

    // Split first token.
    int sp = cmd.indexOf(' ');
    String verb = (sp < 0) ? cmd : cmd.substring(0, sp);
    String args = (sp < 0) ? ""  : cmd.substring(sp + 1);
    args.trim();

    if (verb == "ping") {
        Serial.println("pong");
    } else if (verb == "help") {
        Serial.println("commands: ping | env | i2cscan | now | dump N | "
                       "screenshot | wipe | wifi <ssid> <pass> | host <name> | "
                       "cal <offsetC> | refresh | reboot");
    } else if (verb == "env") {
        float t, rh;
        if (shtc3_read(t, rh)) {
            Serial.printf("env: raw t=%.2fC rh=%.2f%% | calibrated t=%.2fC (off=%.2f)\n",
                          t, rh, t + config_get_temp_offset(), config_get_temp_offset());
        } else {
            Serial.println("env: read failed");
        }
    } else if (verb == "i2cscan") {
        shtc3_i2cscan(Serial);
    } else if (verb == "now") {
        Serial.printf("now: ip=%s rssi=%d time_valid=%s count=%lu batt=%.2fV\n",
                      net_connected() ? net_ip().c_str() : "(down)",
                      net_connected() ? net_rssi() : 0,
                      net_time_valid() ? "yes" : "no",
                      (unsigned long)store_count(),
                      power_battery_volts());
        if (sampler_has_reading()) {
            Serial.printf("now: last t=%.2fC rh=%.2f%% ts=%lu\n",
                          sampler_last_t(), sampler_last_rh(),
                          (unsigned long)sampler_last_ts());
        }
    } else if (verb == "dump") {
        long n = args.toInt();
        if (n <= 0) n = 10;
        uint32_t total = store_count();
        uint32_t from = (total > (uint32_t)n) ? total - n : 0;
        Serial.printf("dump: last %lu of %lu samples\n",
                      (unsigned long)(total - from), (unsigned long)total);
        Sample s;
        for (uint32_t i = from; i < total; i++) {
            if (store_get(i, s)) {
                Serial.printf("  [%lu] ts=%lu t=%.2f rh=%.2f\n",
                              (unsigned long)i, (unsigned long)s.ts,
                              s.t_centi / 100.0, s.rh_centi / 100.0);
            }
        }
    } else if (verb == "screenshot") {
        epd_screenshot(Serial);
    } else if (verb == "wipe") {
        store_wipe();
        Serial.println("wipe: history cleared");
    } else if (verb == "wifi") {
        int s2 = args.indexOf(' ');
        if (s2 < 0) {
            Serial.println("usage: wifi <ssid> <pass>");
        } else {
            String ssid = args.substring(0, s2);
            String pass = args.substring(s2 + 1);
            config_set_wifi(ssid, pass);
            Serial.println("wifi: stored, reconnecting...");
            net_begin();
        }
    } else if (verb == "host") {
        if (args.length() == 0) {
            Serial.printf("host: %s.local\n", config_get_hostname().c_str());
        } else {
            config_set_hostname(args);
            Serial.println("host: stored (reboot to apply)");
        }
    } else if (verb == "cal") {
        if (args.length() == 0) {
            Serial.printf("cal: current offset %.2f C\n", config_get_temp_offset());
        } else {
            config_set_temp_offset(args.toFloat());
        }
    } else if (verb == "refresh") {
        ui_refresh();
    } else if (verb == "reboot") {
        Serial.println("rebooting...");
        store_checkpoint();
        delay(50);
        ESP.restart();
    } else {
        Serial.printf("unknown command: '%s' (try 'help')\n", verb.c_str());
    }
}

static void handle_serial() {
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n' || c == '\r') {
            if (line_buf.length()) {
                handle_command(line_buf);
                line_buf = "";
            }
        } else if (line_buf.length() < 160) {
            line_buf += c;
        }
    }
}

// ---------------------------------------------------------------------------
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n=== Weather Station ESP32-S3 e-Paper ===");

    setenv("TZ", DEFAULT_TZ, 1);
    tzset();

    config_begin();
    power_begin();
    button_begin();

    epd_init();
    epd_hello();          // bring-up confirmation

    if (!shtc3_init()) {
        Serial.println("setup: SHTC3 init failed (check I2C wiring)");
    }

    if (!store_begin()) {
        Serial.println("setup: store init failed (LittleFS)");
    }

    net_begin();
    sampler_begin();
    web_begin();
    ui_begin();

    Serial.println("setup: ready. Type 'help' for CLI commands.");
}

void loop() {
    net_tick();                              // keep WiFi up + resync NTP
    web_tick();                              // server.handleClient()

    if (sampler_due()) sampler_take();       // ~every 60 s -> store_append()
    if (ui_due())      ui_refresh();         // ~every 5 min -> e-paper

    // Short press toggles an immediate e-paper refresh; long press wipes history.
    switch (button_poll()) {
        case BTN_SHORT: ui_refresh(); break;
        case BTN_LONG:  store_wipe(); Serial.println("button: history wiped"); break;
        default: break;
    }

    power_tick();
    handle_serial();
    delay(2);
}
