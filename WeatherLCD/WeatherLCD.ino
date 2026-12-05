// WeatherLCD - read a BME280 (I2C 0x76) and show temperature, humidity and
// sea-level pressure as a colour dashboard on a Waveshare ESP32-C6-Touch-LCD-1.47
// (172x320 IPS, JD9853 controller, used here in landscape).
//
// Tap the touchscreen to cycle: dashboard -> temperature -> humidity ->
// pressure -> dashboard.
//
// Bus: SDA = GPIO18, SCL = GPIO19. These are the "SDA" / "SCL" header pins; the
// bus is shared with the onboard touch controller (0x63) and IMU (0x6B).
//
// Libraries:
//   Adafruit ST7735 and ST7789 Library, Adafruit GFX Library, Adafruit BusIO
//                          - from the Arduino Library Manager
//   cactus_io_BME280_I2C   - BME280 sensor, bundled in ../libraries

#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include <cactus_io_BME280_I2C.h>

// ---- board wiring (fixed by the Waveshare PCB) -----------------------------
const int8_t PIN_LCD_SCK  = 1;
const int8_t PIN_LCD_MOSI = 2;
const int8_t PIN_SD_MISO  = 3;
const int8_t PIN_SD_CS    = 4;
const int8_t PIN_LCD_CS   = 14;
const int8_t PIN_LCD_DC   = 15;
const int8_t PIN_I2C_SDA  = 18;
const int8_t PIN_I2C_SCL  = 19;
const int8_t PIN_TP_RST   = 20;
const int8_t PIN_TP_INT   = 21;
const int8_t PIN_LCD_RST  = 22;
const int8_t PIN_LCD_BL   = 23;

const uint8_t  BME_ADDR      = 0x76;
const uint8_t  TOUCH_ADDR    = 0x63;         // onboard AXS5106L
const uint16_t PANEL_WIDTH   = 172;          // native (portrait) size
const uint16_t PANEL_HEIGHT  = 320;
const uint8_t  SCREEN_ROTATION = 3;          // landscape; use 1 to turn it 180 deg
const int16_t  SCREEN_W      = PANEL_HEIGHT;
const int16_t  SCREEN_H      = PANEL_WIDTH;

const unsigned long REFRESH_MS = 2000;
// A touch counts as a new tap only after this long with no touch reports, so
// that one press (which reports repeatedly) advances one screen.
const unsigned long TAP_GAP_MS = 150;

// ---- user-adjustable calibration -------------------------------------------
// Temperature offset in degrees C, added to the raw reading. Negative trims
// down (e.g. to cancel sensor self-heating).
#define TEMP_CAL_C   -1.4

// Station altitude above sea level, in metres. Used to reduce the measured
// (station) pressure to its sea-level equivalent.
// Change this to your own altitude.
#define ALTITUDE_M    123.0
// ---------------------------------------------------------------------------

// ---- colours (RGB565) ------------------------------------------------------
const uint16_t COL_BG     = 0x0000;          // black
const uint16_t COL_CARD   = 0x18E4;          // dark slate
const uint16_t COL_LABEL  = 0x9CF3;          // grey
const uint16_t COL_TEXT   = 0xFFFF;          // white
const uint16_t COL_TEMP   = 0xFD20;          // orange
const uint16_t COL_HUM    = 0x45FF;          // sky blue
const uint16_t COL_PRESS  = 0x6F0D;          // green
const uint16_t COL_ERROR  = 0xF9E7;          // red

enum Page : uint8_t { PAGE_DASHBOARD, PAGE_TEMP, PAGE_HUMIDITY, PAGE_PRESSURE, PAGE_COUNT };

struct Reading {
  float tC, rh, staHPa, mslHPa;
};

Page    page = PAGE_DASHBOARD;
Reading latest;                              // valid while sensorReady
bool    sensorReady = false;
volatile bool touchPending = false;          // set by the touch interrupt

Adafruit_ST7789 tft(PIN_LCD_CS, PIN_LCD_DC, PIN_LCD_RST);
GFXcanvas16 canvas(SCREEN_W, SCREEN_H);      // off-screen frame, so no flicker
BME280_I2C bme(BME_ADDR);

// Vendor register setup for the JD9853 panel, taken from Waveshare's
// 01_gfx_helloworld demo (github.com/waveshareteam/ESP32-C6-Touch-LCD-1.47,
// Apache-2.0). Each entry is: command, data length, data bytes.
const uint8_t JD9853_INIT[] = {
  0xDF, 2,  0x98, 0x53,
  0xB2, 1,  0x23,
  0xB7, 4,  0x00, 0x47, 0x00, 0x6F,
  0xBB, 6,  0x1C, 0x1A, 0x55, 0x73, 0x63, 0xF0,
  0xC0, 2,  0x44, 0xA4,
  0xC1, 1,  0x16,
  0xC3, 8,  0x7D, 0x07, 0x14, 0x06, 0xCF, 0x71, 0x72, 0x77,
  0xC4, 12, 0x00, 0x00, 0xA0, 0x79, 0x0B, 0x0A, 0x16, 0x79, 0x0B, 0x0A, 0x16, 0x82,
  0xC8, 32, 0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
            0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
  0xD0, 5,  0x04, 0x06, 0x6B, 0x0F, 0x00,
  0xD7, 2,  0x00, 0x30,
  0xE6, 1,  0x14,
  0xDE, 1,  0x01,
  0xB7, 5,  0x03, 0x13, 0xEF, 0x35, 0x35,
  0xC1, 3,  0x14, 0x15, 0xC0,
  0xC2, 2,  0x06, 0x3A,
  0xC4, 2,  0x72, 0x12,
  0xBE, 1,  0x00,
  0xDE, 1,  0x02,
  0xE5, 3,  0x00, 0x02, 0x00,
  0xE5, 3,  0x01, 0x02, 0x00,
  0xDE, 1,  0x00,
  0x35, 1,  0x00,
  0x3A, 1,  0x05,
  0x2A, 4,  0x00, 0x22, 0x00, 0xCD,
  0x2B, 4,  0x00, 0x00, 0x01, 0x3F,
  0xDE, 1,  0x02,
  0xE5, 3,  0x00, 0x02, 0x00,
  0xDE, 1,  0x00,
  0x36, 1,  0x00,
  0x21, 0,
};

void initDisplay() {
  // The SD card shares SCK/MOSI with the LCD: keep it deselected.
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);

  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, LOW);             // dark until the first frame

  SPI.begin(PIN_LCD_SCK, PIN_SD_MISO, PIN_LCD_MOSI, -1);
  tft.init(PANEL_WIDTH, PANEL_HEIGHT);       // reset + generic ST7789 setup
  tft.setSPISpeed(40000000);

  tft.sendCommand(0x11);                     // sleep out
  delay(120);
  for (size_t i = 0; i < sizeof(JD9853_INIT);) {
    uint8_t cmd = JD9853_INIT[i++];
    uint8_t len = JD9853_INIT[i++];
    tft.sendCommand(cmd, &JD9853_INIT[i], len);
    i += len;
  }
  delay(10);
  tft.sendCommand(0x29);                     // display on

  tft.setRotation(SCREEN_ROTATION);
}

// Reduce a station-pressure reading to its sea-level equivalent (QNH-style),
// using the current temperature and a fixed station altitude.
float toSeaLevel(float stationHPa, float tempC, float altM) {
  return stationHPa *
         pow(1.0 - (0.0065 * altM) / (tempC + 0.0065 * altM + 273.15), -5.257);
}

int16_t textWidth(const char *s, const GFXfont *font) {
  int16_t x1, y1;
  uint16_t w, h;
  canvas.setFont(font);
  canvas.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  return x1 + w;
}

// Draw a string with its left edge at x. For the FreeFonts y is the baseline;
// for the built-in font (font == nullptr) it is the top of the text.
void drawText(int16_t x, int16_t y, const char *s, const GFXfont *font, uint16_t colour) {
  canvas.setFont(font);
  canvas.setTextColor(colour);
  canvas.setCursor(x, y);
  canvas.print(s);
}

void drawCentred(int16_t cx, int16_t y, const char *s, const GFXfont *font, uint16_t colour) {
  drawText(cx - textWidth(s, font) / 2, y, s, font, colour);
}

// A large reading with a smaller unit after it, centred on cx. The FreeFonts
// have no degree glyph, so it is drawn as a ring.
void drawReading(int16_t cx, int16_t baseline, const char *value, const char *unit,
                 bool degree, uint16_t colour) {
  const int16_t gap = 5;
  const int16_t degW = degree ? 10 : 0;
  int16_t valueW = textWidth(value, &FreeSansBold24pt7b);
  int16_t unitW  = textWidth(unit, &FreeSans12pt7b);
  int16_t x = cx - (valueW + gap + degW + unitW) / 2;

  drawText(x, baseline, value, &FreeSansBold24pt7b, colour);
  x += valueW + gap;
  if (degree) {
    canvas.drawCircle(x + 3, baseline - 14, 3, COL_TEXT);
    canvas.drawCircle(x + 3, baseline - 14, 2, COL_TEXT);
    x += degW;
  }
  drawText(x, baseline, unit, &FreeSans12pt7b, COL_TEXT);
}

void drawHeader(uint16_t statusColour) {
  canvas.fillScreen(COL_BG);
  drawCentred(SCREEN_W / 2, 19, "Weather station", &FreeSans9pt7b, COL_TEXT);
  canvas.fillCircle(SCREEN_W - 34, 13, 4, statusColour);
}

void showFrame() {
  tft.drawRGBBitmap(0, 0, canvas.getBuffer(), SCREEN_W, SCREEN_H);
}

void drawMessage(const char *line1, const char *line2, uint16_t colour) {
  drawHeader(colour);
  drawCentred(SCREEN_W / 2, 90, line1, &FreeSans12pt7b, colour);
  drawCentred(SCREEN_W / 2, 124, line2, &FreeSans9pt7b, COL_LABEL);
  showFrame();
}

void drawDashboard(float tC, float rh, float staHPa, float mslHPa) {
  char value[12];

  drawHeader(COL_PRESS);

  // temperature (left) and humidity (right)
  canvas.fillRoundRect(8,   28, 149, 76, 10, COL_CARD);
  canvas.fillRoundRect(163, 28, 149, 76, 10, COL_CARD);
  drawCentred(82,  37, "TEMPERATURE", nullptr, COL_LABEL);
  drawCentred(237, 37, "HUMIDITY",    nullptr, COL_LABEL);
  snprintf(value, sizeof(value), "%.1f", tC);
  drawReading(82, 90, value, "C", true, COL_TEMP);
  snprintf(value, sizeof(value), "%.1f", rh);
  drawReading(237, 90, value, "%", false, COL_HUM);

  // pressure, sea-level corrected, with the raw station value beside it
  canvas.fillRoundRect(8, 110, 304, 56, 10, COL_CARD);
  drawText(22, 117, "PRESSURE  (SEA LEVEL)", nullptr, COL_LABEL);
  snprintf(value, sizeof(value), "%.1f", mslHPa);
  drawText(22, 160, value, &FreeSansBold24pt7b, COL_PRESS);
  drawText(22 + textWidth(value, &FreeSansBold24pt7b) + 6, 160, "hPa", &FreeSans12pt7b, COL_TEXT);

  drawText(246, 136, "STATION", nullptr, COL_LABEL);
  snprintf(value, sizeof(value), "%.1f", staHPa);
  drawText(246, 150, value, nullptr, COL_TEXT);

  showFrame();
}

// One reading filling the screen. The value is the 24 pt font doubled; the unit
// goes underneath so that even "1050.0" fits.
void drawSingle(const char *label, const char *value, const char *unit, bool degree,
                const char *note, uint16_t colour) {
  canvas.fillScreen(COL_BG);
  canvas.fillRoundRect(8, 8, 304, 156, 12, COL_CARD);
  drawCentred(SCREEN_W / 2, 32, label, &FreeSans12pt7b, COL_LABEL);

  canvas.setTextSize(2);
  drawCentred(SCREEN_W / 2, 111, value, &FreeSansBold24pt7b, colour);
  canvas.setTextSize(1);

  const int16_t degW = degree ? 10 : 0;
  int16_t x = SCREEN_W / 2 - (degW + textWidth(unit, &FreeSans12pt7b)) / 2;
  if (degree) {
    canvas.drawCircle(x + 3, 123, 3, COL_TEXT);
    canvas.drawCircle(x + 3, 123, 2, COL_TEXT);
    x += degW;
  }
  drawText(x, 137, unit, &FreeSans12pt7b, COL_TEXT);
  drawCentred(SCREEN_W / 2, 143, note, nullptr, COL_LABEL);

  // position dots for the three single-reading screens
  for (uint8_t i = PAGE_TEMP; i < PAGE_COUNT; i++) {
    int16_t cx = SCREEN_W / 2 + (i - PAGE_HUMIDITY) * 14;
    canvas.fillCircle(cx, 156, 3, i == page ? colour : COL_LABEL);
  }

  showFrame();
}

// Draw whichever screen is selected, from the latest reading.
void render() {
  if (!sensorReady) {
    drawMessage("Sensor not found", "Check BME280 wiring (0x76)", COL_ERROR);
    return;
  }

  char value[12];
  char note[32];
  switch (page) {
    case PAGE_TEMP:
      snprintf(value, sizeof(value), "%.1f", latest.tC);
      drawSingle("Temperature", value, "C", true, "", COL_TEMP);
      break;
    case PAGE_HUMIDITY:
      snprintf(value, sizeof(value), "%.1f", latest.rh);
      drawSingle("Humidity", value, "% RH", false, "", COL_HUM);
      break;
    case PAGE_PRESSURE:
      snprintf(value, sizeof(value), "%.1f", latest.mslHPa);
      snprintf(note, sizeof(note), "STATION %.1f hPa", latest.staHPa);
      drawSingle("Pressure (sea level)", value, "hPa", false, note, COL_PRESS);
      break;
    default:
      drawDashboard(latest.tC, latest.rh, latest.staHPa, latest.mslHPa);
      break;
  }
}

void IRAM_ATTR onTouchInterrupt() {
  touchPending = true;
}

// Reset the AXS5106L and listen for its interrupt (sequence as in Waveshare's
// driver). Call after Wire.begin().
void initTouch() {
  pinMode(PIN_TP_INT, INPUT_PULLUP);
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, LOW);
  delay(200);
  digitalWrite(PIN_TP_RST, HIGH);
  delay(300);
  attachInterrupt(PIN_TP_INT, onTouchInterrupt, FALLING);
}

// Number of fingers in the controller's current report (0 if the read fails).
uint8_t touchCount() {
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(0x01);                          // touch data register
  if (Wire.endTransmission() != 0) return 0;
  if (Wire.requestFrom(TOUCH_ADDR, (uint8_t)14) != 14) return 0;
  uint8_t data[14];
  Wire.readBytes(data, sizeof(data));
  return data[1] <= 5 ? data[1] : 0;
}

// True once at the start of each tap.
bool tapped() {
  static unsigned long lastTouch = 0;
  static bool seen = false;
  if (!touchPending) return false;
  touchPending = false;
  if (touchCount() == 0) return false;

  unsigned long now = millis();
  bool isNew = !seen || now - lastTouch > TAP_GAP_MS;
  seen = true;
  lastTouch = now;
  return isNew;
}

bool sensorPresent() {
  Wire.beginTransmission(BME_ADDR);
  return Wire.endTransmission() == 0;
}

bool startSensor() {
  if (!sensorPresent() || !bme.begin()) return false;
  bme.setTempCal(TEMP_CAL_C);
  delay(500);                                // let the first conversion finish
  return true;
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  // Never wait for the PC. With USB plugged in but no program reading the port,
  // the default timeout stalls each print for seconds and freezes the screen and
  // touch. Unread output is dropped instead.
  Serial.setTxTimeoutMs(0);
#endif

  initDisplay();
  drawMessage("Starting...", "", COL_TEXT);
  digitalWrite(PIN_LCD_BL, HIGH);

  // Must come before bme.begin(): the board's default I2C pins are the LCD's
  // reset and backlight lines.
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  initTouch();
}

void updateReading() {
  // (Re)start the sensor if it is missing, so it can be plugged in or reseated
  // without restarting the board.
  if (sensorReady && !sensorPresent()) sensorReady = false;
  if (!sensorReady) sensorReady = startSensor();
  if (!sensorReady) {
    Serial.println(F("BME280 0x76 not responding"));
    return;
  }

  bme.readSensor();
  latest.tC     = bme.getTemperature_C();    // already includes TEMP_CAL_C
  latest.rh     = bme.getHumidity();
  latest.staHPa = bme.getPressure_MB();      // station pressure, hPa
  latest.mslHPa = toSeaLevel(latest.staHPa, latest.tC, ALTITUDE_M);

  // Full-precision copy to the serial monitor.
  Serial.print(latest.tC, 2);     Serial.print(F(" C  "));
  Serial.print(latest.rh, 2);     Serial.print(F(" %RH  station "));
  Serial.print(latest.staHPa, 2); Serial.print(F(" hPa  MSL "));
  Serial.print(latest.mslHPa, 2); Serial.println(F(" hPa"));
}

void loop() {
  static unsigned long last = 0;

  if (tapped()) {
    page = static_cast<Page>((page + 1) % PAGE_COUNT);
    Serial.print(F("tap: screen "));
    Serial.println(page);
    if (last != 0) render();                 // redraw at once, don't wait
  }

  if (last != 0 && millis() - last < REFRESH_MS) return;
  last = millis();
  updateReading();
  render();
}
