# Weather Station — ESP32-C6 Touch LCD + BME280

[![Build](https://github.com/zuvuyan/Weather-Station-ESP32-C6-Touch-LCD-BME280/actions/workflows/build.yml/badge.svg)](https://github.com/zuvuyan/Weather-Station-ESP32-C6-Touch-LCD-BME280/actions/workflows/build.yml)
[![License](https://img.shields.io/github/license/zuvuyan/Weather-Station-ESP32-C6-Touch-LCD-BME280?color=blue)](LICENSE)
[![Platform: Arduino](https://img.shields.io/badge/platform-Arduino-00979D?logo=arduino&logoColor=white)](https://www.arduino.cc/)
[![Board: ESP32-C6](https://img.shields.io/badge/board-ESP32--C6--Touch--LCD--1.47-E7352C)](https://docs.waveshare.com/ESP32-C6-Touch-LCD-1.47)
[![Sensor: BME280](https://img.shields.io/badge/sensor-BME280-e10098)](https://www.bosch-sensortec.com/products/environmental-sensors/humidity-sensors-bme280/)

Temperature, humidity and sea-level–corrected pressure as a colour dashboard on a
[Waveshare ESP32-C6-Touch-LCD-1.47](https://docs.waveshare.com/ESP32-C6-Touch-LCD-1.47), read from
a Bosch BME280 over four wires.

This is the successor to the
[Arduino Uno + 16×2 LCD version](https://github.com/zuvuyan/weather-station-uno-bme280-lcd).

![Wiring diagram](docs/wiring.svg)

![The finished display](docs/result.jpg)

---

## What it does

- Reads the BME280 every 2 s (`REFRESH_MS`).
- Shows temperature (°C), relative humidity (%) and pressure in landscape on the 1.47″ screen.
  The large pressure figure is the **station pressure reduced to sea level** for your altitude,
  so it matches the QNH your local airport / weather service quotes; the raw station pressure is
  shown beside it.
- **Tap the screen** to cycle through four screens: the dashboard, then temperature, humidity
  and sea-level pressure on their own in large figures, then back to the dashboard. Dots at the
  bottom show which single reading you are on.
- Mirrors full-precision values to the USB serial port (and logs each tap as `tap: screen N`):

  ```
  23.88 C  50.47 %RH  station 999.81 hPa  MSL 1014.06 hPa
  ```

- If the sensor isn't answering, the screen says `Sensor not found` and the sketch keeps
  retrying, so the sensor can be reseated without a restart.

The IMU, SD card slot, Wi-Fi and Bluetooth are not used yet.

## Bill of materials

| Qty | Part | Notes |
|----:|------|-------|
| 1 | Waveshare ESP32-C6-Touch-LCD-1.47 | The `-M` variant comes with pin headers fitted. |
| 1 | BME280 breakout, I²C | Powered from **3.3 V**. |
| 4 | Jumper wires | 3V3, GND, SCL, SDA |
| 1 | USB-C data cable | Powers the build, uploads, and carries the serial output |

## Wiring

With the board seen from the back and the USB-C port at the top, all four connections are on the
**right-hand** header.

| Net | Board header label | ESP32-C6 | BME280 |
|-----|--------------------|----------|--------|
| Power | `3V3` | — | `VCC` |
| Ground | `GND` | — | `GND` |
| I²C clock | `SCL` | GPIO19 | `SCL` |
| I²C data | `SDA` | GPIO18 | `SDA` |

> **Use `3V3`, not `VBUS`.** The ESP32-C6's pins are not 5 V tolerant, and many BME280 breakouts
> pull SDA/SCL up to whatever feeds `VCC`.

The bus is shared with two onboard devices:

| Device | Address |
|--------|---------|
| BME280 (SDO tied to GND) | `0x76` — change `BME_ADDR` to `0x77` if yours is strapped high |
| AXS5106L touch controller (onboard) | `0x63` |
| QMI8658A IMU (onboard) | `0x6B` |

## Libraries

| Library | Version tested | Source |
|---------|----------------|--------|
| Adafruit ST7735 and ST7789 Library | 1.11.0 | Library Manager |
| Adafruit GFX Library | 1.12.6 | Library Manager |
| Adafruit BusIO | 1.17.4 | Library Manager |
| `cactus_io_BME280_I2C` | — | **bundled** in [`libraries/`](libraries/) |

The board support package is **esp32 by Espressif Systems** (tested with 3.3.11).

## Build & upload

### Arduino IDE

1. Add `https://espressif.github.io/arduino-esp32/package_esp32_index.json` under
   **File → Preferences → Additional boards manager URLs**, then install **esp32** in the
   Boards Manager.
2. Install the three Adafruit libraries in the Library Manager, and copy
   `libraries/cactus_io_BME280_I2C` into your sketchbook `libraries/` folder.
3. Open `WeatherLCD/WeatherLCD.ino` and set, under **Tools**:

   | Setting | Value |
   |---------|-------|
   | Board | ESP32C6 Dev Module |
   | USB CDC On Boot | Enabled |
   | Flash Size | 8MB |
   | Partition Scheme | 8M with spiffs |

4. Select the serial port and upload.

### arduino-cli

```sh
arduino-cli core install esp32:esp32 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install "Adafruit ST7735 and ST7789 Library" "Adafruit GFX Library" "Adafruit BusIO"

FQBN=esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB
arduino-cli compile --fqbn $FQBN --libraries ./libraries ./WeatherLCD

# find the board, then flash it
arduino-cli board list
arduino-cli upload --fqbn $FQBN -p <PORT> ./WeatherLCD
```

If the upload can't connect, hold **BOOT**, tap **RESET**, release **BOOT**, and try again.

The same compile runs in CI — see [`.github/workflows/build.yml`](.github/workflows/build.yml).

## Keeping the factory firmware

To save what is on a new board before overwriting it, and to put it back later, use `esptool`
(bundled with the esp32 board package):

```sh
esptool --chip esp32c6 --port <PORT> read-flash 0x0 0x800000 defaultFW.bin
esptool --chip esp32c6 --port <PORT> write-flash 0x0 defaultFW.bin
```

`*.bin` files are git-ignored.

## Configuration

Settings near the top of `WeatherLCD/WeatherLCD.ino`:

```c
#define TEMP_CAL_C   -1.4     // °C added to every reading; negative cancels self-heating
#define ALTITUDE_M    123.0   // your altitude above sea level, in metres
```

- **`TEMP_CAL_C`** — `-1.4` was measured on the earlier Uno build. Compare against a reference
  thermometer and set it again for your layout; keep the sensor away from the board and screen.
- **`ALTITUDE_M`** — needed for the sea-level pressure reduction. Roughly **+12 hPa per 100 m**.
  Find yours with the [Open-Meteo elevation API](https://open-meteo.com/en/docs/elevation-api)
  or a topographic map.

Other constants in the same file: `REFRESH_MS`, `TAP_GAP_MS`, `BME_ADDR` (`0x76`), `SCREEN_ROTATION`
(`3`, or `1` to turn the picture through 180°).

## Troubleshooting

| Symptom | Likely cause / fix |
|---------|--------------------|
| `Sensor not found` | Check 3V3 / GND / SCL / SDA, and try `BME_ADDR = 0x77`. |
| Readings are implausible | Check the module really is a BME280 (a BMP280 has no humidity and is rejected at startup). |
| Picture upside down | Set `SCREEN_ROTATION` to `1` (default is `3`). |
| Screen stays dark | Check the upload succeeded and the board settings above. |
| Taps do nothing | Watch the serial monitor for `tap: screen N`. Peel off any protective film and tap with a bare finger. |
| One tap skips a screen | Increase `TAP_GAP_MS`. |
| Freezes after a while when plugged into a PC | `Serial.setTxTimeoutMs(0)` in `setup()` prevents this; keep it if you edit the sketch. |
| Nothing on the serial monitor | **USB CDC On Boot** must be **Enabled**. |

## How it works

**Display.** The panel is 172×320 with a JD9853 controller. The Adafruit ST7789 driver does the
drawing, after `initDisplay()` loads the JD9853 register setup from Waveshare's demo code. Each
frame is drawn off-screen (`GFXcanvas16`) and sent in one go, so it doesn't flicker.

**Touch.** The onboard AXS5106L raises an interrupt (GPIO21) while the screen is touched; the
sketch then reads the finger count over I²C. Only the tap matters, not its position. Reports
less than `TAP_GAP_MS` (150 ms) apart count as the same press.

**Sensor.** `cactus_io_BME280_I2C` reads the BME280's factory calibration coefficients in
`begin()` and applies Bosch's compensation formulas on every `readSensor()`, returning
compensated °C, %RH and pascals. `getPressure_MB()` gives hectopascals (≡ millibars).

**Sea-level pressure.** The station reading is reduced with the standard hypsometric form:

```
p0 = p · ( 1 − 0.0065·h / (T + 0.0065·h + 273.15) ) ^ −5.257
```

where `p` is station pressure, `h` is `ALTITUDE_M`, and `T` is the current temperature in °C.

## License

Apache License 2.0 — see [`LICENSE`](LICENSE) and [`NOTICE`](NOTICE).

The bundled library in [`libraries/`](libraries/) is third-party and carries its own terms
(see [`libraries/README.md`](libraries/README.md)).

## Credits

- BME280 driver — [cactus.io](https://cactus.io)
- JD9853 display setup — [Waveshare demo code](https://github.com/waveshareteam/ESP32-C6-Touch-LCD-1.47)
- Display libraries — [Adafruit](https://github.com/adafruit)
- Project — [Zuvuyan](https://github.com/Zuvuyan)
