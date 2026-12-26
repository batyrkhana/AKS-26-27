#include <Arduino.h>
#include "settings.h"
#include "board_clock.h"

constexpr uint8_t allSelectPins[] = {
  imu0SelectPin, imu1SelectPin, imu2SelectPin,
  barometer0SelectPin, barometer1SelectPin, barometer2SelectPin
};

constexpr uint8_t allLedPins[] = {
  redLedPin, yellowLedPin, greenLedPin, blueLedPin
};

uint64_t timeLastPrint = 0;
int currentLed = 0;

void setup() {
  Serial.begin(115200);

  // Bat 12/25/2026 - HIGH means not selected -> all sensors are silent
  for (uint8_t pin : allSelectPins) {
    digitalWrite(pin, HIGH);
    pinMode(pin, OUTPUT);
  }

  for (uint8_t pin : allLedPins) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }

  timeLastPrint = currentMicros();
}

void loop() {
  const uint64_t timeNow = currentMicros();

  if (timeNow - timeLastPrint >= timeUsBetweenPrints) {
    timeLastPrint += timeUsBetweenPrints;

    digitalWrite(allLedPins[currentLed], LOW);
    currentLed = (currentLed + 1) % 4;
    digitalWrite(allLedPins[currentLed], HIGH);

    Serial.print("LED on pin ");
    Serial.println(allLedPins[currentLed]);
  }
}