#pragma once
//
// sampler.h — Periodic SHTC3 reads, calibration, and persistence to the store.
//
// Reads the sensor every SAMPLE_PERIOD seconds, applies the NVS temperature
// offset, and appends a Sample to the ring buffer (only once NTP time is valid,
// so timestamps are real). Also caches the latest calibrated reading in RAM for
// /api/now and the e-paper UI.

#include <Arduino.h>
#include "store.h"

void sampler_begin();

// True when the next sample is due.
bool sampler_due();

// Take a reading now (regardless of the timer) and, if time is valid, persist it.
// Returns true if the sensor read succeeded.
bool sampler_take();

// Latest calibrated reading. valid() is false until the first successful read.
bool  sampler_has_reading();
float sampler_last_t();    // calibrated °C
float sampler_last_rh();   // %RH
uint32_t sampler_last_ts(); // epoch of last persisted sample (0 if none yet)
