#include <Arduino.h>
#include <Wire.h>
#include "MAX30105.h"
#include "heartRate.h"

#include <deque>
#include <algorithm>
#include <vector>
#include <math.h>

#include "Adafruit_SHT4x.h"

MAX30105 sensor;
Adafruit_SHT4x sht4 = Adafruit_SHT4x();

#define I2C_SDA 8
#define I2C_SCL 9

const size_t BPM_HISTORY = 9;

const uint32_t IBI_MIN_MS = 300;
const uint32_t IBI_MAX_MS = 2000;

uint32_t lastBeatTime = 0;
std::deque<float> bpmHistory;

void pushBPM(float bpm) {
  if (bpm <= 0 || isnan(bpm) || isinf(bpm)) return;
  bpmHistory.push_back(bpm);
  if (bpmHistory.size() > BPM_HISTORY) bpmHistory.pop_front();
}

float medianBPM() {
  if (bpmHistory.empty()) return -1.0f;
  std::vector<float> tmp(bpmHistory.begin(), bpmHistory.end());
  std::sort(tmp.begin(), tmp.end());
  return tmp[tmp.size() / 2];
}

float stddevBPM() {
  if (bpmHistory.size() < 2) return 0.0f;
  float mean = 0;
  for (float v : bpmHistory) mean += v;
  mean /= bpmHistory.size();
  float var = 0;
  for (float v : bpmHistory) var += (v - mean) * (v - mean);
  var /= (bpmHistory.size() - 1);
  return sqrt(var);
}

void setupSensor() {
  sensor.setup();
  sensor.setLEDMode(2);
  sensor.setPulseAmplitudeRed(0xFF);
  sensor.setPulseAmplitudeIR(0xFF);
  sensor.setPulseWidth(411);
  sensor.setSampleRate(100);
}

void setup() {
  Serial.begin(115200);
  delay(300);

  Serial.println("Starting I2C...");
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);

  Serial.println("Searching for MAX30102...");
  if (!sensor.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println("ERROR: MAX30102 not found!");
    while (1) delay(1000);
  }
  Serial.println("MAX30102 OK.");

  setupSensor();

  Serial.println("Starting SHT41...");
  if (!sht4.begin()) {
    Serial.println("ERROR: SHT41 not found!");
  } else {
    Serial.println("SHT41 OK.");
  }

  Serial.println("System ready. Place finger on sensor.");
}

void loop() {
  long irValue = sensor.getIR();
  
  sensors_event_t humidity, temp;
  sht4.getEvent(&humidity, &temp);

  bool beatDetected = checkForBeat(irValue);
  uint32_t now = millis();
  float rawBPM = -1.0f;

  if (beatDetected) {
    if (lastBeatTime == 0) lastBeatTime = now;
    else {
      uint32_t ibi = now - lastBeatTime;
      lastBeatTime = now;

      if (ibi >= IBI_MIN_MS && ibi <= IBI_MAX_MS) {
        rawBPM = 60000.0f / float(ibi);
        pushBPM(rawBPM);
      }
    }
  }

  float med = medianBPM();
  float sdev = stddevBPM();

  Serial.print("IR:"); Serial.print(irValue);
  Serial.print("  BPM:"); (med > 0 ? Serial.print(med, 2) : Serial.print("--"));
  Serial.print("  Temp:"); Serial.print(temp.temperature);
  Serial.print("C  RH:"); Serial.print(humidity.relative_humidity);
  Serial.println("%");

  delay(50);
}