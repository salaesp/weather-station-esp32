// epd.cpp — SSD1681 V2 e-paper driver. See epd.h.
//
// Driver class for THIS panel is GxEPD2_154_D67 (SSD1681 V2). NOT D27 / M09.

#include "epd.h"
#include "pins.h"
#include <GxEPD2_BW.h>
#include <SPI.h>

// Panel driver + on-board canvas (source of truth).
GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> epd(
    GxEPD2_154_D67(EPD_PIN_CS, EPD_PIN_DC, EPD_PIN_RST, EPD_PIN_BUSY));
GFXcanvas1 canvas(200, 200);

void epd_init() {
    // 1) Power the module rail.
    pinMode(EPD_PIN_VBAT_PWR, OUTPUT);
    digitalWrite(EPD_PIN_VBAT_PWR, HIGH);
    delay(50);

    // 2) EPD3V3_EN is active LOW (P-FET high-side).
    pinMode(EPD_PIN_PWR_EN, OUTPUT);
    digitalWrite(EPD_PIN_PWR_EN, LOW);
    delay(100);

    // 3) Pre-register CS/RST/DC as OUTPUT *before* epd.init(), or the
    //    Arduino-ESP32 3.x periman rejects GxEPD2's software-CS digitalWrites
    //    (symptom: "IO 10 is not set as GPIO", refresh runs but paints nothing).
    pinMode(EPD_PIN_CS,  OUTPUT); digitalWrite(EPD_PIN_CS,  HIGH);
    pinMode(EPD_PIN_RST, OUTPUT); digitalWrite(EPD_PIN_RST, HIGH);
    pinMode(EPD_PIN_DC,  OUTPUT); digitalWrite(EPD_PIN_DC,  HIGH);

    // 4) Do NOT pass CS to SPI.begin — GxEPD2 manages CS in software.
    SPI.begin(EPD_PIN_SCK, -1, EPD_PIN_MOSI, -1);
    epd.epd2.selectSPI(SPI, SPISettings(4000000, MSBFIRST, SPI_MODE0));
    epd.init(115200, true, 2, false);
    epd.setRotation(0);

    canvas.fillScreen(0);  // white background
    Serial.println("epd_init: ok");
}

void epd_display_canvas(bool full) {
    // Adafruit_GFX drawBitmap with explicit fg/bg paints both ink and paper,
    // so the canvas fully defines the panel. Canvas bit 1 -> black, 0 -> white.
    if (full) {
        epd.setFullWindow();
    } else {
        epd.setPartialWindow(0, 0, 200, 200);
    }
    epd.firstPage();
    do {
        epd.fillScreen(GxEPD_WHITE);
        epd.drawBitmap(0, 0, canvas.getBuffer(), 200, 200, GxEPD_BLACK, GxEPD_WHITE);
    } while (epd.nextPage());
}

void epd_hello() {
    canvas.fillScreen(0);
    canvas.setTextColor(1);
    canvas.setTextSize(2);
    canvas.setCursor(10, 40);
    canvas.print("Weather");
    canvas.setCursor(10, 70);
    canvas.print("Station");
    canvas.setTextSize(1);
    canvas.setCursor(10, 110);
    canvas.print("ESP32-S3 e-Paper");
    canvas.setCursor(10, 130);
    canvas.print("bring-up ok");
    epd_display_canvas(true);
}

void epd_screenshot(Stream& out) {
    const int w = 200, h = 200;
    const int bytes = (w / 8) * h;  // 5000
    const uint8_t* buf = canvas.getBuffer();
    static const char HEX_CHARS[] = "0123456789abcdef";  // 'HEX' is reserved by Print.h
    out.printf("SCREENSHOT BEGIN %d %d\n", w, h);
    for (int i = 0; i < bytes; i++) {
        out.write(HEX_CHARS[buf[i] >> 4]);
        out.write(HEX_CHARS[buf[i] & 0x0F]);
        if ((i & 63) == 63) out.write('\n');
    }
    out.write('\n');
    out.println("SCREENSHOT END");
}
