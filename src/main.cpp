#include <Arduino.h>
#include <SparkFun_BMP581_Arduino_Library.h>
#include <NonBlockingRtttl.h>

#include "settings.h"
#include "board_clock.h"
#include "lsm6dsv80x/lsm6dsv80x_reg.h"

uint64_t timeLastPrint = 0;

void setup() {
  Serial.begin(115200);
  timeLastPrint = currentMicros();
}

void loop() {
  const uint64_t timeNow = currentMicros();

  if (timeNow - timeLastPrint >= timeUsBetweenPrints) {
    timeLastPrint += timeUsBetweenPrints;

    Serial.print("IMU ID should be 0x");
    Serial.println(LSM6DSV80X_ID, HEX);
    Serial.print("Barometer ID should be 0x");
    Serial.println(BMP5_CHIP_ID, HEX);
  }
}