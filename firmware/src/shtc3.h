#pragma once
//
// shtc3.h — Driver for the Sensirion SHTC3 temperature + humidity sensor.
//
// Bus: I2C @0x70, SDA=GPIO47, SCL=GPIO48 (see pins.h). The sensor sleeps
// between measurements; each read does WAKEUP -> MEASURE -> read+CRC -> SLEEP.
//
// Values returned are RAW (uncalibrated). Calibration offsets are applied by
// the sampler layer, not here. See HANDOFF §11 for why temperature reads high.

#include <Arduino.h>

// Initialise the I2C bus and verify the sensor responds. Returns true on success.
bool shtc3_init();

// Take one measurement. On success fills t_c (°C) and rh_pct (%RH) and returns
// true. Returns false on I2C NAK or CRC failure.
bool shtc3_read(float& t_c, float& rh_pct);

// Scan the I2C bus and print found addresses (QA helper for the serial CLI).
void shtc3_i2cscan(Stream& out);
