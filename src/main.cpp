#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <Adafruit_BMP280.h>
#include <WiFi.h>
#include <Wire.h>
#include <driver/i2s.h>
#include <esp_idf_version.h>
#include <time.h>

#include "config.h"

constexpr int STATUS_LED = 15;

// Verified GC9A01 wiring for ESP32-C6 Super Mini.
constexpr int PIN_TFT_SCLK = 4;
constexpr int PIN_TFT_MOSI = 6;
constexpr int PIN_TFT_DC = 2;
constexpr int PIN_TFT_CS = 7;
constexpr int PIN_TFT_RST = 1;
constexpr uint32_t TFT_SPI_FREQUENCY = 20000000;

// Sensor wiring for ESP32-C6 Super Mini. TFT pins above are verified and unchanged.
constexpr int PIN_I2C_SDA = 19;
constexpr int PIN_I2C_SCL = 20;
constexpr int PIN_I2S_BCLK = 21;
constexpr int PIN_I2S_WS = 22;
constexpr int PIN_I2S_DIN = 23;
constexpr uint8_t BMX280_PRIMARY_ADDRESS = 0x76;
constexpr uint8_t BMX280_SECONDARY_ADDRESS = 0x77;
constexpr uint32_t BMX280_I2C_CLOCK = 100000;
constexpr uint8_t BMP280_CHIP_ID = 0x58;
constexpr uint8_t BMX280_CHIP_ID_REG = 0xD0;

constexpr int SCREEN_W = 240;
constexpr int SCREEN_H = 240;
constexpr int CX = SCREEN_W / 2;
constexpr int CY = SCREEN_H / 2;
constexpr int OUTER_R = 116;
constexpr uint32_t TARGET_FRAME_MS = 40;  // 25 FPS
constexpr uint32_t ENV_READ_MS = 2000;
constexpr uint32_t SENSOR_LOG_MS = 2000;
constexpr uint32_t SURPRISE_HOLD_MS = 2000;
constexpr int I2S_SAMPLE_RATE = 16000;
constexpr int I2S_SAMPLE_COUNT = 256;
constexpr i2s_port_t I2S_PORT = I2S_NUM_0;

// Polished cyber gadget palette.
constexpr uint16_t COL_BG = 0x0002;
constexpr uint16_t COL_BG_2 = 0x0024;
constexpr uint16_t COL_PANEL = 0x0867;
constexpr uint16_t COL_PANEL_DARK = 0x0206;
constexpr uint16_t COL_SHADOW = 0x0006;
constexpr uint16_t COL_WHITE = 0xEFFF;
constexpr uint16_t COL_DIM = 0x5AEB;
constexpr uint16_t COL_GRID = 0x10A4;
constexpr uint16_t COL_AMBER = 0xFD20;
constexpr uint16_t COL_AMBER_DIM = 0x7A80;
constexpr uint16_t COL_CYAN = 0x07FF;
constexpr uint16_t COL_CYAN_DIM = 0x03B7;
constexpr uint16_t COL_GREEN = 0x07E0;
constexpr uint16_t COL_RED = 0xF800;
constexpr uint16_t COL_ORANGE = 0xFA60;
constexpr uint16_t COL_YELLOW = 0xFFE0;
constexpr uint16_t COL_BLUE_DARK = 0x0149;
constexpr uint16_t COL_BLUE = 0x03DF;

Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_TFT_DC, PIN_TFT_CS, PIN_TFT_SCLK, PIN_TFT_MOSI, GFX_NOT_DEFINED);
Arduino_GFX *gfx = new Arduino_GC9A01(bus, PIN_TFT_RST, 0, true);
Arduino_Canvas *displayFrame = new Arduino_Canvas(SCREEN_W, SCREEN_H, gfx);

class ScaledGFX : public Arduino_GFX {
 public:
  ScaledGFX(Arduino_GFX *target, float scale, int16_t anchorX, int16_t anchorY)
      : Arduino_GFX(SCREEN_W, SCREEN_H), _target(target), _scale(scale), _anchorX(anchorX), _anchorY(anchorY) {}

  bool begin(int32_t speed = GFX_NOT_DEFINED) override {
    return true;
  }

  void writePixelPreclipped(int16_t x, int16_t y, uint16_t color) override {
    _target->drawPixel(scaleX(x), scaleY(y), color);
  }

  void writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override {
    int16_t x0 = scaleX(x);
    int16_t x1 = scaleX(x + w);
    if (x1 < x0) {
      int16_t t = x0;
      x0 = x1;
      x1 = t;
    }
    _target->fillRect(x0, scaleY(y), max((int16_t)1, (int16_t)(x1 - x0)), 1, color);
  }

  void writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override {
    int16_t y0 = scaleY(y);
    int16_t y1 = scaleY(y + h);
    if (y1 < y0) {
      int16_t t = y0;
      y0 = y1;
      y1 = t;
    }
    _target->fillRect(scaleX(x), y0, 1, max((int16_t)1, (int16_t)(y1 - y0)), color);
  }

  void writeFillRectPreclipped(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override {
    int16_t x0 = scaleX(x);
    int16_t x1 = scaleX(x + w);
    int16_t y0 = scaleY(y);
    int16_t y1 = scaleY(y + h);
    if (x1 < x0) {
      int16_t t = x0;
      x0 = x1;
      x1 = t;
    }
    if (y1 < y0) {
      int16_t t = y0;
      y0 = y1;
      y1 = t;
    }
    _target->fillRect(x0, y0, max((int16_t)1, (int16_t)(x1 - x0)), max((int16_t)1, (int16_t)(y1 - y0)), color);
  }

  void writeLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color) override {
    _target->drawLine(scaleX(x0), scaleY(y0), scaleX(x1), scaleY(y1), color);
  }

 private:
  Arduino_GFX *_target;
  float _scale;
  int16_t _anchorX;
  int16_t _anchorY;

  int16_t scaleX(int16_t x) const {
    return _anchorX + (int16_t)roundf((x - _anchorX) * _scale);
  }

  int16_t scaleY(int16_t y) const {
    return _anchorY + (int16_t)roundf((y - _anchorY) * _scale);
  }
};

ScaledGFX petFrame(displayFrame, 0.90f, CX, 120);
Arduino_GFX *frame = displayFrame;
Adafruit_BMP280 bmp280(&Wire);
int32_t i2sSamples[I2S_SAMPLE_COUNT];

enum PetState {
  PET_IDLE,
  PET_HAPPY,
  PET_SLEEPY,
  PET_ALERT,
  PET_HOT,
  PET_COLD,
  PET_LISTENING,
  PET_SURPRISED
};

enum PetEmotion {
  EMO_IDLE,
  EMO_HAPPY,
  EMO_HUNGRY,
  EMO_SLEEPY,
  EMO_ALERT,
  EMO_HOT,
  EMO_COLD,
  EMO_LISTENING,
  EMO_SURPRISED
};

enum TextAlign {
  ALIGN_LEFT,
  ALIGN_CENTER,
  ALIGN_RIGHT
};

enum EnvSensorKind {
  ENV_NONE,
  ENV_BMP280
};

struct ClockState {
  time_t baseEpoch = 0;
  uint32_t baseMillis = 0;
  bool ntpSynced = false;
};

struct PetStatus {
  int mood = 76;
  int energy = 88;
  int signal = 62;
  PetState state = PET_IDLE;
  uint32_t lastMoodTick = 0;
  uint32_t lastStateChange = 0;
};

struct SensorStatus {
  EnvSensorKind envKind = ENV_NONE;
  bool envOnline = false;
  uint8_t envAddress = 0;
  uint8_t envChipId = 0;
  bool micOnline = false;
  bool micReadOk = false;
  float temperatureC = NAN;
  float soundRaw = 0.0f;
  float soundLevel = 0.0f;
  float soundPrevious = 0.0f;
  uint32_t lastEnvRead = 0;
  uint32_t lastSensorLog = 0;
  uint32_t surpriseUntil = 0;
};

ClockState clockState;
PetStatus pet;
SensorStatus sensors;

uint32_t lastFrame = 0;
String syncLabel = "LOCAL";

void logLine(const char *message) {
  Serial.println(message);
  Serial.flush();
}

float degToRad(float deg) {
  return deg * PI / 180.0f;
}

int polarX(int cx, int radius, float degrees) {
  return cx + cosf(degToRad(degrees - 90.0f)) * radius;
}

int polarY(int cy, int radius, float degrees) {
  return cy + sinf(degToRad(degrees - 90.0f)) * radius;
}

int ringX(int radius, float degrees) {
  return polarX(CX, radius, degrees);
}

int ringY(int radius, float degrees) {
  return polarY(CY, radius, degrees);
}

void drawText(const char *text, int16_t x, int16_t y, uint16_t color, uint8_t size = 1, TextAlign align = ALIGN_CENTER) {
  int16_t x1 = 0;
  int16_t y1 = 0;
  uint16_t w = 0;
  uint16_t h = 0;

  frame->setTextSize(size);
  frame->setTextColor(color);
  frame->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);

  int16_t cursorX = x - x1;
  if (align == ALIGN_CENTER) {
    cursorX = x - (w / 2) - x1;
  } else if (align == ALIGN_RIGHT) {
    cursorX = x - w - x1;
  }

  frame->setCursor(cursorX, y - (h / 2) - y1);
  frame->print(text);
}

void drawArcDots(int cx, int cy, int radius, int dotRadius, float startDeg, float endDeg, uint16_t color, float step = 3.0f) {
  if (endDeg < startDeg) {
    float tmp = startDeg;
    startDeg = endDeg;
    endDeg = tmp;
  }

  for (float a = startDeg; a <= endDeg; a += step) {
    frame->fillCircle(polarX(cx, radius, a), polarY(cy, radius, a), dotRadius, color);
  }
}

time_t compileTimeEpoch() {
  struct tm t = {};
  char monthStr[4] = {};
  int day = 1;
  int year = 2026;
  int hour = 0;
  int minute = 0;
  int second = 0;

  sscanf(__DATE__, "%3s %d %d", monthStr, &day, &year);
  sscanf(__TIME__, "%d:%d:%d", &hour, &minute, &second);

  const char *months = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char *found = strstr(months, monthStr);
  int month = found ? ((found - months) / 3) : 0;

  t.tm_year = year - 1900;
  t.tm_mon = month;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_sec = second;
  t.tm_isdst = -1;

  return mktime(&t);
}

uint32_t clockElapsedMs() {
  return millis() - clockState.baseMillis;
}

time_t currentEpoch() {
  return clockState.baseEpoch + (clockElapsedMs() / 1000);
}

float smoothSecond(const struct tm &local) {
  return local.tm_sec + ((clockElapsedMs() % 1000) / 1000.0f);
}

bool wifiCredentialsPresent() {
  return strlen(WIFI_SSID) > 0;
}

PetEmotion currentEmotion() {
  if (pet.state == PET_SURPRISED) return EMO_SURPRISED;
  if (pet.state == PET_LISTENING) return EMO_LISTENING;
  if (pet.state == PET_HOT) return EMO_HOT;
  if (pet.state == PET_COLD) return EMO_COLD;
  if (pet.signal < 22 || pet.state == PET_ALERT) return EMO_ALERT;
  if (pet.energy < 35 || pet.state == PET_SLEEPY) return EMO_SLEEPY;
  if (pet.energy < 50) return EMO_HUNGRY;
  if (pet.mood > 72 || pet.state == PET_HAPPY) return EMO_HAPPY;
  return EMO_IDLE;
}

const char *speechText() {
  PetEmotion emotion = currentEmotion();
  if (emotion == EMO_SURPRISED) return "WHAT?!";
  if (emotion == EMO_LISTENING) return "LISTENING";
  if (emotion == EMO_HOT) return "TOO HOT!";
  if (emotion == EMO_COLD) return "COLD...";
  if (emotion == EMO_ALERT) return "SIGNAL LOW";
  if (emotion == EMO_SLEEPY) return "SLEEPY";
  if (emotion == EMO_HUNGRY) return "HUNGRY";
  if (emotion == EMO_HAPPY) return "COMFY";
  if (clockState.ntpSynced) return "SYNCED";
  return "ONLINE";
}

uint16_t emotionColor() {
  PetEmotion emotion = currentEmotion();
  if (emotion == EMO_SURPRISED || emotion == EMO_HOT) return COL_ORANGE;
  if (emotion == EMO_COLD) return COL_CYAN;
  if (emotion == EMO_LISTENING) return COL_CYAN;
  if (emotion == EMO_ALERT) return COL_RED;
  if (emotion == EMO_HUNGRY || emotion == EMO_SLEEPY) return COL_AMBER;
  if (emotion == EMO_HAPPY) return COL_GREEN;
  return COL_CYAN;
}

void failBlink(const char *message) {
  logLine(message);
  while (true) {
    digitalWrite(STATUS_LED, !digitalRead(STATUS_LED));
    delay(250);
  }
}

void setupDisplay() {
  logLine("display init start");
  Serial.printf("Pins SCLK=%d MOSI=%d DC=%d CS=%d RST=%d\n", PIN_TFT_SCLK, PIN_TFT_MOSI, PIN_TFT_DC, PIN_TFT_CS, PIN_TFT_RST);

  if (!gfx->begin(TFT_SPI_FREQUENCY)) {
    failBlink("gfx->begin() FAILED");
  }

  if (!frame->begin()) {
    failBlink("canvas begin FAILED");
  }

  frame->setRotation(0);
  frame->fillScreen(COL_BG);
  frame->flush();
  logLine("display initialized");
}

const char *petStateName(PetState state) {
  switch (state) {
    case PET_IDLE: return "PET_IDLE";
    case PET_HAPPY: return "PET_HAPPY";
    case PET_SLEEPY: return "PET_SLEEPY";
    case PET_ALERT: return "PET_ALERT";
    case PET_HOT: return "PET_HOT";
    case PET_COLD: return "PET_COLD";
    case PET_LISTENING: return "PET_LISTENING";
    case PET_SURPRISED: return "PET_SURPRISED";
  }

  return "PET_UNKNOWN";
}

const char *envSensorName() {
  if (sensors.envKind == ENV_BMP280) return "BMP280";
  return "ENV";
}

void clearEnvSensor() {
  sensors.envKind = ENV_NONE;
  sensors.envOnline = false;
  sensors.envAddress = 0;
  sensors.envChipId = 0;
  sensors.temperatureC = NAN;
}

bool readBmx280ChipId(uint8_t address, uint8_t &chipId) {
  Wire.beginTransmission(address);
  Wire.write(BMX280_CHIP_ID_REG);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  if (Wire.requestFrom((int)address, 1) != 1) {
    return false;
  }

  chipId = Wire.read();
  return true;
}

void scanI2cBus() {
  Serial.print("I2C scan:");
  bool found = false;
  for (uint8_t address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      Serial.printf(" 0x%02X", address);
      found = true;
    }
  }
  if (!found) {
    Serial.print(" none");
  }
  Serial.println();
}

bool configureBmx280(uint8_t address) {
  uint8_t chipId = 0;
  if (!readBmx280ChipId(address, chipId)) {
    Serial.printf("BMP280 not detected at 0x%02X\n", address);
    return false;
  }

  Serial.printf("BMP280 response at 0x%02X, chip id 0x%02X\n", address, chipId);

  if (chipId == BMP280_CHIP_ID) {
    if (!bmp280.begin(address)) {
      Serial.printf("Adafruit BMP280 begin failed at 0x%02X\n", address);
      return false;
    }

    sensors.envKind = ENV_BMP280;
    sensors.envOnline = true;
    sensors.envAddress = address;
    sensors.envChipId = chipId;
    Serial.printf("BMP280 initialized at 0x%02X; temperature online\n", address);
    return true;
  }

  Serial.printf("Unsupported temperature sensor at 0x%02X, chip id 0x%02X; expected BMP280 0x58\n", address, chipId);
  return false;
}

void setupEnvSensor() {
  clearEnvSensor();
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(BMX280_I2C_CLOCK);
  Serial.printf("BMP280 I2C pins SDA=%d SCL=%d clock=%lu address=0x%02X fallback=0x%02X\n",
                PIN_I2C_SDA, PIN_I2C_SCL, BMX280_I2C_CLOCK, BMX280_PRIMARY_ADDRESS, BMX280_SECONDARY_ADDRESS);
  scanI2cBus();

  if (configureBmx280(BMX280_PRIMARY_ADDRESS)) {
    return;
  }

  configureBmx280(BMX280_SECONDARY_ADDRESS);
  if (sensors.envOnline) {
    return;
  }

  logLine("BMP280 failed");
}

void setupI2sMic() {
  Serial.printf("INMP441 I2S pins BCLK=%d WS=%d DIN=%d\n", PIN_I2S_BCLK, PIN_I2S_WS, PIN_I2S_DIN);

  i2s_config_t i2sConfig = {};
  i2sConfig.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  i2sConfig.sample_rate = I2S_SAMPLE_RATE;
  i2sConfig.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  i2sConfig.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
#if ESP_IDF_VERSION_MAJOR >= 5
  i2sConfig.communication_format = I2S_COMM_FORMAT_STAND_I2S;
#else
  i2sConfig.communication_format = I2S_COMM_FORMAT_I2S;
#endif
  i2sConfig.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  i2sConfig.dma_buf_count = 4;
  i2sConfig.dma_buf_len = I2S_SAMPLE_COUNT;
  i2sConfig.use_apll = false;
  i2sConfig.tx_desc_auto_clear = false;
  i2sConfig.fixed_mclk = 0;

  esp_err_t err = i2s_driver_install(I2S_PORT, &i2sConfig, 0, nullptr);
  if (err != ESP_OK) {
    sensors.micOnline = false;
    Serial.printf("INMP441 initialized failed: %d\n", err);
    return;
  }

  i2s_pin_config_t pinConfig = {};
#if ESP_IDF_VERSION_MAJOR >= 5
  pinConfig.mck_io_num = I2S_PIN_NO_CHANGE;
#endif
  pinConfig.bck_io_num = PIN_I2S_BCLK;
  pinConfig.ws_io_num = PIN_I2S_WS;
  pinConfig.data_out_num = I2S_PIN_NO_CHANGE;
  pinConfig.data_in_num = PIN_I2S_DIN;

  err = i2s_set_pin(I2S_PORT, &pinConfig);
  if (err != ESP_OK) {
    i2s_driver_uninstall(I2S_PORT);
    sensors.micOnline = false;
    Serial.printf("INMP441 initialized failed: %d\n", err);
    return;
  }

  i2s_zero_dma_buffer(I2S_PORT);
  sensors.micOnline = true;
  logLine("INMP441 initialized");
}

void setupSensors() {
  setupEnvSensor();
  setupI2sMic();
}

void readEnvSensor(uint32_t now) {
  if (!sensors.envOnline || now - sensors.lastEnvRead < ENV_READ_MS) {
    return;
  }

  sensors.lastEnvRead = now;

  if (sensors.envKind == ENV_BMP280) {
    sensors.temperatureC = bmp280.readTemperature();
  } else {
    sensors.temperatureC = NAN;
  }

  bool temperatureInvalid = isnan(sensors.temperatureC) || sensors.temperatureC < -40.0f || sensors.temperatureC > 85.0f;
  if (temperatureInvalid) {
    Serial.printf("%s environmental read invalid: temp=%.2f C\n", envSensorName(), sensors.temperatureC);
    sensors.temperatureC = NAN;
    Serial.printf("%s read failed\n", envSensorName());
  }
}

void readI2sMic(uint32_t now) {
  if (!sensors.micOnline) {
    sensors.soundLevel *= 0.92f;
    return;
  }

  size_t bytesRead = 0;
  esp_err_t err = i2s_read(I2S_PORT, i2sSamples, sizeof(i2sSamples), &bytesRead, pdMS_TO_TICKS(1));
  if (err != ESP_OK || bytesRead == 0) {
    sensors.micReadOk = false;
    sensors.soundLevel *= 0.92f;
    return;
  }

  int sampleCount = bytesRead / sizeof(i2sSamples[0]);
  double sumSquares = 0.0;
  for (int i = 0; i < sampleCount; i++) {
    int32_t sample = i2sSamples[i] >> 8;  // INMP441 presents 24-bit data in a 32-bit slot.
    sumSquares += (double)sample * (double)sample;
  }

  float rms = sqrtf(sumSquares / sampleCount);
  float rawLevel = constrain((log10f(rms + 1.0f) - 3.5f) * 33.0f, 0.0f, 100.0f);

  sensors.soundPrevious = sensors.soundLevel;
  sensors.soundRaw = rawLevel;
  sensors.soundLevel = (sensors.soundLevel * 0.82f) + (rawLevel * 0.18f);
  sensors.micReadOk = true;

  if (rawLevel > 72.0f && rawLevel - sensors.soundPrevious > 22.0f) {
    sensors.surpriseUntil = now + SURPRISE_HOLD_MS;
  }
}

void logSensors(uint32_t now) {
  if (now - sensors.lastSensorLog < SENSOR_LOG_MS) {
    return;
  }

  sensors.lastSensorLog = now;
  if (sensors.envOnline && !isnan(sensors.temperatureC)) {
    Serial.printf("%s at 0x%02X chip 0x%02X, temperature: %.1f C",
                  envSensorName(), sensors.envAddress, sensors.envChipId, sensors.temperatureC);
  } else {
    Serial.print("temperature: -- C");
  }

  Serial.printf(", sound level: %.0f, selected pet state: %s\n", sensors.soundLevel, petStateName(pet.state));
}

void updateSensors() {
  uint32_t now = millis();
  readEnvSensor(now);
  readI2sMic(now);
  logSensors(now);
}

void drawScanlines(uint32_t now) {
  int offset = (now / 120) % 12;
  for (int y = 43 + offset; y < 184; y += 12) {
    frame->drawFastHLine(42, y, 156, 0x0841);
  }
}

void drawParticles(uint32_t now) {
  for (int i = 0; i < 9; i++) {
    int x = 54 + ((i * 43 + now / 120) % 132);
    int y = 63 + ((i * 31 + now / 210) % 104);
    int dx = x - CX;
    int dy = y - 113;
    if ((dx * dx + dy * dy) > 74 * 74) continue;

    uint16_t c = (i % 3 == 0) ? COL_CYAN_DIM : ((i % 3 == 1) ? COL_AMBER_DIM : 0x03A0);
    frame->drawPixel(x, y, c);
    if ((now / 240 + i) % 3 == 0) {
      frame->drawPixel(x + 1, y, c);
    }
  }
}

void drawBackground() {
  uint32_t now = millis();

  frame->fillScreen(COL_BG);
  frame->fillCircle(CX, CY, 119, COL_BG);
  frame->fillCircle(CX, CY, 112, COL_BG_2);
  frame->fillCircle(CX, CY, 86, COL_BG);

  drawScanlines(now);
  drawParticles(now);
}

void drawOuterWatchRing() {
  uint32_t now = millis();
  time_t epoch = currentEpoch();
  struct tm local;
  localtime_r(&epoch, &local);

  float sec = smoothSecond(local);
  float rotate = fmodf(now * 0.018f, 360.0f);

  frame->drawCircle(CX, CY, OUTER_R, COL_AMBER_DIM);
  frame->drawCircle(CX, CY, OUTER_R - 5, 0x1946);
  frame->drawCircle(CX, CY, OUTER_R - 9, 0x08A4);

  for (int i = 0; i < 12; i++) {
    float deg = i * 30.0f;
    uint16_t c = (i % 3 == 0) ? COL_AMBER : COL_AMBER_DIM;
    frame->drawLine(ringX(105, deg), ringY(105, deg), ringX(114, deg), ringY(114, deg), c);
  }

  // Keep the watch identity at the edge so it never competes with the pet.
  drawArcDots(CX, CY, 110, 1, rotate, rotate + 26, COL_CYAN, 6);
  drawArcDots(CX, CY, 110, 1, rotate + 166, rotate + 190, COL_AMBER, 6);
  drawArcDots(CX, CY, 113, 1, -90, -90 + sec * 6.0f, COL_GREEN, 6);

  int sx = ringX(111, sec * 6.0f);
  int sy = ringY(111, sec * 6.0f);
  frame->fillCircle(sx, sy, 3, COL_GREEN);
}

void drawWifiIcon(int x, int y, bool active) {
  uint16_t c = active ? COL_GREEN : COL_AMBER_DIM;
  frame->drawFastHLine(x - 7, y, 15, c);
  frame->drawFastHLine(x - 5, y + 4, 11, c);
  frame->drawFastHLine(x - 2, y + 8, 5, c);
  frame->fillCircle(x, y + 12, 1, c);
}

void drawBatteryIcon(int x, int y, int percent) {
  uint16_t c = percent < 25 ? COL_RED : COL_GREEN;
  frame->drawRoundRect(x, y, 25, 10, 2, COL_DIM);
  frame->fillRect(x + 25, y + 3, 2, 4, COL_DIM);
  frame->fillRoundRect(x + 2, y + 2, map(percent, 0, 100, 0, 21), 6, 2, c);
}

void drawTinyMoodIcon(int x, int y) {
  uint16_t c = emotionColor();
  frame->drawCircle(x, y, 6, c);
  frame->fillRect(x - 3, y - 2, 2, 2, c);
  frame->fillRect(x + 2, y - 2, 2, 2, c);

  PetEmotion emotion = currentEmotion();
  if (emotion == EMO_HAPPY) {
    frame->drawFastHLine(x - 3, y + 3, 7, c);
    frame->drawPixel(x - 4, y + 2, c);
    frame->drawPixel(x + 4, y + 2, c);
  } else if (emotion == EMO_ALERT || emotion == EMO_HUNGRY) {
    frame->drawFastHLine(x - 4, y + 4, 9, c);
  } else {
    frame->drawFastHLine(x - 3, y + 2, 7, c);
  }
}

void drawStatusBar() {
  frame->fillRoundRect(49, 11, 142, 21, 8, COL_SHADOW);
  frame->fillRoundRect(51, 12, 138, 19, 7, COL_PANEL_DARK);
  frame->drawRoundRect(51, 12, 138, 19, 7, 0x2966);

  drawWifiIcon(65, 15, clockState.ntpSynced);
  drawText(clockState.ntpSynced ? "N" : "L", 89, 22, clockState.ntpSynced ? COL_GREEN : COL_AMBER, 1);
  drawTinyMoodIcon(121, 22);
  drawBatteryIcon(153, 17, 70);
}

void drawIconHeart(int x, int y, uint16_t c) {
  frame->fillCircle(x - 2, y - 1, 2, c);
  frame->fillCircle(x + 2, y - 1, 2, c);
  frame->fillTriangle(x - 5, y, x + 5, y, x, y + 6, c);
}

void drawIconSignal(int x, int y, uint16_t c) {
  frame->fillRect(x - 5, y + 3, 2, 3, c);
  frame->fillRect(x - 1, y, 2, 6, c);
  frame->fillRect(x + 3, y - 4, 2, 10, c);
}

void drawMiniMeter(int x, int y, int value, uint16_t c, uint8_t icon) {
  frame->fillRoundRect(x, y, 42, 14, 5, COL_PANEL_DARK);
  frame->drawRoundRect(x, y, 42, 14, 5, 0x2126);

  if (icon == 0) {
    drawIconHeart(x + 8, y + 4, c);
  } else if (icon == 1) {
    frame->drawRect(x + 4, y + 4, 9, 5, c);
    frame->fillRect(x + 13, y + 6, 1, 2, c);
  } else {
    drawIconSignal(x + 9, y + 4, c);
  }

  for (int i = 0; i < 3; i++) {
    uint16_t block = value >= (i + 1) * 33 ? c : 0x10A2;
    frame->fillRoundRect(x + 19 + i * 6, y + 5, 4, 5, 2, block);
  }
}

void drawMiniMeters() {
  drawMiniMeter(48, 178, pet.mood, COL_CYAN, 0);
  drawMiniMeter(99, 178, pet.energy, COL_AMBER, 1);
  drawMiniMeter(150, 178, pet.signal, pet.signal < 25 ? COL_RED : COL_GREEN, 2);
}

void drawCornerBracket(int x, int y, int sx, int sy, uint16_t c) {
  frame->drawFastHLine(x, y, 16 * sx, c);
  frame->drawFastVLine(x, y, 16 * sy, c);
}

void drawPetFrame() {
  uint32_t now = millis();
  int glow = 2 + ((now / 180) % 4);
  PetEmotion emotion = currentEmotion();
  uint16_t accent = emotionColor();
  uint16_t glowColor = 0x11A7;
  if (emotion == EMO_HOT || emotion == EMO_SURPRISED) glowColor = COL_ORANGE;
  if (emotion == EMO_COLD) glowColor = COL_CYAN;
  int pulse = emotion == EMO_LISTENING ? ((now / 80) % 5) : ((now / 180) % 4);

  frame->fillRoundRect(31, 43, 178, 134, 31, COL_SHADOW);
  frame->fillRoundRect(35, 46, 170, 128, 29, COL_PANEL_DARK);
  frame->drawRoundRect(35, 46, 170, 128, 29, COL_CYAN_DIM);
  frame->drawRoundRect(39, 50, 162, 120, 26, COL_AMBER_DIM);
  frame->drawRoundRect(44, 55, 152, 110, 23, accent);

  // Dark inner stage keeps the pet readable on camera.
  frame->fillCircle(CX, 112, 73, 0x0003);
  frame->drawCircle(CX, 112, 70 + glow + pulse / 2, glowColor);
  frame->drawCircle(CX, 112, 60, 0x0925);
  frame->drawFastHLine(55, 96 + ((now / 80) % 18), 130, 0x08A4);
  frame->drawFastHLine(58, 72 + ((now / 140) % 66), 124, 0x0841);
  if (emotion == EMO_HOT) {
    frame->drawCircle(CX, 112, 75 + (now / 120) % 5, 0xA280);
  }

  drawCornerBracket(52, 62, 1, 1, COL_CYAN_DIM);
  drawCornerBracket(188, 62, -1, 1, COL_CYAN_DIM);
  drawCornerBracket(52, 158, 1, -1, COL_CYAN_DIM);
  drawCornerBracket(188, 158, -1, -1, COL_CYAN_DIM);
}

void drawPetEyes(int ox, int oy, PetEmotion emotion, bool blink, bool alertFlash) {
  uint16_t eye = emotion == EMO_ALERT ? COL_RED : (emotion == EMO_SLEEPY || emotion == EMO_HOT ? COL_AMBER : COL_GREEN);
  if (emotion == EMO_COLD || emotion == EMO_LISTENING) eye = COL_CYAN;
  if (emotion == EMO_SURPRISED) eye = COL_WHITE;

  if (emotion == EMO_SURPRISED) {
    frame->fillRoundRect(ox + 42, oy + 33, 22, 25, 8, COL_WHITE);
    frame->fillRoundRect(ox + 74, oy + 33, 22, 25, 8, COL_WHITE);
    frame->fillCircle(ox + 53, oy + 47, 5, COL_RED);
    frame->fillCircle(ox + 85, oy + 47, 5, COL_RED);
    frame->fillRect(ox + 51, oy + 39, 3, 3, COL_CYAN);
    frame->fillRect(ox + 83, oy + 39, 3, 3, COL_CYAN);
    return;
  }

  if (emotion == EMO_LISTENING) {
    frame->fillRoundRect(ox + 43, oy + 41, 21, 14, 5, eye);
    frame->fillRoundRect(ox + 76, oy + 36, 23, 20, 5, eye);
    frame->fillRect(ox + 58, oy + 44, 4, 4, COL_BLUE_DARK);
    frame->fillRect(ox + 91, oy + 40, 4, 5, COL_BLUE_DARK);
    frame->drawFastHLine(ox + 43, oy + 36, 20, eye);
    frame->drawLine(ox + 76, oy + 32, ox + 98, oy + 36, eye);
    frame->drawPixel(ox + 99, oy + 37, eye);
    return;
  }

  if (emotion == EMO_HOT) {
    frame->fillRoundRect(ox + 44, oy + 49, 19, 5, 2, eye);
    frame->fillRoundRect(ox + 76, oy + 49, 19, 5, 2, eye);
    frame->drawFastHLine(ox + 43, oy + 45, 21, COL_ORANGE);
    frame->drawFastHLine(ox + 75, oy + 45, 21, COL_ORANGE);
    return;
  }

  if (blink && emotion != EMO_ALERT) {
    frame->drawFastHLine(ox + 45, oy + 48, 16, eye);
    frame->drawFastHLine(ox + 76, oy + 48, 16, eye);
    return;
  }

  if (emotion == EMO_HAPPY) {
    frame->drawFastHLine(ox + 44, oy + 49, 17, eye);
    frame->drawPixel(ox + 43, oy + 48, eye);
    frame->drawPixel(ox + 61, oy + 48, eye);
    frame->drawPixel(ox + 45, oy + 47, eye);
    frame->drawPixel(ox + 59, oy + 47, eye);
    frame->drawFastHLine(ox + 75, oy + 49, 17, eye);
    frame->drawPixel(ox + 74, oy + 48, eye);
    frame->drawPixel(ox + 92, oy + 48, eye);
    frame->drawPixel(ox + 76, oy + 47, eye);
    frame->drawPixel(ox + 90, oy + 47, eye);
    return;
  }

  if (emotion == EMO_HUNGRY) {
    frame->fillRoundRect(ox + 45, oy + 48, 17, 6, 2, eye);
    frame->fillRoundRect(ox + 76, oy + 48, 17, 6, 2, eye);
    frame->drawPixel(ox + 44, oy + 49, eye);
    frame->drawPixel(ox + 94, oy + 49, eye);
    return;
  }

  if (emotion == EMO_SLEEPY) {
    frame->drawFastHLine(ox + 45, oy + 50, 18, eye);
    frame->drawFastHLine(ox + 76, oy + 50, 18, eye);
    frame->drawPixel(ox + 46, oy + 51, eye);
    frame->drawPixel(ox + 93, oy + 51, eye);
    return;
  }

  if (emotion == EMO_ALERT) {
    uint16_t fill = alertFlash ? COL_RED : 0xA800;
    frame->fillTriangle(ox + 44, oy + 39, ox + 63, oy + 43, ox + 46, oy + 53, fill);
    frame->fillTriangle(ox + 93, oy + 39, ox + 74, oy + 43, ox + 91, oy + 53, fill);
    frame->drawFastHLine(ox + 46, oy + 55, 14, COL_RED);
    frame->drawFastHLine(ox + 78, oy + 55, 14, COL_RED);
    return;
  }

  int h = emotion == EMO_ALERT ? 12 : 16;
  frame->fillRoundRect(ox + 45, oy + 38, 17, h, 4, eye);
  frame->fillRoundRect(ox + 76, oy + 38, 17, h, 4, eye);

  if (emotion != EMO_ALERT) {
    frame->fillRect(ox + 49, oy + 41, 3, 3, COL_WHITE);
    frame->fillRect(ox + 80, oy + 41, 3, 3, COL_WHITE);
  }
}

void drawFoodIcon(int x, int y) {
  frame->fillRoundRect(x, y, 12, 9, 3, COL_AMBER);
  frame->drawFastHLine(x + 2, y + 3, 8, COL_BG);
  frame->drawPixel(x + 4, y - 2, COL_GREEN);
  frame->drawPixel(x + 5, y - 3, COL_GREEN);
}

void drawDropIcon(int x, int y, uint16_t c) {
  frame->fillCircle(x, y + 4, 5, c);
  frame->fillTriangle(x - 5, y + 3, x + 5, y + 3, x, y - 8, c);
  frame->drawPixel(x - 2, y + 1, COL_WHITE);
}

void drawSnowIcon(int x, int y, uint16_t c) {
  frame->drawFastHLine(x - 6, y, 13, c);
  frame->drawFastVLine(x, y - 6, 13, c);
  frame->drawLine(x - 5, y - 5, x + 5, y + 5, c);
  frame->drawLine(x - 5, y + 5, x + 5, y - 5, c);
}

void drawListeningWaves(int cx, int cy, uint16_t c) {
  uint32_t now = millis();
  int pulse = (now / 70) % 10;
  int sourceX = cx + 46;

  // Wide arcs originate from the right edge and travel visibly into the ear.
  drawArcDots(sourceX, cy, 22 + pulse, 1, 235, 305, c, 7);
  drawArcDots(sourceX, cy, 36 + pulse, 1, 236, 304, COL_CYAN_DIM, 7);
  drawArcDots(sourceX, cy, 50 + pulse, 1, 238, 302, 0x0558, 7);

  for (int i = 0; i < 4; i++) {
    int x = sourceX - 8 - i * 13 - pulse / 2;
    int y = cy - 16 + i * 9;
    frame->drawLine(x, y, x - 9, y + 3, c);
    frame->drawPixel(x - 12, y + 4, c);
  }

  frame->drawLine(cx + 18, cy - 14, cx + 4, cy - 4, c);
  frame->drawLine(cx + 18, cy + 14, cx + 4, cy + 4, c);
}

void drawHeatShimmer(int x, int y, uint16_t c) {
  uint32_t now = millis();
  int lift = (now / 120) % 8;
  for (int i = 0; i < 3; i++) {
    int sx = x + i * 15;
    int sy = y - lift + (i % 2) * 4;
    frame->drawLine(sx, sy + 10, sx + 4, sy + 5, c);
    frame->drawLine(sx + 4, sy + 5, sx, sy, c);
  }
}

void drawSweatDrops(int x, int y) {
  uint32_t now = millis();
  int fall = (now / 130) % 10;
  drawDropIcon(x, y + fall, COL_CYAN);
  drawDropIcon(x - 17, y + 4 + ((fall + 5) % 10), 0x05DF);
}

void drawBubbleIcon(int x, int y, PetEmotion emotion, uint16_t c) {
  if (emotion == EMO_HAPPY) {
    drawIconHeart(x, y - 2, c);
  } else if (emotion == EMO_HOT) {
    drawDropIcon(x, y - 1, COL_CYAN);
  } else if (emotion == EMO_COLD) {
    drawSnowIcon(x, y - 1, c);
  } else if (emotion == EMO_LISTENING) {
    frame->fillCircle(x - 3, y - 1, 2, c);
    drawArcDots(x - 3, y - 1, 7, 1, 45, 135, c, 25);
  } else if (emotion == EMO_SURPRISED) {
    drawText("?", x, y - 1, c, 1);
  } else if (emotion == EMO_HUNGRY) {
    frame->fillRoundRect(x - 5, y - 5, 10, 8, 3, c);
    frame->drawFastHLine(x - 3, y - 2, 6, COL_BG);
    frame->drawPixel(x + 2, y - 7, COL_GREEN);
  } else if (emotion == EMO_SLEEPY) {
    drawText("Z", x, y - 1, c, 1);
  } else if (emotion == EMO_ALERT) {
    drawText("!", x, y - 1, c, 1);
  } else {
    frame->drawCircle(x, y - 1, 4, c);
    frame->fillCircle(x, y - 1, 1, c);
  }
}

void drawCyberPet() {
  uint32_t now = millis();
  PetEmotion emotion = currentEmotion();

  float wave = sinf(now * 0.006f);
  int bob = roundf(wave * 2.0f);
  if (emotion == EMO_HAPPY) bob = ((now / 130) % 4 < 2) ? -5 : 1;
  if (emotion == EMO_SLEEPY) bob = 3;
  if (emotion == EMO_ALERT) bob = ((now / 100) % 2) ? -2 : 2;
  if (emotion == EMO_HOT) bob = 5 + ((now / 500) % 2);
  if (emotion == EMO_COLD) bob = ((now / 80) % 2) ? 1 : 3;
  if (emotion == EMO_LISTENING) bob = -1 + roundf(sinf(now * 0.012f) * 1.0f);
  if (emotion == EMO_SURPRISED) bob = ((now / 70) % 2) ? -3 : 3;

  int ox = 52;
  if (emotion == EMO_COLD) ox += ((now / 80) % 3) - 1;
  if (emotion == EMO_LISTENING) ox += 8;
  if (emotion == EMO_SURPRISED) ox += ((now / 70) % 2) ? -3 : 3;
  int oy = 73 + bob;
  bool blink = ((now / 1550) % 7) == 0;
  bool alertFlash = ((now / 140) % 2) == 0;
  uint16_t accent = emotionColor();
  uint16_t body = emotion == EMO_ALERT ? COL_RED : COL_AMBER;
  uint16_t bodyDark = emotion == EMO_ALERT ? 0x7800 : 0x7A80;
  if (emotion == EMO_HOT || emotion == EMO_SURPRISED) {
    body = COL_ORANGE;
    bodyDark = 0xA2A0;
  } else if (emotion == EMO_COLD || emotion == EMO_LISTENING) {
    body = COL_CYAN;
    bodyDark = COL_BLUE_DARK;
  }
  int pulse = 2 + ((now / 150) % 4);
  if (emotion == EMO_LISTENING) pulse = 5 + ((now / 55) % 6);
  if (emotion == EMO_HOT) pulse = 3 + ((now / 120) % 5);

  // Breathing glow lives behind the body and keeps the pet alive without flicker.
  frame->drawRoundRect(ox - pulse, oy + 8 - pulse, 136 + pulse * 2, 104 + pulse * 2, 23, 0x0925);
  frame->drawRoundRect(ox + 4 - pulse, oy + 12 - pulse, 128 + pulse * 2, 96 + pulse * 2, 21, accent);
  frame->drawCircle(ox + 68, oy + 58, 62 + pulse, emotion == EMO_HOT ? 0xA280 : 0x0925);
  if (emotion == EMO_LISTENING) {
    // Exaggerated listening pose: shifted shell, oversized ear, and hand-to-ear gesture.
    frame->fillRoundRect(ox + 3, oy + 20, 134, 95, 21, 0x0004);
    frame->fillRoundRect(ox + 7, oy + 15, 119, 88, 19, bodyDark);
    frame->drawLine(ox + 17, oy + 16, ox + 121, oy + 9, accent);
    frame->drawLine(ox + 18, oy + 96, ox + 124, oy + 102, accent);
    frame->drawRoundRect(ox + 14, oy + 19, 108, 78, 16, accent);
  } else {
    frame->fillRoundRect(ox + 1, oy + 18, 134, 95, 21, 0x0004);
    frame->fillRoundRect(ox + 9, oy + 10, 118, 91, 19, bodyDark);
    frame->drawRoundRect(ox + 9, oy + 10, 118, 91, 19, 0x3188);
    frame->drawRoundRect(ox + 14, oy + 15, 108, 81, 16, accent);
  }

  // Animated arms/side panels.
  int shake = (emotion == EMO_ALERT || emotion == EMO_SURPRISED) ? (((now / 80) % 2) ? -3 : 3) : 0;
  if (emotion == EMO_COLD) shake = ((now / 80) % 2) ? -2 : 2;
  int leftHandY = oy + 42 + roundf(wave * 2.0f);
  int rightHandY = oy + 42 - roundf(wave * 2.0f);
  if (emotion == EMO_HAPPY) {
    leftHandY = oy + 31 + (((now / 160) % 2) ? -3 : 2);
    rightHandY = oy + 31 + (((now / 160) % 2) ? 2 : -3);
  } else if (emotion == EMO_HUNGRY) {
    leftHandY = oy + 58;
    rightHandY = oy + 58;
  } else if (emotion == EMO_SLEEPY) {
    leftHandY = oy + 51;
    rightHandY = oy + 51;
  } else if (emotion == EMO_HOT) {
    leftHandY = oy + 56;
    rightHandY = oy + 56;
  } else if (emotion == EMO_LISTENING) {
    leftHandY = oy + 55;
    rightHandY = oy + 34 + roundf(sinf(now * 0.018f) * 2.0f);
  } else if (emotion == EMO_SURPRISED) {
    leftHandY = oy + 32;
    rightHandY = oy + 32;
  }

  frame->drawLine(ox + 20, oy + 52, ox - 3 + shake, leftHandY, accent);
  frame->drawLine(ox + 116, oy + 52, ox + 139 - shake, rightHandY, accent);
  frame->fillRoundRect(ox - 12 + shake, leftHandY - 5, 20, 14, 4, COL_CYAN);
  frame->fillRoundRect(ox + 129 - shake, rightHandY - 5, 20, 14, 4, COL_CYAN);
  if (emotion == EMO_LISTENING) {
    frame->drawLine(ox + 116, oy + 50, ox + 132, oy + 38, COL_CYAN);
    frame->drawLine(ox + 132, oy + 38, ox + 139, oy + 45, COL_CYAN);
    frame->fillCircle(ox + 143, oy + 45, 7, COL_CYAN);
    frame->fillCircle(ox + 145, oy + 43, 3, COL_WHITE);
  }

  if (emotion == EMO_LISTENING) {
    frame->fillRoundRect(ox + 101, oy + 18, 35, 51, 10, COL_CYAN_DIM);
    frame->fillRoundRect(ox + 106, oy + 22, 30, 44, 9, 0x05BF);
    frame->drawRoundRect(ox + 102, oy + 19, 33, 49, 10, COL_CYAN);
    frame->drawRoundRect(ox + 107, oy + 25, 22, 37, 8, COL_CYAN);
    frame->fillCircle(ox + 119, oy + 44, 8, COL_BLUE_DARK);
    frame->drawCircle(ox + 119, oy + 44, 12 + ((now / 90) % 4), COL_CYAN);
    frame->drawFastVLine(ox + 134, oy + 29, 28, COL_CYAN);
  } else {
    frame->fillRoundRect(ox + 112, oy + 31, 15, 25, 5, COL_CYAN_DIM);
    frame->fillRoundRect(ox + 10, oy + 31, 15, 25, 5, COL_CYAN_DIM);
  }
  int faceX = emotion == EMO_LISTENING ? ox + 20 : ox + 25;
  int faceY = emotion == EMO_LISTENING ? oy + 30 : oy + 25;
  frame->fillRoundRect(faceX, faceY, 86, 48, 12, body);
  frame->fillRoundRect(faceX + 8, faceY + 7, 70, 31, 8, COL_BLUE_DARK);
  frame->drawRoundRect(faceX + 8, faceY + 7, 70, 31, 8, COL_CYAN);
  frame->drawFastHLine(faceX + 13, faceY + 11, 60, 0x05BF);

  drawPetEyes(ox, oy, emotion, blink, alertFlash);

  if (emotion == EMO_HAPPY) {
    frame->drawFastHLine(ox + 52, oy + 72, 31, COL_GREEN);
    frame->drawPixel(ox + 51, oy + 71, COL_GREEN);
    frame->drawPixel(ox + 83, oy + 71, COL_GREEN);
  } else if (emotion == EMO_HUNGRY) {
    frame->drawFastHLine(ox + 56, oy + 75, 23, COL_AMBER);
    frame->drawPixel(ox + 55, oy + 76, COL_AMBER);
    frame->drawPixel(ox + 79, oy + 76, COL_AMBER);
    drawFoodIcon(ox + 111, oy + 64);
  } else if (emotion == EMO_ALERT) {
    frame->drawFastHLine(ox + 51, oy + 74, 34, COL_RED);
  } else if (emotion == EMO_HOT) {
    frame->drawFastHLine(ox + 51, oy + 75, 34, COL_AMBER);
  } else if (emotion == EMO_SLEEPY) {
    frame->drawFastHLine(ox + 55, oy + 75, 26, COL_AMBER);
  } else if (emotion == EMO_IDLE) {
    frame->drawFastHLine(ox + 55, oy + 74, 26, COL_CYAN);
    frame->drawPixel(ox + 54, oy + 73, COL_CYAN);
    frame->drawPixel(ox + 81, oy + 73, COL_CYAN);
  } else {
    frame->drawFastHLine(ox + 57, oy + 74, 24, COL_CYAN);
  }

  // Antenna pulse.
  float antSpeed = emotion == EMO_LISTENING ? 0.025f : 0.009f;
  int antShift = roundf(sinf(now * antSpeed) * (emotion == EMO_LISTENING ? 5.0f : 3.0f));
  frame->fillRoundRect(ox + 52, oy + 1, 33, 9, 4, accent);
  frame->drawLine(ox + 68, oy + 1, ox + 68 + antShift, oy - 13, accent);
  frame->fillCircle(ox + 68 + antShift, oy - 17, 5, COL_AMBER);
  frame->drawCircle(ox + 68 + antShift, oy - 17, 7 + pulse, accent);
  frame->drawCircle(ox + 68 + antShift, oy - 17, 10 + (pulse / 2), 0x0925);

  frame->fillRect(ox + 41, oy + 101, 15, 13, accent);
  frame->fillRect(ox + 82, oy + 101, 15, 13, accent);
  frame->fillRoundRect(ox + 28, oy + 113, 37, 9, 4, COL_AMBER);
  frame->fillRoundRect(ox + 74, oy + 113, 37, 9, 4, COL_AMBER);

  frame->fillCircle(ox + 24, oy + 25, 3, COL_WHITE);
  frame->drawPixel(ox + 111, oy + 25, COL_WHITE);
  frame->drawPixel(ox + 115, oy + 29, COL_WHITE);

  if (emotion == EMO_SLEEPY) {
    drawText("z", ox + 118, oy + 28, COL_CYAN, 1);
    drawText("Z", ox + 130, oy + 15, COL_CYAN, 2);
  }

  if (emotion == EMO_ALERT) {
    frame->fillTriangle(ox + 55, oy - 4, ox + 82, oy - 4, ox + 68, oy - 28, COL_RED);
    drawText("!", ox + 68, oy - 14, COL_WHITE, 1);
  }

  if (emotion == EMO_HOT) {
    drawSweatDrops(ox + 115, oy + 33);
    drawHeatShimmer(ox + 48, oy + 8, COL_ORANGE);
    frame->drawCircle(ox + 68, oy + 56, 59 + pulse, COL_ORANGE);
  } else if (emotion == EMO_COLD) {
    drawSnowIcon(ox + 118, oy + 34, COL_CYAN);
    frame->drawLine(ox - 16, oy + 30, ox - 11, oy + 35, COL_CYAN);
    frame->drawLine(ox + 151, oy + 31, ox + 146, oy + 36, COL_CYAN);
  } else if (emotion == EMO_LISTENING) {
    drawListeningWaves(ox + 137, oy + 43, COL_CYAN);
  } else if (emotion == EMO_SURPRISED) {
    frame->drawRoundRect(ox + 20, oy + 19, 96, 56, 13, alertFlash ? COL_RED : COL_ORANGE);
    frame->fillTriangle(ox + 116, oy + 10, ox + 128, oy + 17, ox + 118, oy + 25, COL_ORANGE);
  }
}

void drawScaledCyberPet() {
  Arduino_GFX *normalFrame = frame;
  frame = &petFrame;
  drawCyberPet();
  frame = normalFrame;
}

void drawSpeechBubble() {
  uint32_t now = millis();
  PetEmotion emotion = currentEmotion();
  uint16_t accent = emotionColor();
  bool reactive = emotion == EMO_SURPRISED || emotion == EMO_LISTENING || emotion == EMO_HOT ||
                  emotion == EMO_COLD;
  bool visible = reactive || ((now / 2600) % 3) != 2;
  if (!visible) return;

  int rise = ((now / 140) % 5 == 0) ? -1 : 0;
  int pulse = reactive ? ((now / 180) % 3) : 0;
  uint16_t shell = ((now / 180) % 2 == 0) ? accent : COL_AMBER_DIM;
  frame->fillRoundRect(58 - pulse, 34 + rise - pulse, 124 + pulse * 2, 24 + pulse * 2, 9, COL_SHADOW);
  frame->fillRoundRect(61, 33 + rise, 118, 24, 9, COL_PANEL_DARK);
  frame->drawRoundRect(61, 33 + rise, 118, 24, 9, shell);
  frame->fillTriangle(112, 57 + rise, 120, 64 + rise, 128, 57 + rise, COL_PANEL_DARK);
  frame->drawLine(112, 57 + rise, 120, 64 + rise, accent);
  frame->drawLine(120, 64 + rise, 128, 57 + rise, accent);
  drawBubbleIcon(80, 46 + rise, emotion, accent);
  drawText(speechText(), 129, 45 + rise, COL_WHITE, 1);
}

void drawVerticalGauge(int x, int y, int w, int h, int value, uint16_t c) {
  int fillH = map(constrain(value, 0, 100), 0, 100, 0, h - 8);
  frame->fillRoundRect(x, y, w, h, 7, COL_SHADOW);
  frame->fillRoundRect(x + 2, y + 2, w - 4, h - 4, 6, COL_PANEL_DARK);
  frame->drawRoundRect(x + 2, y + 2, w - 4, h - 4, 6, c);
  frame->fillRoundRect(x + 5, y + h - 5 - fillH, w - 10, fillH, 3, c);

  for (int i = 1; i < 4; i++) {
    int ty = y + h - 6 - ((h - 10) * i / 4);
    frame->drawFastHLine(x + 6, ty, w - 12, 0x10A2);
  }
}

void drawSensorWidgets() {
  uint16_t tempColor = COL_GREEN;
  int tempLevel = 0;
  char tempValue[8];

  if (sensors.envOnline && !isnan(sensors.temperatureC)) {
    tempLevel = map(constrain((int)roundf(sensors.temperatureC), 15, 40), 15, 40, 0, 100);
    snprintf(tempValue, sizeof(tempValue), "%.0fC", sensors.temperatureC);
    if (sensors.temperatureC > 30.0f) tempColor = COL_ORANGE;
    if (sensors.temperatureC < 18.0f) tempColor = COL_CYAN;
  } else {
    snprintf(tempValue, sizeof(tempValue), "--");
    tempColor = COL_DIM;
  }

  int micLevel = sensors.micOnline && sensors.micReadOk ? roundf(sensors.soundLevel) : 0;
  uint16_t micColor = sensors.micOnline && sensors.micReadOk ? COL_CYAN : COL_DIM;
  if (currentEmotion() == EMO_LISTENING || currentEmotion() == EMO_SURPRISED) {
    micLevel = constrain(max(micLevel, 35) + (int)((millis() / 55) % 24), 0, 100);
    micColor = currentEmotion() == EMO_SURPRISED ? COL_ORANGE : COL_CYAN;
  }

  constexpr int gaugeY = 86;
  constexpr int gaugeW = 15;
  constexpr int gaugeH = 66;
  constexpr int tempGaugeX = 12;
  constexpr int micGaugeX = 213;
  constexpr int labelY = gaugeY - 8;
  constexpr int valueY = gaugeY + gaugeH + 9;

  drawVerticalGauge(tempGaugeX, gaugeY, gaugeW, gaugeH, tempLevel, tempColor);
  if (currentEmotion() == EMO_HOT) {
    frame->drawRoundRect(tempGaugeX - 3, gaugeY - 3, gaugeW + 6, gaugeH + 6, 8, ((millis() / 160) % 2) ? COL_ORANGE : COL_RED);
  }
  drawText("TEMP", tempGaugeX + gaugeW / 2, labelY, tempColor, 1);
  drawText(tempValue, tempGaugeX + gaugeW / 2, valueY, COL_WHITE, 1);

  drawVerticalGauge(micGaugeX, gaugeY, gaugeW, gaugeH, micLevel, micColor);
  if (currentEmotion() == EMO_LISTENING) {
    frame->drawRoundRect(micGaugeX - 3, gaugeY - 3, gaugeW + 6, gaugeH + 6, 8, ((millis() / 120) % 2) ? COL_CYAN : COL_CYAN_DIM);
    int sparkY = gaugeY + 5 + ((millis() / 45) % (gaugeH - 14));
    frame->drawFastHLine(micGaugeX + 3, sparkY, gaugeW - 7, COL_WHITE);
    frame->drawPixel(micGaugeX + gaugeW / 2, sparkY - 2, COL_CYAN);
    frame->drawPixel(micGaugeX + gaugeW / 2, sparkY + 2, COL_CYAN);
  }
  drawText("MIC", micGaugeX + gaugeW / 2, labelY, micColor, 1);
  char micValue[5];
  snprintf(micValue, sizeof(micValue), "%d", micLevel);
  drawText(micValue, micGaugeX + gaugeW / 2, valueY, COL_WHITE, 1);
}

void drawDigitalTime() {
  time_t now = currentEpoch();
  struct tm local;
  localtime_r(&now, &local);

  char timeBuf[10];
  char dateBuf[16];
  snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", local.tm_hour, local.tm_min, local.tm_sec);
  snprintf(dateBuf, sizeof(dateBuf), "%04d-%02d-%02d", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);

  frame->fillRoundRect(47, 194, 146, 34, 11, COL_SHADOW);
  frame->fillRoundRect(51, 196, 138, 31, 10, COL_PANEL_DARK);
  frame->drawRoundRect(51, 196, 138, 31, 10, 0x2966);
  frame->drawFastHLine(69, 198, 102, 0x08A4);
  // Double draw gives the time a bolder smartwatch look without adding fonts.
  drawText(timeBuf, CX, 207, COL_WHITE, 2);
  drawText(timeBuf, CX + 1, 207, COL_WHITE, 2);
  drawText(dateBuf, CX, 222, COL_DIM, 1);
}

void drawBootFrame(int progress, const char *label) {
  frame->fillScreen(COL_BG);
  drawScanlines(millis());
  drawOuterWatchRing();

  frame->fillRoundRect(53, 76, 134, 76, 18, COL_PANEL_DARK);
  frame->drawRoundRect(53, 76, 134, 76, 18, COL_AMBER);
  drawText("CYBERPET OS", CX, 104, COL_AMBER, 2);
  drawText(label, CX, 132, COL_GREEN, 1);

  frame->drawRoundRect(64, 166, 112, 9, 3, COL_DIM);
  frame->fillRoundRect(67, 169, map(progress, 0, 100, 0, 106), 3, 2, COL_AMBER);
  frame->flush();
}

void drawStartupAnimation() {
  logLine("boot animation started");
  drawBootFrame(8, "CYBERPET OS");
  delay(180);
  drawBootFrame(25, "CHECKING SENSORS");
  delay(120);
  setupSensors();
  drawBootFrame(55, sensors.envOnline ? "TEMP ONLINE" : "TEMP --");
  delay(220);
  drawBootFrame(76, sensors.micOnline ? "MIC ONLINE" : "MIC --");
  delay(220);

  for (int i = 0; i < 5; i++) {
    drawBootFrame(100, i % 2 ? "PET SENSES READY" : "PET CORE ONLINE");
    delay(90);
  }
}

void setupTime() {
  setenv("TZ", CLOCK_TZ, 1);
  tzset();

  clockState.baseEpoch = compileTimeEpoch();
  clockState.baseMillis = millis();
  syncLabel = "LOCAL";
  logLine("fallback compile time used");

  if (!wifiCredentialsPresent()) {
    return;
  }

  logLine("WiFi connecting");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 12000) {
    delay(250);
    Serial.print(".");
    Serial.flush();
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {
    logLine("WiFi connection failed, using compile time");
    WiFi.disconnect(true);
    return;
  }

  configTzTime(CLOCK_TZ, "pool.ntp.org", "time.nist.gov", "time.google.com");
  struct tm ntpTime = {};
  if (getLocalTime(&ntpTime, 12000)) {
    time_t now;
    time(&now);
    clockState.baseEpoch = now;
    clockState.baseMillis = millis();
    clockState.ntpSynced = true;
    syncLabel = "NTP";
    logLine("NTP synced");
  } else {
    logLine("NTP sync failed, using compile time");
  }
}

void selectPetState(PetState state) {
  if (pet.state == state) {
    return;
  }

  pet.state = state;
  pet.lastStateChange = millis();

  Serial.print("selected pet state: ");
  Serial.println(petStateName(state));
}

void updatePet() {
  uint32_t now = millis();

  if (now - pet.lastMoodTick > 1200) {
    pet.lastMoodTick = now;
    pet.energy = constrain(pet.energy - random(0, 2), 0, 100);
    pet.signal = constrain(pet.signal + random(-7, 8), 0, 100);

    int moodDrift = 0;
    if (pet.energy < 28) moodDrift -= 2;
    if (pet.signal < 25) moodDrift -= 1;
    if (pet.energy > 55 && pet.signal > 45) moodDrift += random(0, 2);
    pet.mood = constrain(pet.mood + moodDrift + random(-1, 2), 0, 100);

    if (pet.energy < 10) {
      pet.energy = 85;
      pet.mood = constrain(pet.mood + 12, 0, 100);
    }
  }

  PetState desired = pet.state;
  bool reactive = false;

  if (now < sensors.surpriseUntil) {
    desired = PET_SURPRISED;
    reactive = true;
  } else if (sensors.micOnline && sensors.micReadOk && sensors.soundLevel > 28.0f) {
    desired = PET_LISTENING;
    reactive = true;
  } else if (sensors.envOnline && !isnan(sensors.temperatureC) && sensors.temperatureC > 30.0f) {
    desired = PET_HOT;
    reactive = true;
  } else if (sensors.envOnline && !isnan(sensors.temperatureC) && sensors.temperatureC < 18.0f) {
    desired = PET_COLD;
    reactive = true;
  }

  if (!reactive) {
    bool leavingReactive = pet.state == PET_SURPRISED || pet.state == PET_LISTENING || pet.state == PET_HOT ||
                           pet.state == PET_COLD;
    if (leavingReactive || now - pet.lastStateChange > 7000) {
      if (pet.signal < 18) {
        desired = PET_ALERT;
      } else if (pet.energy < 35) {
        desired = PET_SLEEPY;
      } else if (pet.mood > 62) {
        desired = PET_HAPPY;
      } else {
        desired = PET_IDLE;
      }
    }
  }

  if (desired != pet.state) {
    selectPetState(desired);
  }
}

void drawWatchFace() {
  drawBackground();
  drawOuterWatchRing();
  drawPetFrame();
  drawScaledCyberPet();
  drawSpeechBubble();
  drawStatusBar();
  drawSensorWidgets();
  drawDigitalTime();
  frame->flush();
}

void setup() {
  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(STATUS_LED, LOW);

  Serial.begin(115200);
  uint32_t serialStart = millis();
  while (!Serial && millis() - serialStart < 2500) {
    delay(10);
  }
  delay(100);
  logLine("");
  logLine("cyberpet boot");

  randomSeed(esp_random());

  setupDisplay();
  drawStartupAnimation();
  setupTime();
  selectPetState(PET_IDLE);
}

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < TARGET_FRAME_MS) {
    delay(1);
    return;
  }

  lastFrame = now;
  updateSensors();
  updatePet();
  drawWatchFace();
  digitalWrite(STATUS_LED, ((now / 500) % 2) ? HIGH : LOW);
}
