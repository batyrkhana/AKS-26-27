#include <Arduino.h>
#include "settings.h"
#include "board_clock.h"
#include "spi_bus.h"
#include "lsm6dsv80x/lsm6dsv80x_reg.h"

constexpr uint8_t allSelectPins[] = {
  imu0SelectPin, imu1SelectPin, imu2SelectPin,
  barometer0SelectPin, barometer1SelectPin, barometer2SelectPin
};

uint64_t timeLastPrint = 0;

void setup() {
  Serial.begin(115200);

  // Bat 12/25/2026 - HIGH means not selected -> all sensors are silent
  for (uint8_t pin : allSelectPins) {
    digitalWrite(pin, HIGH);
    pinMode(pin, OUTPUT);
  }

  startSpiBuses();
  timeLastPrint = currentMicros();
}

void loop() {
  const uint64_t timeNow = currentMicros();

  if (timeNow - timeLastPrint >= timeUsBetweenPrints) {
    timeLastPrint += timeUsBetweenPrints;

    const uint8_t imuId =
        readRegister(SpiBus::bus1, imu1SelectPin, LSM6DSV80X_WHO_AM_I);

    Serial.print("IMU answered 0x");
    Serial.print(imuId, HEX);
    Serial.println(imuId == LSM6DSV80X_ID ? "  PASS" : "  FAIL");
  }
}