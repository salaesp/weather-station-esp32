// sampler.cpp — periodic sensor sampling + persistence. See sampler.h.

#include "sampler.h"
#include "shtc3.h"
#include "net.h"
#include "config.h"
#include <time.h>

static const uint32_t SAMPLE_PERIOD_S = 60;  // 1 sample/min (see HANDOFF §6 retention)

static uint32_t last_tick_ms = 0;
static bool     have_reading = false;
static float    last_t       = 0.0f;
static float    last_rh      = 0.0f;
static uint32_t last_ts      = 0;

void sampler_begin() {
    last_tick_ms = millis() - (SAMPLE_PERIOD_S * 1000);  // make first sample due soon
}

bool sampler_due() {
    return (millis() - last_tick_ms) >= (SAMPLE_PERIOD_S * 1000);
}

bool sampler_take() {
    last_tick_ms = millis();

    float t_raw, rh;
    if (!shtc3_read(t_raw, rh)) {
        return false;
    }

    float t_cal = t_raw + config_get_temp_offset();
    last_t  = t_cal;
    last_rh = rh;
    have_reading = true;

    // Only persist when we have a real wall-clock time, so timestamps mean
    // something. Before NTP we still expose the live reading via /api/now.
    if (net_time_valid()) {
        Sample s;
        s.ts       = (uint32_t)time(nullptr);
        s.t_centi  = (int16_t)lroundf(t_cal * 100.0f);
        s.rh_centi = (int16_t)lroundf(rh * 100.0f);
        if (store_append(s)) {
            last_ts = s.ts;
        }
    }

    Serial.printf("sampler: t=%.2fC rh=%.2f%% (raw_t=%.2f off=%.2f) stored=%s\n",
                  t_cal, rh, t_raw, config_get_temp_offset(),
                  net_time_valid() ? "yes" : "no(time)");
    return true;
}

bool     sampler_has_reading() { return have_reading; }
float    sampler_last_t()      { return last_t; }
float    sampler_last_rh()     { return last_rh; }
uint32_t sampler_last_ts()     { return last_ts; }
