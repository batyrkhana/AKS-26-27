#include <Arduino.h>
#include "settings.h"         // Bat 12/26/2026 - Includes the pins and the times for the loops
#include "board_clock.h"      // Bat 12/26/2026 - INcludes the currentMicros()
#include "spi_bus.h"          // Bat 12/26/2026 - Includes the startSpiBuses()
#include "lsm6dsv80x/imu.h"

// Bat 12/26/2026 - These are all of the select pins for each sensor
constexpr uint8_t allSelectPins[] = {
  imu0SelectPin, imu1SelectPin, imu2SelectPin,
  barometer0SelectPin, barometer1SelectPin, barometer2SelectPin
};

// Bat 12/26/2026 - Test for the ST board on teh breadboard
Imu imu1(SpiBus::bus1, imu1SelectPin);
bool imu1Works = false;       // Bat 12/26/2026 - Becomes true if start() is good

uint64_t timeLastPrint = 0;   // Bat 12/26/2026 - in microseconds

// Bat 12/26/2026 - Define the ID / register for the BMP390
constexpr uint8_t bmp390IdRegister  = 0x00; 
constexpr uint8_t bmp390Id          = 0x60;

// Bat 12/26/2026 - Request barometer ID and its current status
void checkBarometer(const char*name, SpiBus bus, uint8_t selectPin) { 
  uint8_t reply[2] = {};
  readRegisters(bus, selectPin, bmp390IdRegister, reply, 2);
  // Bat 12/26/2026 - Filter out the correct byte
  const uint8_t id = reply[1];
  Serial.printf("%s: 0x%02X %s\n", name, id, id == bmp390Id ? "PASS" : "FAIL");
}

// Bat 12/26/2026 - This starts running immediately once the board turns on
void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}

  // Bat 12/25/2026 - HIGH means not selected -> all sensors are silent
  for (uint8_t pin : allSelectPins) {
    digitalWrite(pin, HIGH);
    pinMode(pin, OUTPUT);
  }

  // Bat 12/25/2026 - Select all of the sensors / pins and ensure that they are all switched to SPI before signal is sent
  for (uint8_t pin : allSelectPins) {
    digitalWrite(pin, LOW);
    delayMicroseconds(10);
    digitalWrite(pin, HIGH);
    delayMicroseconds(10);
  }

  startSpiBuses();
  imu1Works = imu1.start();
  timeLastPrint = currentMicros();
}

void loop() {
  const uint64_t timeNow = currentMicros();

  if (timeNow - timeLastPrint >= timeUsBetweenPrints) {
    timeLastPrint += timeUsBetweenPrints;     // Bat 12/26/2026 - Defines the time for the next print
    checkBarometer("Barometer 0", SpiBus::bus0, barometer0SelectPin);
    checkBarometer("Barometer 1", SpiBus::bus1, barometer1SelectPin);
    checkBarometer("Barometer 2", SpiBus::bus0, barometer2SelectPin);

    // Bat 12/26/2026 - Check if IMU1 didn't start
    if (!imu1Works) { 
      Serial.println("IMU 1 did not start");
      return;
    }

    // Bat 12/26/2026 - obtain a single reading and display it 
    const ImuReading imu = imu1.read();
    Serial.printf("accel (g): %6.2f %6.2f %6.2f turn (deg/s): %7.1f %7.1f %7.1f\n",
    imu.accelX, imu.accelY, imu.accelZ, 
    imu.turnX, imu.turnY, imu.turnZ);
  }
}