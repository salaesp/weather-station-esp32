# Continuation Handoff — Weather Station ESP32-S3 (where to pick up)

> Status snapshot for the **next session**. The original design brief lives in
> [`WEATHER_STATION_HANDOFF.md`](WEATHER_STATION_HANDOFF.md); this file records
> **what has actually been built so far** and **what to do next**.

_Last updated: 2026-06-16. Branch merged to `main`._

---

## 1. TL;DR — current state

A complete first-pass firmware has been **written and committed to `main`**,
following the original handoff's architecture and module plan. It covers all 6
core milestones (bring-up → sensor → WiFi/NTP → store → web → e-paper UI) plus
calibration plumbing.

> ⚠️ **Not yet compiled or hardware-tested.** The environment it was authored in
> had no PlatformIO toolchain and no way to fetch the ESP32 platform, so the code
> is written to match the *verified* driver snippets and library APIs but has
> **never seen a real `pio run` or a real panel.** Treat the next session's job
> as **bring-up and verification**, not greenfield development.

---

## 2. What exists (file map)

```
firmware/
  platformio.ini          pioarduino / arduino-esp32 3.x; build_src_filter whitelist
  partitions_custom.csv   8MB: app0 3MB + spiffs(littlefs) ~4.9MB for history
  flash.sh                build / upload / monitor, port autodetect
  src/
    main.cpp              setup()/loop() always-on + serial QA CLI
    pins.h                VERIFIED pin map (do not trust Waveshare schematic)
    epd.{h,cpp}           SSD1681 V2 driver, power-up order, canvas, screenshot
    shtc3.{h,cpp}         SHTC3 driver (wakeup/measure/CRC8/i2cscan)
    store.{h,cpp}         circular history on LittleFS + decimating reader
    sampler.{h,cpp}       read every 60s, apply offset, persist when NTP valid
    net.{h,cpp}           WiFi STA + NTP(UTC) + mDNS clawd-weather.local
    config.{h,cpp}        NVS: wifi creds, hostname, temp offset
    web.{h,cpp}           sync WebServer; /api/now /api/history /api/stats
    web_page.h            embedded offline dashboard (vanilla-JS canvas chart)
    ui.{h,cpp}            e-paper render, timed + periodic full refresh
    power.{h,cpp}         battery ADC + LED heartbeat (optional)
    button.{h,cpp}        BOOT short/long press (optional)
  tools/
    screenshot_to_png.py  decode serial 'screenshot' dump to PNG
README.md                 build/flash/CLI/calibration docs
```

---

## 3. Milestone status (vs original handoff §12)

| # | Milestone | Code | Verified on HW |
|---|---|:---:|:---:|
| 1 | Bring-up: platformio + `epd_init` + hello screen | ✅ | ❌ |
| 2 | Sensor: `shtc3`, `env`/`i2cscan` CLI | ✅ | ❌ |
| 3 | WiFi + NTP + mDNS | ✅ | ❌ |
| 4 | Store: LittleFS ring buffer + sampler + dump/wipe | ✅ | ❌ |
| 5 | Web: `/api/now`, `/api/history`, `/`, `/api/stats` | ✅ | ❌ |
| 6 | e-paper UI: T/RH + timed/full refresh | ✅ | ❌ |
| 7 | Calibration: offset in NVS + `cal` CLI | ✅ | ❌ |
| 8 | Polish: daily aggregates, battery on screen | ⬜ | — |

---

## 4. Do this first in the next session (bring-up order)

Work the milestones in order — each de-risks the next. Use the serial CLI
(`help` lists everything) to verify without extra instrumentation.

1. **Compile.** `cd firmware && pio run`. Fix whatever the *real* toolchain
   surfaces (see §6 for the most likely suspects). This is the single most
   valuable step — the code has never been compiled.
2. **Flash + bring-up screen.** `./flash.sh`. Confirm the e-paper shows the
   "Weather Station / bring-up ok" hello screen → pins are right.
3. **Sensor.** `i2cscan` must list `0x70`; `env` must print sane T/RH.
4. **WiFi.** `wifi <ssid> <pass>` over serial, then `now` → expect an IP and,
   after a few seconds, `time_valid=yes`. Hit `http://clawd-weather.local`.
5. **Store.** Let it run a few minutes, `dump 10`, then power-cycle and confirm
   the count persists. Check the dashboard chart populates.
6. **e-paper UI.** `refresh` forces a redraw; `screenshot` + the host tool gives
   you a PNG of the exact pixels to eyeball layout.
7. **Calibrate.** Compare `env` against a reference thermometer at steady state,
   then `cal -<delta>`.

---

## 5. Key design decisions already made (so you don't relitigate)

- **Web server = synchronous `WebServer`** (not ESPAsyncWebServer). Matches the
  `web_tick()`/`handleClient()` loop sketch and avoids extra deps. History is
  **streamed in chunks** and **decimated to ≤720 points** firmware-side, so heap
  stays bounded with no PSRAM.
- **Dashboard is embedded in flash** (`web_page.h`), fully **offline** — a
  vanilla `<canvas>` chart, no CDN. So there is **no LittleFS image to upload**
  (`uploadfs` unused unless you move the page into `data/`).
- **Store** = fixed-size circular file (`/historico.bin`), 8-byte `Sample`,
  64-byte header. Capacity **500,000 samples** (~347 days @ 1/min). The in-RAM
  write index is **checkpointed to the header every 30 appends** (not every
  sample) to spare the header sector; sample payload is flushed each append.
  → *Consequence:* an unclean power loss can lose up to ~30 samples' worth of
  index position. Acceptable for a hobby logger; revisit if you want stricter
  durability (e.g. checkpoint every append, or a 2-slot header).
- **Sampling = 60 s**, persisted **only once NTP time is valid** (so timestamps
  are real). `/api/now` still shows the live reading before NTP.
- **e-paper** refresh every **5 min**, with a **full refresh every 12th** (~1/h)
  to clear ghosting. First refresh after boot is full.
- **Timezone** for display defaults to **Central European** (`DEFAULT_TZ` in
  `main.cpp`); NTP itself is stored UTC. Change `DEFAULT_TZ` for another region.
- **WiFi power-save off** (`WiFi.setSleep(false)`) for instant HTTP latency —
  fine because we're on USB.

---

## 6. Things most likely to need a fix on real hardware

These are the spots I'd scrutinize first when it doesn't "just work":

1. **`epd.drawBitmap(..., GxEPD_BLACK, GxEPD_WHITE)`** — relies on the
   Adafruit_GFX fg/bg overload and on canvas-bit-1 = ink. If the panel comes up
   inverted or transparent, this mapping is the place to flip.
2. **Partial refresh** (`setPartialWindow` in `epd_display_canvas`) — if you see
   artifacts, force full refresh more often or always.
3. **Custom fonts are ASCII-only.** The `°` is hand-drawn as a small ring in
   `ui.cpp` (the FreeSans GFX fonts don't carry 0xB0). If you add other glyphs,
   mind the font's char range.
4. **`store_decimate` per-point seeks** — for very large ranges this does up to
   720 seeks per request with the file held open. Fine, but if `/api/history`
   feels slow, that's the spot to batch.
5. **mDNS** can be flaky on some routers; the `now` CLI / serial log always
   prints the raw IP as a fallback.
6. **Partition/flash size** — `platformio.ini` targets `esp32-s3-devkitc-1` as a
   generic S3 board. Confirm the 8MB flash + custom partition table flash
   cleanly on the actual module; adjust `board_upload.flash_size` if needed.

---

## 7. Backlog / nice-to-haves (milestone 8 and beyond)

- Daily **min/max/avg aggregates** in a second file + purge of old detail for
  "infinite" history without burning flash.
- **Battery voltage** (already read by `power.cpp`) shown on the e-paper and in
  `/api/now`.
- Make **timezone** and **sample interval** configurable via NVS + CLI.
- **RH-vs-ambient** correction note (RH depends on T; if you correct T, the RH
  is "board RH" — see original handoff §11).
- A **`/api/export`** CSV dump for offline analysis.
- Optional **RTC (PCF85063)** read at boot for timestamps before NTP.
- Move dashboard into `data/` + `uploadfs` if it grows (keeps app slot small).

---

## 8. Housekeeping

- **CLI** (115200 baud): `ping env i2cscan now dump screenshot wipe wifi host
  cal refresh reboot`. `help` prints them.
- **Calibration offset** persists in NVS — survives reflash.
- The original brief is preserved verbatim in `WEATHER_STATION_HANDOFF.md`.
- No PR was opened; work was merged straight to `main` per request.
