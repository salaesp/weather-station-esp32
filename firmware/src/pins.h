#pragma once
//
// pins.h — Central, verified pin map for the Waveshare ESP32-S3-ePaper-1.54.
//
// ⚠ The schematic published by Waveshare is shifted by one position
// ("off by one") on the e-paper data pins. The values below are the REAL,
// empirically verified mapping (matches VolosR/waveshareEinkMonitor). Do NOT
// "correct" them toward the schematic — a wrong pin shows as a blank panel or
// a stuck BUSY line.
//
// All GPIO numbers are ESP32-S3 GPIOs.

// ---- e-paper (SSD1681 V2, 200x200 1-bit B&W) ----
static const int EPD_PIN_DC       = 10;  // periman registers this as I2C by default — see gotcha #3
static const int EPD_PIN_CS       = 11;  // idem
static const int EPD_PIN_SCK      = 12;
static const int EPD_PIN_MOSI     = 13;
static const int EPD_PIN_RST      = 9;   // idem periman
static const int EPD_PIN_BUSY     = 8;   // floats HIGH (internal pull-up) when panel is unpowered

// Panel power rails. The panel has NO current unless BOTH are asserted.
static const int EPD_PIN_VBAT_PWR = 17;  // active HIGH — main rail of the EPD module
static const int EPD_PIN_PWR_EN   = 6;   // active LOW (P-FET high-side) — EPD 3V3 rail (EPD3V3_EN)

// ---- on-board peripherals ----
static const int PIN_BUTTON       = 0;   // BOOT / Key1, active LOW
static const int PIN_LED_G        = 3;   // active LOW; shared with the charger PMIC STAT line (ETA6098)
static const int PIN_BAT_ADC      = 4;   // 2:1 divider (200K/200K); use analogReadMilliVolts

// ---- I2C bus (SHTC3 sensor @0x70, RTC PCF85063) ----
static const int PIN_I2C_SDA      = 47;
static const int PIN_I2C_SCL      = 48;
