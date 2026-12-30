#ifdef ARDUINO
#include <Arduino.h>
#include "sensing.h"
#include "reading_rules.h"
#include "settings.h"
#include "spi_bus.h"
#include "board_clock.h"
#include "lsm6dsv80x/imu.h"

#ifdef BREADBOARD
#include "bmp390/bmp390.h"
#include "bno085/bno085.h"
using Barometer = Bmp390;
#else
#include "bmp581/barometer.h"
using Barometer = Bmp581;
#endif

constexpr uint8_t allSelectPins[] = {
    imu0SelectPin, imu1SelectPin, imu2SelectPin,
    barometer0SelectPin, barometer1SelectPin, barometer2SelectPin
};

// Bat 12/28/2026 - Based on whether it is a BREADBOARD or an actual ACS Board, define which imu and barometer is which
#ifdef BREADBOARD
static Bno085 imu0(SpiBus::bus0, imu0SelectPin, imu0InterruptPin, imu0ResetPin);
static Bno085 imu2(SpiBus::bus1, imu2SelectPin, imu2InterruptPin, imu2ResetPin);   
#else
static Imu imu0(SpiBus::bus0, imu0SelectPin);
static Imu imu2(SpiBus::bus1, imu2SelectPin);
#endif
static Imu imu1(SpiBus::bus1, imu1SelectPin);

// Bat 12/28/2026 - Identify the barometers
static Barometer barometers[barometerCount] = {
    Barometer(SpiBus::bus0, barometer0SelectPin),
    Barometer(SpiBus::bus1, barometer1SelectPin),
    Barometer(SpiBus::bus0, barometer2SelectPin)
};

static bool imuStarted[imuCount]= {};
static bool barometerStarted[barometerCount] = {};

void startSensors() {
    // Bat 12/28/2026 - if labeled HIGH then sensors are silent and not selected
    for (uint8_t pin: allSelectPins) {
        digitalWrite(pin, HIGH);
        pinMode(pin, OUTPUT);
    }
    // Bat 12/28/2026 - select each sensor so it switches to SPI
    for (uint8_t pin: allSelectPins) {
        digitalWrite(pin, LOW);
        delayMicroseconds(10);
        digitalWrite(pin,HIGH);
        delayMicroseconds(10);
    }
    startSpiBuses();

    // Bat 12/28/2026 - Start order check BNO085 -> ST board -> barometers
    imuStarted[2] = imu2.start();
    imuStarted[0] = imu0.start();
    imuStarted[1] = imu1.start();
    for (int i = 0; i < barometerCount; i++) {
        barometerStarted[i] = barometers[i].start();
    }
}

// Bat 12/28/2026 - currentMicros is the time since teensy on and sensor frame is the box you write the info into
void readSensors(SensorFrame& sensors) {
    sensors.timeUs = currentMicros(); 
    
    // Bat 12/28/2026 - Put a "not working" reading if a sensor which never started is skipped
    if (imuStarted[0]) saveReading(sensors.imus[0], imu0.read(), sensors.timeUs);
    if (imuStarted[1]) saveReading(sensors.imus[1], imu1.read(), sensors.timeUs);
    if (imuStarted[2]) saveReading(sensors.imus[2], imu2.read(), sensors.timeUs);

    for (int i = 0; i < barometerCount; i++) {
        if (barometerStarted[i]) {
            saveReading(sensors.barometers[i],barometers[i].read(), sensors.timeUs);
        }
    }
}
#endif