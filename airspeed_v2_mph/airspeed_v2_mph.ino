// Step 4: airspeed in miles per hour on the 0.96" OLED (NFP1315 / SSD1306, 128x64, I2C)
//
// The OLED shares the same two I2C wires as the sensor:
//   OLED GND -> GND        OLED VCC -> 3V3  (not VIN)
//   OLED SCL -> D22        OLED SDA -> D21
// Sensor wiring is unchanged: 5V->VIN, GND->GND, SDA->D21, SCL->D22.
//
// Libraries (Arduino IDE: Sketch > Include Library > Manage Libraries):
//   "Adafruit SSD1306" (say yes to installing Adafruit GFX too)
//
// BOOT button: re-zero the sensor and reset the max speed.

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------- Settings ----------
const float AIR_DENSITY = 1.20f;   // kg/m^3
const float DEADBAND_PA = 3.0f;    // below this, speed shows 0
const float SMOOTHING   = 0.3f;    // 0..1, smaller = smoother
const uint32_t UPDATE_MS = 200;    // screen/serial update interval
const bool  USE_MPH     = true;    // true = miles per hour, false = km/h
// ------------------------------

const uint8_t SENSOR_ADDR = 0x28;
const uint8_t OLED_ADDR   = 0x3C;  // try 0x3D if the screen stays blank
const float PSI_TO_PA     = 6894.757f;
const int   BOOT_BUTTON   = 0;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool haveDisplay = false;

float zeroOffsetPa = 0, smoothPa = 0, sumPa = 0, maxSpd = 0, lastTempC = 0;
int sumCount = 0;
uint32_t badReads = 0;   // count of rejected reads, shown on Serial
uint32_t lastUpdate = 0, lastSample = 0;

bool readSensor(float &pa, float &tempC) {
  if (Wire.requestFrom(SENSOR_ADDR, (uint8_t)4) != 4) { badReads++; return false; }
  uint8_t b0 = Wire.read(), b1 = Wire.read(), b2 = Wire.read(), b3 = Wire.read();
  if ((b0 >> 6) != 0) return false;
  uint16_t rawP = ((uint16_t)(b0 & 0x3F) << 8) | b1;
  uint16_t rawT = ((uint16_t)b2 << 3) | (b3 >> 5);
  // Reject garbage from a glitched read: the sensor's valid output is
  // 10%..90% of full scale, and the temperature must be sensible.
  if (rawP < 1500 || rawP > 14900) { badReads++; return false; }
  float t = (float)rawT * 200.0f / 2047.0f - 50.0f;
  if (t < -20.0f || t > 85.0f) { badReads++; return false; }
  float psi = ((float)rawP - 1638.3f) * 2.0f / 13106.4f - 1.0f;
  pa = psi * PSI_TO_PA;
  tempC = t;
  return true;
}

void showMessage(const char *line1, const char *line2) {
  if (!haveDisplay) return;
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 20); display.print(line1);
  display.setCursor(0, 36); display.print(line2);
  display.display();
}

void calibrateZero() {
  Serial.println("Zeroing... keep the pitot tube out of any wind.");
  showMessage("Zeroing...", "Keep pitot still");
  float sum = 0; int n = 0;
  uint32_t start = millis();
  while (millis() - start < 2000) {
    float pa, t;
    if (readSensor(pa, t)) { sum += pa; n++; }
    delay(5);
  }
  if (n > 0) zeroOffsetPa = sum / n;
  smoothPa = 0;
  maxSpd = 0;
  Serial.printf("Zero offset %.2f Pa from %d readings\n", zeroOffsetPa, n);
}

void drawScreen(float spd, float pa) {
  if (!haveDisplay) return;
  display.clearDisplay();

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("AIRSPEED");
  display.setCursor(98, 0);
  display.print(USE_MPH ? " mph" : "km/h");

  // Big speed number, right-aligned
  char buf[8];
  snprintf(buf, sizeof(buf), "%.1f", spd);
  display.setTextSize(3);              // 18x24 pixels per character
  int16_t x = 128 - (int16_t)strlen(buf) * 18;
  display.setCursor(x < 0 ? 0 : x, 16);
  display.print(buf);

  display.setTextSize(1);
  display.setCursor(0, 56);
  display.printf("max %.1f", maxSpd);
  display.setCursor(74, 56);
  display.printf("%5.0f Pa", pa);

  display.display();
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  Wire.begin(21, 22);
  Wire.setClock(100000);   // slower bus = more reliable over long/twisted wires

  haveDisplay = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  if (!haveDisplay) Serial.println("OLED not found at 0x3C. Continuing with Serial only.");
  else {
    display.setTextColor(SSD1306_WHITE);
    display.cp437(true);
  }

  Wire.beginTransmission(SENSOR_ADDR);
  if (Wire.endTransmission() != 0) {
    Serial.println("Sensor not found at 0x28. Check wiring, then press EN.");
    showMessage("Sensor not found", "Check wiring");
    while (true) delay(1000);
  }
  calibrateZero();
}

void loop() {
  if (digitalRead(BOOT_BUTTON) == LOW) {
    delay(50);
    while (digitalRead(BOOT_BUTTON) == LOW) delay(10);
    calibrateZero();
  }

  if (millis() - lastSample >= 10) {
    lastSample = millis();
    float pa, t;
    if (readSensor(pa, t)) { sumPa += pa - zeroOffsetPa; sumCount++; lastTempC = t; }
  }

  if (millis() - lastUpdate >= UPDATE_MS) {
    lastUpdate = millis();
    if (sumCount > 0) {
      smoothPa += SMOOTHING * (sumPa / sumCount - smoothPa);
      sumPa = 0; sumCount = 0;
    }
    float ms = 0;   // metres per second
    if (smoothPa > DEADBAND_PA) ms = sqrtf(2.0f * smoothPa / AIR_DENSITY);
    float spd = USE_MPH ? ms * 2.23694f : ms * 3.6f;
    if (spd > maxSpd) maxSpd = spd;

    drawScreen(spd, smoothPa);
    const char *unit = USE_MPH ? "mph" : "km/h";
    Serial.printf("dP=%7.2f Pa  speed=%6.1f %s  max=%6.1f %s  bad reads=%u\n",
                  smoothPa, spd, unit, maxSpd, unit, badReads);
  }
}
