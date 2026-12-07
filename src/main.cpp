#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

constexpr uint8_t TFT_CLK = 13;
constexpr uint8_t TFT_MISO = 12;
constexpr uint8_t TFT_MOSI = 11;
constexpr uint8_t TFT_DC = 9;
constexpr uint8_t TFT_CS = 10;
constexpr uint8_t TFT_RST = 8;
constexpr uint8_t THROTTLE_IN = A0;
constexpr uint8_t TACH_IN = 2;

// H24V40A TC output with the 4-pole 60LH350A: 100 Hz = 1,000 motor rpm.
constexpr uint8_t TACH_PULSES_PER_MOTOR_REV = 6;
constexpr float WHEEL_RADIUS_M = 0.24f;
constexpr float WHEEL_CIRCUMFERENCE_M = 2.0f * PI * WHEEL_RADIUS_M;
// Example reduction from the vehicle model. Set this to the installed ratio.
constexpr float MOTOR_REVS_PER_WHEEL_REV = 20.0f;
constexpr uint32_t SPEED_UPDATE_US = 250000UL;
static_assert(MOTOR_REVS_PER_WHEEL_REV > 0 && WHEEL_RADIUS_M > 0,
              "Wheel radius and reduction must be positive.");

// Defaults for a 5 V Nano or Uno R3 with the 10-bit ADC.
// If needed, replace these with the idle and full-throttle counts from Serial.
constexpr int THROTTLE_IDLE_ADC = 0;
constexpr int THROTTLE_FULL_ADC = 1023;
constexpr int THROTTLE_ADC_SPAN = THROTTLE_FULL_ADC - THROTTLE_IDLE_ADC;
static_assert(THROTTLE_ADC_SPAN > 0, "Full throttle must read higher than idle.");

constexpr int16_t BAR_X = 12;
constexpr int16_t BAR_Y = 162;
constexpr int16_t BAR_WIDTH = 296;
constexpr int16_t BAR_HEIGHT = 18;

Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_MOSI, TFT_CLK, TFT_RST, TFT_MISO);

volatile uint32_t tachPulseCount = 0;
uint32_t lastSpeedSampleUs = 0;

void countTachPulse() {
  ++tachPulseCount;
}

void drawDashboard() {
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(10, 10);
  tft.print(F("SUPERMILEAGE"));
  tft.drawFastHLine(10, 35, 300, ILI9341_CYAN);

  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(10, 45);
  tft.print(F("WHEEL SPEED"));
  tft.setCursor(235, 100);
  tft.print(F("km/hr"));

  tft.setCursor(10, 135);
  tft.print(F("THROTTLE:"));
  tft.drawRect(BAR_X - 2, BAR_Y - 2, BAR_WIDTH + 4, BAR_HEIGHT + 4,
               ILI9341_WHITE);

  tft.setTextColor(ILI9341_GREEN);
  tft.setCursor(10, 195);
  tft.print(F("GPS: DEMO"));
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(1);
  tft.setCursor(10, 220);
  tft.print(F("49.2606, -123.2460"));
}

void drawWheelSpeed(float speedKmh) {
  // The readout has space for three digits and one decimal place.
  constexpr uint16_t OUT_OF_RANGE = 10000;
  static uint16_t previousTenths = UINT16_MAX;
  const float roundedTenths = speedKmh * 10.0f + 0.5f;
  const uint16_t tenths = roundedTenths < OUT_OF_RANGE
      ? static_cast<uint16_t>(roundedTenths) : OUT_OF_RANGE;
  if (tenths == previousTenths) {
    return;
  }
  previousTenths = tenths;

  tft.setTextSize(7);
  tft.setTextColor(ILI9341_WHITE, ILI9341_BLACK);
  tft.setCursor(10, 70);
  if (tenths == OUT_OF_RANGE) {
    tft.print(F("---.-"));
    return;
  }
  if (tenths < 100) {
    tft.print(F("  "));
  } else if (tenths < 1000) {
    tft.print(' ');
  }
  tft.print(tenths / 10);
  tft.print('.');
  tft.print(tenths % 10);
}

void updateWheelSpeed() {
  if (micros() - lastSpeedSampleUs < SPEED_UPDATE_US) {
    return;
  }

  // Snapshot the counter and time together on the Nano's 8-bit MCU.
  noInterrupts();
  const uint32_t sampleUs = micros();
  const uint32_t pulses = tachPulseCount;
  tachPulseCount = 0;
  interrupts();

  const uint32_t elapsedUs = sampleUs - lastSpeedSampleUs;
  lastSpeedSampleUs = sampleUs;
  const float tachHz = pulses * 1000000.0f / elapsedUs;
  const float motorRpm = tachHz * 60.0f / TACH_PULSES_PER_MOTOR_REV;
  const float wheelRpm = motorRpm / MOTOR_REVS_PER_WHEEL_REV;
  const float speedKmh = wheelRpm * WHEEL_CIRCUMFERENCE_M * 0.06f;

  drawWheelSpeed(speedKmh);
  Serial.print(F("TC="));
  Serial.print(tachHz, 1);
  Serial.print(F(" Hz  Motor RPM="));
  Serial.print(motorRpm, 0);
  Serial.print(F("  Speed="));
  Serial.print(speedKmh, 1);
  Serial.println(F(" km/hr"));
}

void drawThrottle(int percent) {
  static int16_t previousWidth = 0;
  const int16_t width = BAR_WIDTH * percent / 100;

  if (width > previousWidth) {
    tft.fillRect(BAR_X + previousWidth, BAR_Y, width - previousWidth,
                 BAR_HEIGHT, ILI9341_GREEN);
  } else if (width < previousWidth) {
    tft.fillRect(BAR_X + width, BAR_Y, previousWidth - width,
                 BAR_HEIGHT, ILI9341_BLACK);
  }
  previousWidth = width;

  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE, ILI9341_BLACK);
  tft.setCursor(150, 135);
  tft.print(percent);
  tft.print(F("%  "));  // Clear trailing characters when the value gets shorter.
}

void setup() {
  Serial.begin(9600);
  Serial.println(F("ILI9341 Test!"));
  pinMode(THROTTLE_IN, INPUT);
  // Connect a logic-compatible TC signal here, referenced to controller P-.
  pinMode(TACH_IN, INPUT);

  tft.begin();
  tft.setRotation(1);
  tft.fillScreen(ILI9341_BLACK);
  drawDashboard();
  drawWheelSpeed(0.0f);

  Serial.print(F("Display Power Mode: 0x"));
  Serial.println(tft.readcommand8(ILI9341_RDMODE), HEX);
  Serial.print(F("MADCTL Mode: 0x"));
  Serial.println(tft.readcommand8(ILI9341_RDMADCTL), HEX);
  Serial.print(F("Pixel Format: 0x"));
  Serial.println(tft.readcommand8(ILI9341_RDPIXFMT), HEX);
  Serial.print(F("Image Format: 0x"));
  Serial.println(tft.readcommand8(ILI9341_RDIMGFMT), HEX);
  Serial.print(F("Self Diagnostic: 0x"));
  Serial.println(tft.readcommand8(ILI9341_RDSELFDIAG), HEX);

  lastSpeedSampleUs = micros();
  attachInterrupt(digitalPinToInterrupt(TACH_IN), countTachPulse, RISING);
}

void loop() {
  updateWheelSpeed();

  static int previousPercent = -1;
  const int raw = analogRead(THROTTLE_IN);
  const int limited = constrain(raw, THROTTLE_IDLE_ADC, THROTTLE_FULL_ADC);
  const int percent = ((limited - THROTTLE_IDLE_ADC) * 100L +
                       THROTTLE_ADC_SPAN / 2) / THROTTLE_ADC_SPAN;

  Serial.print(F("ADC="));
  Serial.print(raw);
  Serial.print(F("  Throttle="));
  Serial.print(percent);
  Serial.println('%');

  if (percent != previousPercent) {
    drawThrottle(percent);
    previousPercent = percent;
  }

  delay(50);
}
