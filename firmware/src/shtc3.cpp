// shtc3.cpp — Sensirion SHTC3 driver. See shtc3.h.
//
// Command set (16-bit, MSB-first):
//   WAKEUP        = 0x3517  (wait ~240 us before measuring)
//   MEASURE_T_HI  = 0x7866  (T first, normal mode, clock stretching disabled)
//   SLEEP         = 0xB098
// After MEASURE wait ~15 ms, then read 6 bytes: T[2]+CRC, RH[2]+CRC.
// CRC8: poly 0x31, init 0xFF, MSB-first.
//   t_c  = -45 + 175 * raw_t  / 65535
//   rh_% =       100 * raw_rh / 65535

#include "shtc3.h"
#include "pins.h"
#include <Wire.h>

static const uint8_t  SHTC3_ADDR        = 0x70;
static const uint16_t CMD_WAKEUP        = 0x3517;
static const uint16_t CMD_SLEEP         = 0xB098;
static const uint16_t CMD_MEASURE_T_HI  = 0x7866;

static bool wire_ready = false;

static bool write_cmd(uint16_t cmd) {
    Wire.beginTransmission(SHTC3_ADDR);
    Wire.write((uint8_t)(cmd >> 8));
    Wire.write((uint8_t)(cmd & 0xFF));
    return Wire.endTransmission() == 0;
}

// CRC8, poly 0x31, init 0xFF, MSB-first (Sensirion).
static uint8_t crc8(const uint8_t* data, int len) {
    uint8_t crc = 0xFF;
    for (int i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

bool shtc3_init() {
    if (!wire_ready) {
        Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
        Wire.setClock(100000);
        wire_ready = true;
    }
    // Wake, then put back to sleep — just to confirm the device ACKs.
    bool ok = write_cmd(CMD_WAKEUP);
    delayMicroseconds(300);
    write_cmd(CMD_SLEEP);
    if (!ok) {
        Serial.println("shtc3_init: no ACK at 0x70");
        return false;
    }
    Serial.println("shtc3_init: ok (0x70)");
    return true;
}

bool shtc3_read(float& t_c, float& rh_pct) {
    if (!wire_ready) shtc3_init();

    if (!write_cmd(CMD_WAKEUP)) {
        Serial.println("shtc3_read: wakeup NAK");
        return false;
    }
    delayMicroseconds(300);

    if (!write_cmd(CMD_MEASURE_T_HI)) {
        Serial.println("shtc3_read: measure NAK");
        write_cmd(CMD_SLEEP);
        return false;
    }
    delay(15);  // conversion time (high repeatability)

    uint8_t buf[6];
    int n = Wire.requestFrom((int)SHTC3_ADDR, 6);
    if (n != 6) {
        Serial.printf("shtc3_read: short read (%d/6)\n", n);
        write_cmd(CMD_SLEEP);
        return false;
    }
    for (int i = 0; i < 6; i++) buf[i] = Wire.read();

    write_cmd(CMD_SLEEP);

    if (crc8(&buf[0], 2) != buf[2] || crc8(&buf[3], 2) != buf[5]) {
        Serial.println("shtc3_read: CRC mismatch");
        return false;
    }

    uint16_t raw_t  = (uint16_t)(buf[0] << 8 | buf[1]);
    uint16_t raw_rh = (uint16_t)(buf[3] << 8 | buf[4]);

    t_c    = -45.0f + 175.0f * (float)raw_t  / 65535.0f;
    rh_pct =         100.0f * (float)raw_rh / 65535.0f;
    if (rh_pct < 0.0f)   rh_pct = 0.0f;
    if (rh_pct > 100.0f) rh_pct = 100.0f;
    return true;
}

void shtc3_i2cscan(Stream& out) {
    if (!wire_ready) {
        Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
        Wire.setClock(100000);
        wire_ready = true;
    }
    int found = 0;
    for (uint8_t addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            out.printf("i2cscan: device at 0x%02X\n", addr);
            found++;
        }
    }
    out.printf("i2cscan: %d device(s)\n", found);
}
