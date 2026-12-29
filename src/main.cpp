#include <Arduino.h>
#include "settings.h"         // Bat 12/26/2026 - Includes the pins and the times for the loops
#include "board_clock.h"      // Bat 12/26/2026 - INcludes the currentMicros()
#include "spi_bus.h"          // Bat 12/26/2026 - Includes the startSpiBuses()
#include "lsm6dsv80x/imu.h"   // Bat 12/26/2026 - Include IMU
#include "bmp390/bmp390.h"    // Bat 12/26/2026 - Include Barometer
#include "bno085/bno085.h"    // Bat 12/26/2026 - Include the driver for bno
#include "flight_loop.h"      // Bat 12/28/2026 - Include the actual flight loop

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

// Bat 12/26/2026 - Handle Barometers
Bmp390 barometers[] = {
  Bmp390(SpiBus::bus0, barometer0SelectPin), 
  Bmp390(SpiBus::bus1, barometer1SelectPin),
  Bmp390(SpiBus::bus0, barometer2SelectPin)
};
// Bat 12/26/2026 - Track if a barometer reading began for each barometer
bool barometerWorks[3] = {};

#ifdef BREADBOARD     // Bat 12/26/2026 - Accounts for BNO085 being only on breadboard
// Bat 12/26/2026 - List specific information pertraininign to the BNO085
Bno085 bnos[] = {
  Bno085(SpiBus::bus1, imu2SelectPin, imu2InterruptPin, imu2ResetPin),  // Bat 12/26/2026 - BNO Next to BLUE IMU
  Bno085(SpiBus::bus0, imu0SelectPin, imu0InterruptPin, imu0ResetPin),  // Bat 12/27/2026 - BNO Next to 2 BMPS
};
constexpr int bnoCount = sizeof(bnos) / sizeof(bnos[0]);  // Bat 12/26/2026 - set up a tracker for how many bnos there are
bool bnoWorks[bnoCount] = {};
#endif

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

  // Bat 12/26/2026 - Extra breadboard dev check
  #ifdef BREADBOARD
    // Bat 12/26/2026 - check if bnos work
    for (int i = 0; i < bnoCount; i++) {
      bnoWorks[i] = bnos[i].start();
    }
  #endif

  imu1Works = imu1.start();
  // Bat 12/26/2026 - Record if each fo teh barometers actually worked
  for (int i=0; i<3; i++) {
    barometerWorks[i] = barometers[i].start();
  }
  timeLastPrint = currentMicros();

  // Bat 12/28/2026 - SUPER DUPER IMPORTANT This is where the flight loop starts
  startFlightLoop();
}

void loop() {
  // Bat 12/28/2026 - SUPER DUPER IMPORTANT This is where the flight loop is updated
  updateFlightLoop();

  const uint64_t timeNow = currentMicros();

  #ifdef BREADBOARD
    for (int i = 0; i < bnoCount; i++){
      if (bnoWorks[i]) bnos[i].update();
    }
  #endif

  if (timeNow - timeLastPrint >= timeUsBetweenPrints) {
    timeLastPrint += timeUsBetweenPrints;     // Bat 12/26/2026 - Defines the time for the next print
    
    // Bat 12/28/2026 - Establish the timer for the loop
    const LoopTimer& timer = flightLoopTimer();
    Serial.printf("Loops: %lu late: %lu skipped: %lu longest: %lu us\n",
    (unsigned long)timer.loopCount, (unsigned long)timer.lateLoops,
    (unsigned long)timer.skippedLoops, (unsigned long)timer.longestLoopUs);

    
    // Bat 12/26/2026 - Take barometer readings and print them
    for (int i = 0; i<3; i++){
      // Bat 12/26/2026 - Continue to next barometer if the barometer didn't start
      if (!barometerWorks[i]) {
        Serial.printf("Barometer %d did not start \n", i);
        continue;
      }
      const BarometerReading baro = barometers[i].read();
      Serial.printf("Barometer %d: %8.1f Pa %5.1f C %s\n",
        i, baro.pressurePa, baro.temperatureC, baro.worked ? "OK" : "BAD");
    }
    // Bat 12/27/2026 - conditional print measurements just for the breadboard
    #ifdef BREADBOARD
      for(int i = 0 ; i < bnoCount; i++) {
        if (!bnoWorks[i]) {
          Serial.printf("BNO %d did not start\n", i);
          continue;
        }
        const ImuReading bno = bnos[i].read();
        Serial.printf("BNO %d accel (g): %6.2f %6.2f %6.2f turn (deg/s): %7.1f %7.1f %7.1f\n",
          i, bno.accelX, bno.accelY, bno.accelZ,
          bno.turnX, bno.turnY, bno.turnZ);
      }
    #endif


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