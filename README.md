# Weather Station — ESP32-S3 e-Paper

Desktop weather station firmware for the **Waveshare ESP32-S3-ePaper-1.54**
board. It reads temperature and humidity from the on-board **SHTC3** sensor,
logs the history to on-device flash (**LittleFS** ring buffer), serves a
self-contained **web dashboard** from the ESP32 itself, and shows the current
reading on the **200×200 e-paper**.

The device is **always on** (USB powered) — no deep/light sleep. See
[`WEATHER_STATION_HANDOFF.md`](WEATHER_STATION_HANDOFF.md) for the full design
rationale, hardware pinout, and gotchas.

```
SHTC3 ──I2C──► sampler (60 s) ──► ring buffer in LittleFS
                                        │
WiFi STA ──► WebServer :80 ─────────────┘
   ├─ GET /                 dashboard (HTML+JS, no CDN)
   ├─ GET /api/now          current reading
   ├─ GET /api/history?...  decimated history (24h/7d/30d/all)
   └─ GET /api/stats?...     min/max/avg

e-paper ◄── refreshed every ~5 min ("21.4 °C / 48 %")

http://clawd-weather.local   (mDNS, same LAN)
```

## Layout

```
firmware/
  platformio.ini          build config (pioarduino / arduino-esp32 3.x)
  partitions_custom.csv   8 MB flash: small app + ~4.9 MB LittleFS for history
  flash.sh                build / upload / monitor with port autodetect
  src/
    main.cpp              setup()/loop() always-on + serial QA CLI
    pins.h                verified pin map (do NOT trust the Waveshare schematic)
    epd.{h,cpp}           SSD1681 V2 driver + 200x200 canvas + screenshot
    shtc3.{h,cpp}         SHTC3 driver (wakeup/measure/CRC8)
    store.{h,cpp}         fixed-size circular history on LittleFS
    sampler.{h,cpp}       periodic read + calibration + persistence
    net.{h,cpp}           WiFi STA + NTP + mDNS
    config.{h,cpp}        NVS: WiFi creds, hostname, temp offset
    web.{h,cpp}           HTTP server + JSON endpoints (streamed history)
    web_page.h            embedded single-page dashboard
    ui.{h,cpp}            e-paper render + timed/full refresh
    power.{h,cpp}         battery ADC + LED heartbeat (optional)
    button.{h,cpp}        BOOT short/long press (optional)
  tools/
    screenshot_to_png.py  decode a serial 'screenshot' dump to PNG
```

## Build & flash

Requires [PlatformIO](https://platformio.org/). The first build downloads the
pioarduino ESP32 platform and libraries.

```bash
cd firmware
pio run                                     # build
pio run -t upload --upload-port /dev/ttyACM0   # flash
pio device monitor -b 115200                # serial monitor

# or just:
./flash.sh
```

The web dashboard is embedded in flash (`web_page.h`), so there is **no**
LittleFS image to upload — `uploadfs` is only needed if you move the page into
a `data/` directory.

## First-time setup (no WiFi credentials baked in)

Credentials live in NVS, set over the serial CLI (115200 baud):

```
wifi YourSSID YourPassword
```

The device reconnects immediately and registers `clawd-weather.local`. Change
the name with `host <name>` (reboot to apply).

## Serial QA CLI

Type a command + Enter in the serial monitor:

| Command | Effect |
|---|---|
| `ping` | replies `pong` |
| `env` | force an SHTC3 read, print raw + calibrated T/RH |
| `i2cscan` | scan the I2C bus (expect `0x70`) |
| `now` | IP, RSSI, sample count, battery, last reading |
| `dump N` | print the last N stored samples |
| `screenshot` | dump the 200×200 canvas as hex (see tool below) |
| `wipe` | erase the history |
| `wifi <ssid> <pass>` | store WiFi credentials and reconnect |
| `host <name>` | get/set the mDNS hostname |
| `cal <offsetC>` | get/set the temperature calibration offset |
| `refresh` | force an e-paper refresh now |
| `reboot` | checkpoint the store and restart |

Decode a screenshot to PNG (no camera needed):

```bash
pio device monitor | python3 tools/screenshot_to_png.py - out.png
# then send `screenshot` over the CLI
```

## Calibration

The SHTC3 shares the PCB with the SoC and radio, so the temperature reads high
(typically +1…+4 °C). Compare against a reference thermometer at steady state
and store the delta:

```
cal -2.5      # subtract 2.5 °C from every reading
```

The offset is kept in NVS and applied to every sample. See HANDOFF §11.

## Timezone

NTP time is stored as UTC; the local timezone (for the e-paper clock and the
dashboard) defaults to Central European time (`CET-1CEST,...` in `main.cpp`).
Edit `DEFAULT_TZ` for your region.
