# Bundled library

This library is not in the Arduino Library Manager, so it is vendored here to make the project
build from a clean checkout. It is an unmodified copy.

**To use it:** either copy the folder into your Arduino sketchbook `libraries/` directory
(`~/Arduino/libraries/` on macOS/Linux, `%USERPROFILE%\Documents\Arduino\libraries\` on
Windows) and restart the IDE, or build with
`arduino-cli compile --libraries ./libraries ...` as shown in the top-level README.

The display libraries the sketch uses (Adafruit) are installed from the Library Manager.

---

## cactus_io_BME280_I2C

- **Purpose:** reads the Bosch BME280, applying the factory calibration compensation, and
  returns temperature (°C/°F), relative humidity (%) and pressure (Pa / hPa / mbar).
- **Upstream:** cactus.io — search "cactus.io BME280 library". Constructor `BME280_I2C(0x76)`
  selects the alternate I²C address.
- **License:** none stated. The source carries only `No warranty is given`. Included here
  unmodified for convenience; if redistribution licensing matters for your use, download it
  from cactus.io yourself.
- **Changes:** none, except removing a stray `.DS_Store`.
