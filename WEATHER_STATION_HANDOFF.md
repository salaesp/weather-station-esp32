# Handoff — Estación meteorológica ESP32-S3 e-Paper (proyecto nuevo)

> Documento de traspaso para arrancar **un proyecto separado, desde cero**, en
> un repositorio nuevo. Reutiliza el hardware y varias piezas de driver del
> proyecto "Clawdmeter" (monitor de uso de Claude Code), pero el objetivo,
> la arquitectura de energía y el firmware son distintos.
>
> Está pensado para que una sesión nueva pueda bootstrappear **sin acceso al
> repo original**: todo lo crítico (pines, gotchas, snippets de driver ya
> probados) está copiado aquí.

---

## 1. Objetivo del proyecto

Construir una **estación meteorológica de escritorio** sobre la placa
**Waveshare ESP32-S3-ePaper-1.54** que:

1. Lee **temperatura y humedad** del sensor **SHTC3** integrado en la placa.
2. **Registra el historial en un archivo** en la flash del propio dispositivo
   (no en un host externo).
3. **Sirve una web simple** desde el propio ESP32 para ver el historial
   (gráfica de temperatura/humedad).
4. Muestra la lectura actual en el **e-paper** de 200×200.

### Decisión de arquitectura (ya tomada por el usuario)

- El dispositivo estará **siempre enchufado por USB y siempre encendido.**
- Por tanto **NO** usamos deep-sleep / light-sleep. El bucle principal queda
  despierto sirviendo HTTP. Esto simplifica enormemente el firmware respecto
  al proyecto original (que vivía dormido y despertaba cada 5 min).
- El **servidor web vive en el propio ESP32** (opción autocontenida). No hay
  daemon ni host externo.
- El **historial vive en flash** (LittleFS), no en RAM (no hay PSRAM
  utilizable) ni en la nube.

```
┌──────────────────────────────────────────────┐
│  ESP32-S3 (siempre on, USB)                    │
│                                                │
│  SHTC3 ──I2C──► sampler (cada N s) ──► ring     │
│                                       buffer    │
│                                       en flash  │
│                                       (LittleFS)│
│                                          │      │
│  WiFi STA ──► WebServer :80 ─────────────┘      │
│     │            ├─ GET /         (HTML+JS)      │
│     │            ├─ GET /api/now  (JSON)         │
│     │            └─ GET /api/history?range=...   │
│     │                                           │
│  e-paper ◄── refresco cada pocos minutos        │
│              "21.4 °C / 48 %"                    │
└──────────────────────────────────────────────┘
        ▲
        │  http://clawd-weather.local
   Navegador del usuario (misma LAN)
```

---

## 2. Hardware — referencia crítica

Placa: **Waveshare ESP32-S3-ePaper-1.54** (no-touch). Módulo
**ESP32-S3-PICO-1-N8R8**, panel **200×200 1-bit B&W, SSD1681 V2**.

> ⚠️ **El esquemático publicado por Waveshare está desplazado una posición
> ("off by one") en los pines de datos del e-paper.** El mapa de pines de
> abajo es el **real, verificado empíricamente** (coincide con
> [VolosR/waveshareEinkMonitor](https://github.com/VolosR/waveshareEinkMonitor)).
> No lo "corrijas" hacia el esquemático.

### Mapa de pines (verificado)

| Función | GPIO | Notas |
|---|---|---|
| EPD DC | 10 | periman lo registra como I2C por defecto — ver gotcha #3 |
| EPD CS | 11 | idem |
| EPD SCK | 12 | |
| EPD MOSI | 13 | |
| EPD RST | 9 | idem periman |
| EPD BUSY | 8 | flota HIGH con pull-up interno si el panel no tiene alimentación |
| **EPD3V3_EN** | **6** | **activo LOW** (P-FET high-side, pull-up a 3V3). Conmuta el rail del panel |
| **VBAT_PWR** | **17** | **activo HIGH** — alimenta el rail principal del módulo EPD. **Sin esto en HIGH el panel no tiene corriente** |
| Botón (BOOT/Key1) | 0 | activo LOW |
| LED_G | 3 | activo LOW; **compartido con la línea STAT del PMIC de carga (ETA6098)** |
| BAT_ADC | 4 | divisor 2:1 (200K/200K), usar `analogReadMilliVolts` |
| I2C SDA | 47 | bus del SHTC3 (0x70) **y** RTC PCF85063 |
| I2C SCL | 48 | |
| USB CDC nativo | 19/20 | gestionado por Arduino-ESP32 |

- **Sensor SHTC3** (temp+humedad) en I2C, dirección **0x70**. Este es el
  corazón del proyecto.
- **RTC PCF85063** también en I2C (no imprescindible: usaremos NTP, pero útil
  si quieres timestamps sin red al arrancar).
- **Sin PSRAM utilizable, sin touch, sin IMU.** (El sufijo del módulo sugiere
  PSRAM pero en este firmware se trata como no disponible.)
- Flash: 8 MB.

---

## 3. Qué reutilizar del proyecto original (y qué tirar)

Estas piezas ya están **probadas en este hardware**. Cópialas tal cual al
repo nuevo (snippets completos de las críticas en §9):

| Reutilizar | Por qué |
|---|---|
| `epd.{h,cpp}` | Driver SSD1681 + secuencia de power-up con el orden VBAT_PWR→EN→pinMode (oro puro, costó depurar). GxEPD2 + `GFXcanvas1` 200×200 como fuente de verdad. |
| `shtc3.{h,cpp}` | Driver del sensor completo, con comandos de datasheet, CRC8 y conversión. **Sin cambios.** |
| `power.{h,cpp}` | Lectura de batería por ADC + heartbeat del LED. Opcional (siempre con USB), pero útil. |
| `button.{h,cpp}` | Detector short/long en BOOT. Útil para alternar pantallas. |
| `config.{h,cpp}` | Patrón de NVS (`Preferences`) para credenciales WiFi. Reutilizable, simplificable. |
| `net.cpp` (patrón) | STA + reconexión + NTP (`configTime`). Reutiliza el patrón, no la lógica de Anthropic. |
| `fonts/*.h` | Fuentes GFXfont (Tiempos/Styrene). Opcional — solo si quieres la identidad de marca; para un proyecto nuevo cualquier GFXfont sirve. |

| Tirar / no portar | Por qué |
|---|---|
| `anthropic.{h,cpp}`, `oauth.{h,cpp}`, `usage_loop.{h,cpp}` | Específicos del monitor de uso de Claude. Irrelevantes. |
| `ble.*`, `imu.*`, `touch.*`, `splash_*` | BLE retirado; no hay IMU/touch en esta placa; el splash es branding del otro proyecto. |
| Toda la lógica de deep-sleep de `main_epaper.cpp` | El nuevo proyecto es always-on. |
| `data.*` (parser JSON de UsageData) | Esquema de datos distinto. |

---

## 4. Convenciones de código observadas (síguelas)

- **C++ estilo Arduino**, archivos `.cpp/.h` por módulo, un `#pragma once` por
  header. Nada de clases pesadas: módulos con funciones libres + estado
  `static` a nivel de archivo (ver `shtc3.cpp`, `power.cpp`, `config.cpp`).
- Cada header tiene un **comentario de bloque** explicando el contrato de cada
  función pública y los gotchas de hardware relevantes (pines, niveles
  activos). Mantén esa densidad de comentarios: explican el *porqué*, no el qué.
- Indentación de 4 espacios, llaves en la misma línea.
- Logging por `Serial.printf`/`println` con prefijo del módulo
  (`shtc3_init: ...`). Útil para bring-up.
- Constantes de tiempo/umbral como `static const` con nombre y comentario, no
  números mágicos.
- **CLI serial** para QA sin tocar hardware: el firmware despacha comandos de
  texto por línea (`ping`→`pong`, etc.). Replica este patrón — es como se
  testea la UI y los sensores sin instrumentación externa.
- `platformio.ini` con `build_src_filter` explícito que lista **solo** los
  `.cpp` que compilan (whitelist). Mantén esa whitelist.

---

## 5. Módulos a construir en el repo nuevo

```
main.cpp        — setup()/loop() always-on: init, sampler tick, web tick, UI tick
epd.{h,cpp}     — (REUSAR) driver e-paper + canvas
shtc3.{h,cpp}   — (REUSAR) driver sensor
net.{h,cpp}     — WiFi STA + NTP + mDNS  (simplificar de net.cpp original)
config.{h,cpp}  — (REUSAR/simplificar) credenciales WiFi en NVS
store.{h,cpp}   — NUEVO: ring buffer de muestras en LittleFS (ver §6)
sampler.{h,cpp} — NUEVO: lee SHTC3 cada N segundos, calibra, escribe a store
web.{h,cpp}     — NUEVO: WebServer/AsyncWebServer + endpoints (ver §7)
ui.{h,cpp}      — NUEVO: render de "T/RH actual" al canvas, refresco temporizado
power.{h,cpp}   — (REUSAR, opcional)
button.{h,cpp}  — (REUSAR, opcional)
```

`loop()` (boceto, sin sleep):

```cpp
void loop() {
    net_tick();                  // mantener WiFi + resync NTP
    web_tick();                  // server.handleClient() si usas WebServer síncrono
    if (sampler_due())   sampler_take();   // p.ej. cada 60 s -> store_append()
    if (ui_due())        ui_refresh();     // p.ej. cada 5 min -> e-paper
    handle_serial();             // CLI de QA
    delay(2);
}
```

---

## 6. Diseño de almacenamiento (el archivo de historial)

### Filesystem

- Usa **LittleFS** (robusto ante cortes de corriente, wear-leveling). No SPIFFS.
- La tabla de particiones por defecto deja poca data partition. Define una
  **tabla custom** con una partición `spiffs`/`littlefs` grande (varios MB):

  ```ini
  ; platformio.ini
  board_build.partitions = partitions_custom.csv
  board_build.filesystem = littlefs
  ```

  `partitions_custom.csv` (8 MB flash, app dual-OTA opcional o app única +
  data grande):

  ```
  # Name,   Type, SubType, Offset,   Size
  nvs,      data, nvs,     0x9000,   0x5000
  otadata,  data, ota,     0xe000,   0x2000
  app0,     app,  ota_0,   0x10000,  0x300000
  spiffs,   data, spiffs,  0x310000, 0x4E0000   # ~4.9 MB para historial
  ```

### Formato de muestra

Registro binario de tamaño fijo (más compacto y robusto que CSV append):

```cpp
struct Sample {            // 8 bytes
    uint32_t ts;           // epoch UTC (segundos), de NTP
    int16_t  t_centi;      // temperatura en centi-°C  (2150 = 21.50 °C)
    int16_t  rh_centi;     // humedad en centi-%        (4830 = 48.30 %)
};
```

### Ring buffer pre-asignado (recomendado)

En lugar de un archivo que crece sin fin, usa un **archivo de tamaño fijo**
con un pequeño header y escritura circular. Ventajas: tamaño acotado,
sin fragmentación, append O(1).

```
historico.bin:
  [header: magic, version, write_index, count]
  [Sample 0][Sample 1]...[Sample N-1]   <- escritura circular
```

### Cálculo de retención

| Intervalo | Bytes/día | 1 año |
|---|---|---|
| 1 muestra/min | 1440 × 8 ≈ 11.5 KB | ≈ 4.2 MB |
| 1 muestra/5 min | ≈ 2.3 KB | ≈ 0.84 MB |

Con una partición de ~4.9 MB cabe **~1 año a 1 muestra/min**, o años a 5 min.
Recomendación: muestrear cada **60 s**, ring buffer dimensionado a la
partición. Si quieres histórico "infinito" sin gastar flash, añade un segundo
archivo de **agregados diarios** (min/max/media) y purga el detalle antiguo.

> Nota de wear: la flash NOR aguanta ~100k ciclos de borrado por sector.
> LittleFS hace wear-leveling, y a 1 escritura/min el desgaste es despreciable
> durante años. No reescribas el header en cada muestra si puedes evitarlo
> (mantén `write_index` en RAM y persístelo cada N muestras o por checkpoint).

---

## 7. Servidor web

### Librería

- **Opción simple**: `WebServer` (síncrono, incluido en arduino-esp32). Bien
  para pocos clientes; llamas `server.handleClient()` en `loop()`.
- **Opción mejor para always-on**: `ESPAsyncWebServer` + `AsyncTCP` (no
  bloquea el loop, maneja varios clientes). Recomendada si la web va a estar
  abierta con auto-refresh.

### Endpoints

| Método | Ruta | Devuelve |
|---|---|---|
| GET | `/` | HTML+JS de una sola página (la gráfica) |
| GET | `/api/now` | `{"t":21.4,"rh":48.0,"ts":...,"ip":"..."}` lectura actual |
| GET | `/api/history?range=24h` | JSON array de muestras decimadas para el rango |
| GET | `/api/stats` | min/max/media del día (opcional) |

### Frontend

- Una **página HTML estática** servida desde LittleFS (o embebida como string
  en flash con `R"()"`). Como el dispositivo está siempre online en la LAN,
  puedes cargar **Chart.js / uPlot desde un CDN**. Si lo quieres 100% offline,
  embebe `uPlot` (muy ligero) o dibuja un sparkline SVG inline.
- `/api/history` debe **decimar** del lado del firmware (devolver como mucho
  ~500–1000 puntos por rango) para no saturar RAM ni el navegador. No serialices
  20k muestras de golpe.
- Genera el JSON por streaming/chunks; no construyas un `String` gigante en RAM
  (recuerda: sin PSRAM, ~300 KB de heap libres).

### Descubrimiento en la red

- Añade **mDNS** (`ESPmDNS`) para acceder por nombre sin saber la IP:
  `http://clawd-weather.local`. Mucho mejor UX que mirar la IP por serial.
- Considera reservar IP por DHCP en el router para estabilidad.

---

## 8. Build / flash / QA

### Toolchain

PlatformIO con la plataforma pioarduino (arduino-esp32 3.x). `platformio.ini`
base (copiado y adaptado del original):

```ini
[env:waveshare_epaper_154]
platform = https://github.com/pioarduino/platform-espressif32/releases/download/55.03.38-1/platform-espressif32.zip
board = esp32-s3-devkitc-1
framework = arduino
upload_speed = 921600
monitor_speed = 115200

board_build.partitions = partitions_custom.csv
board_build.filesystem = littlefs

build_src_filter =
    -<*>
    +<main.cpp>
    +<epd.cpp>
    +<shtc3.cpp>
    +<net.cpp>
    +<config.cpp>
    +<store.cpp>
    +<sampler.cpp>
    +<web.cpp>
    +<ui.cpp>

build_flags =
    -DARDUINO_USB_MODE=1
    -DARDUINO_USB_CDC_ON_BOOT=1

lib_deps =
    zinggjm/GxEPD2@^1.5.8
    adafruit/Adafruit GFX Library@^1.11.9
    bblanchon/ArduinoJson@^7.0.0
    ; me-no-dev/ESPAsyncWebServer + AsyncTCP  (si usas la opción async)
```

### Comandos

```bash
pio run -d firmware                       # build
pio run -d firmware -t upload --upload-port /dev/ttyACM0
pio run -d firmware -t uploadfs           # sube LittleFS (si sirves HTML desde data/)
```

Port autodetect (Linux `/dev/ttyACM*`, macOS `/dev/cu.usbmodem*`) — copia el
`flash.sh` del original.

### CLI serial de QA (replica este patrón)

Comandos de línea por `Serial` para testear sin instrumentación:

- `ping` → `pong`
- `env` → fuerza lectura SHTC3, imprime `t/rh`
- `i2cscan` → escanea el bus (debe aparecer `0x70`)
- `now` → estado actual (ip, rssi, última muestra)
- `dump N` → vuelca las últimas N muestras del store
- `screenshot` → vuelca el canvas 200×200 como hex (ver abajo)
- `wipe` → borra el historial

### Screenshot del e-paper (sin cámara)

El original define `screenshot` que emite `SCREENSHOT BEGIN W H\n<hex>\nSCREENSHOT END`
leyendo `canvas.getBuffer()` (5000 bytes, 1-bit) y desempaqueta a PNG en host.
Copia `epd_screenshot(Stream&)` y el script de host: te deja **QA de la UI sin
pedírselo al usuario**.

---

## 9. Snippets críticos ya probados (cópialos literalmente)

### 9.1 Power-up del e-paper (orden de operaciones es OBLIGATORIO)

```cpp
void epd_init() {
  pinMode(EPD_PIN_VBAT_PWR, OUTPUT);
  digitalWrite(EPD_PIN_VBAT_PWR, HIGH);   // 1) alimenta el rail del módulo
  delay(50);

  pinMode(EPD_PIN_PWR_EN, OUTPUT);
  digitalWrite(EPD_PIN_PWR_EN, LOW);      // 2) EPD3V3_EN activo LOW (P-FET)
  delay(100);

  // 3) Pre-registra CS/RST/DC como OUTPUT *antes* de epd.init(), o el periman
  //    de Arduino-ESP32 3.x rechaza los digitalWrite software-CS de GxEPD2.
  pinMode(EPD_PIN_CS, OUTPUT);  digitalWrite(EPD_PIN_CS, HIGH);
  pinMode(EPD_PIN_RST, OUTPUT); digitalWrite(EPD_PIN_RST, HIGH);
  pinMode(EPD_PIN_DC, OUTPUT);  digitalWrite(EPD_PIN_DC, HIGH);

  // 4) NO pases CS a SPI.begin — GxEPD2 gestiona CS por software.
  SPI.begin(EPD_PIN_SCK, -1, EPD_PIN_MOSI, -1);
  epd.epd2.selectSPI(SPI, SPISettings(4000000, MSBFIRST, SPI_MODE0));
  epd.init(115200, true, 2, false);
  epd.setRotation(0);
}
```

Declaraciones:

```cpp
// Clase de driver para ESTE panel (Waveshare 1.54" V2 SSD1681): D67. No D27/M09.
GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> epd(
    GxEPD2_154_D67(EPD_PIN_CS, EPD_PIN_DC, EPD_PIN_RST, EPD_PIN_BUSY));
GFXcanvas1 canvas(200, 200);   // fuente de verdad; se dibuja con Adafruit_GFX
```

### 9.2 Lectura del SHTC3 (esencia)

```cpp
// I2C 0x70, SDA=47 SCL=48. Comandos 16-bit MSB-first.
// WAKEUP=0x3517 (espera 240us), MEASURE_T_HI=0x7866, SLEEP=0xB098.
// Tras MEASURE espera ~15 ms, lee 6 bytes: T[2]+CRC, RH[2]+CRC.
// CRC8: poly 0x31, init 0xFF, MSB-first.
//   t_c   = -45 + 175 * raw_t  / 65535
//   rh_%  =       100 * raw_rh / 65535
```

Copia `shtc3.cpp` entero del original: maneja wakeup/sleep, CRC y NAKs.

### 9.3 WiFi + NTP (patrón de net.cpp)

```cpp
WiFi.mode(WIFI_STA);
WiFi.setAutoReconnect(true);
WiFi.setSleep(WIFI_PS_MAX_MODEM);   // modem-sleep: ahorra sin matar latencia
WiFi.begin(ssid, pass);
// al conectar:
configTime(0, 0, "pool.ntp.org", "time.nist.gov");   // UTC; aplica TZ aparte
```

> Para el servidor always-on, **no** uses `WIFI_PS_MAX_MODEM` agresivo si notas
> latencia en las peticiones HTTP; con USB no te importa el consumo, así que
> puedes dejar el WiFi sin power-save (`WiFi.setSleep(false)`) para respuesta
> instantánea.

### 9.4 NVS para credenciales (patrón de config.cpp)

```cpp
Preferences prefs;
prefs.begin("weather", false);
prefs.putString("ssid", ssid);
prefs.getString("ssid", "");
prefs.end();
```

---

## 10. Gotchas consolidados (lee esto antes de depurar)

1. **Pines del e-paper: el esquemático está mal (off-by-one).** Usa el mapa de
   §2. Síntoma de pin equivocado: panel en blanco o BUSY raro.
2. **VBAT_PWR (GPIO 17) debe ir HIGH antes de cualquier SPI**, o el panel no
   tiene corriente. BUSY=0 estable sin actividad de refresco = panel sin
   alimentar.
3. **Periman de Arduino-ESP32 3.x**: CS/RST/DC (11/9/10) están registrados como
   I2C por defecto. Haz `pinMode(pin, OUTPUT)` **antes** de `epd.init()` o
   GxEPD2 no consigue bajar CS y el refresh "funciona" sin pintar nada.
   Síntoma: `IO 10 is not set as GPIO`.
4. **No pases CS a `SPI.begin`** — rompe el control software-CS de GxEPD2.
5. **Clase de driver = `GxEPD2_154_D67`** (SSD1681 V2). No D27 ni M09.
6. **`HEX` es reservado** por `Print.h` (`#define HEX 16`). No nombres variables
   `HEX`; usa `HEX_CHARS`.
7. **Ghosting del e-paper**: el refresco parcial acumula fantasmas. Haz un
   **full refresh periódico** (p.ej. 1 de cada 10, o 1 por hora). En un proyecto
   de datos que cambian lento, refresca poco: cada 2–5 min va sobrado y alarga
   la vida del panel.
8. **Light/deep-sleep + USB CDC nativo son incompatibles** (`esp_light_sleep`
   apaga el periférico USB y corta el serial). **Como este proyecto es
   always-on, simplemente no duermas** — y te evitas todo este problema.
9. **Sin PSRAM**: ~300 KB de heap. No construyas respuestas HTTP/JSON gigantes
   en RAM; streamea y decima el historial.
10. **Auto-calentamiento del sensor** (ver §11): el SHTC3 comparte placa con el
    ESP32 y el WiFi; sin corrección, la temperatura sale alta.

---

## 11. Calibración / precisión (importante para "estación meteorológica")

- El SHTC3 está **en la misma PCB** que el SoC y la radio. Con el dispositivo
  always-on y WiFi activo, el calor del propio aparato **sesga la temperatura
  hacia arriba** (típicamente +1 a +4 °C según ventilación y carga).
- Mitigaciones, en orden de eficacia:
  1. **Offset de calibración** empírico: compara contra un termómetro de
     referencia en régimen estacionario y resta el delta (constante o función
     simple). Guárdalo en NVS para poder ajustarlo sin reflashear.
  2. Bajar la frecuencia de CPU (`setCpuFrequencyMhz(80/160)`) y dejar WiFi en
     modem-sleep reduce el auto-calentamiento.
  3. Físicamente, separar el sensor del SoC ayuda, pero aquí va soldado.
- La **humedad relativa** también se distorsiona si la temperatura local difiere
  de la ambiente (RH depende de T). Si corriges T, considera recalcular RH a la
  T ambiente estimada, o documenta que la RH es "de placa".
- Es un **sensor de interior, un punto**: mide tu escritorio, no el exterior.

---

## 12. Plan de milestones sugerido

1. **Bring-up**: `platformio.ini` + `epd_init` + `epd_hello` → ver texto en el
   panel. Confirma pines.
2. **Sensor**: portar `shtc3.cpp`, comando serial `env` e `i2cscan` → leer
   T/RH por serial. Verifica `0x70` en el scan.
3. **WiFi+NTP**: portar `net.cpp` simplificado + `config.cpp` + mDNS → conecta
   y obtén hora real.
4. **Store**: LittleFS + ring buffer `store.{h,cpp}` + `sampler` cada 60 s.
   Comando `dump`/`wipe`. Verifica persistencia tras reset.
5. **Web**: `web.{h,cpp}` con `/api/now`, `/api/history`, y `/` (HTML+gráfica).
   Abrir en el navegador de la LAN.
6. **UI e-paper**: `ui.{h,cpp}` con "T/RH actual" + refresco temporizado +
   full-refresh periódico.
7. **Calibración**: offset en NVS, comando serial para ajustarlo.
8. **Pulido**: agregados diarios, rangos de la gráfica (24h/7d/30d), batería
   en pantalla (opcional).

---

## 13. Pipelines de assets (si quieres fuentes bonitas)

El original genera headers `GFXfont` de Adafruit_GFX a partir de OTF/TTF con un
script `freetype-py`:

```bash
~/.platformio/penv/bin/python tools/otf_to_gfxfont.py \
    assets/Font.otf 32 nombrefuente firmware/src/fonts/nombrefuente.h
```

Para un proyecto nuevo no es necesario: puedes usar las fuentes built-in de
Adafruit_GFX o las `Fonts/FreeSansBold*.h` que vienen con la librería. Solo
porta el script si quieres tipografía custom.

---

## 14. Referencias

- Driver/proyecto que valida el pinout real: VolosR/waveshareEinkMonitor.
- GxEPD2 (Jean-Marc Zingg), Adafruit_GFX, ArduinoJson, LittleFS (arduino-esp32),
  ESPAsyncWebServer.
- Datasheets: Sensirion SHTC3, Solomon SSD1681, NXP PCF85063.
</content>
</invoke>
