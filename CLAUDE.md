# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

A single Arduino sketch (`WeatherLCD/WeatherLCD.ino`) for a Waveshare ESP32-C6-Touch-LCD-1.47:
it reads a Bosch BME280 over I²C and draws temperature, humidity and sea-level–corrected
pressure as a colour dashboard in landscape. There is no application framework, no test suite,
and only one build target. It was retargeted from an Arduino Uno + 16×2 LCD build
(github.com/zuvuyan/weather-station-uno-bme280-lcd).

## Commands

Compile (this is what CI runs):

```sh
arduino-cli compile --fqbn esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB --libraries ./libraries --warnings all ./WeatherLCD
```

Needs the `esp32:esp32` core (3.3.11) and, from the Library Manager, Adafruit ST7735 and ST7789
Library, Adafruit GFX Library and Adafruit BusIO. `--libraries ./libraries` is **required** for
the vendored BME280 library.

Flash to a connected board (ask the user before doing this — it writes to hardware):

```sh
arduino-cli board list                                              # find the port
arduino-cli upload --fqbn esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB -p <PORT> ./WeatherLCD
```

On the current Windows dev machine `arduino-cli` is **not on PATH** in fresh tool shells; use
the copy bundled with Arduino IDE:
`C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe`.

Serial output is USB CDC (open at 115200). From PowerShell, use `System.IO.Ports.SerialPort`
with `DtrEnable` on.

Verification path: compile → flash → read serial and look at the screen. CI
(`.github/workflows/build.yml`) covers the compile on any change to `WeatherLCD/**`,
`libraries/**`, or the workflow file.

`defaultFW.bin` in the project root (git-ignored, local only) is a verified 8 MB image of the
board's factory firmware. Don't overwrite or delete it. Restoring it is
`esptool --chip esp32c6 --port <PORT> write-flash 0x0 defaultFW.bin`.

## Architecture

**Pins are fixed by the PCB.** LCD: SCK 1, MOSI 2, CS 14, DC 15, RST 22, backlight 23. SD card
(unused) shares SCK/MOSI, MISO 3, CS 4 — held high. I²C: SDA 18, SCL 19, shared by the external
BME280 (`0x76`), the onboard AXS5106L touch controller (`0x63`, reset 20, interrupt 21) and the
QMI8658A IMU (`0x6B`).

**Keep `Serial.setTxTimeoutMs(0)`.** With USB plugged into a PC but no program reading the port,
the core's default makes each `Serial.print` block for up to about 2 s once the transmit buffer
fills; `loop()` was measured stalling for 27 s, which looked like a touch hang. When testing
responsiveness, test with the serial port **closed** as well as open.

**Don't call `Wire.begin()` without pins first.** The core's default `SDA`/`SCL` for ESP32-C6
are 23/22 — this board's backlight and LCD reset. `setup()` calls `Wire.begin(18, 19)` before the
BME280 library's own bare `Wire.begin()`, which then does nothing.

**The display controller is a JD9853, driven through `Adafruit_ST7789`.** `initDisplay()` runs
the library's generic ST7789 init and then the vendor register table `JD9853_INIT` (from
Waveshare's demo). The 172-wide panel's 34-pixel column offset is handled by the library when
`init(172, 320)` is given the native portrait size.

**Vendored library** (`libraries/cactus_io_BME280_I2C`, unmodified upstream copy — do not edit
it; behaviour changes belong in the sketch): from cactus.io, no stated license. Quirk:
`getPressure_MB()` returns hPa (~1000); `getPressure_HP()` is mislabeled and returns pascals.
The sketch uses `_MB()`.

**Sketch structure** (`WeatherLCD/WeatherLCD.ino`):
- Two user knobs as `#define`: `TEMP_CAL_C` (°C offset added to every reading) and `ALTITUDE_M`
  (station altitude, metres — drives the sea-level reduction).
- `toSeaLevel()` — hypsometric reduction of station pressure to MSL.
- `drawDashboard()` / `drawMessage()` — compose a full frame on the `GFXcanvas16` (about 110 KB of
  heap), then `showFrame()` pushes it. The fonts have no degree glyph; it is drawn as a ring.
- `loop()` polls `tapped()` and, every `REFRESH_MS` (2 s) via a `millis()` check, calls
  `updateReading()`. `render()` draws the selected `Page` (dashboard, temperature, humidity,
  pressure) from the cached `latest` reading, so a tap redraws immediately. Keep `loop()`
  non-blocking. A missing sensor shows an error frame and is retried each cycle.
- Touch is read directly (no library): reset on GPIO20, falling-edge interrupt on GPIO21, then
  14 bytes from register `0x01`, byte 1 = finger count (protocol from Waveshare's driver).
  Position is ignored; `TAP_GAP_MS` turns the repeated reports of one press into one tap.

## Conventions

- `.gitattributes` normalises line endings to LF in the repo.
- `README.md` is the user-facing build/wiring/troubleshooting guide and `docs/wiring.svg` the
  wiring diagram — keep both in sync when hardware assumptions or the pin table change.

## Decisions

- **Adafruit libraries rather than Waveshare's Arduino_GFX / LVGL stack.** They come from the
  Library Manager, so CI can install them; the only board-specific part is the register table.
- **Touch is used only as tap-to-cycle.** IMU, SD and Wi-Fi are deliberately unused.
