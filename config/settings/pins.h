#pragma once 
#include <stdint.h>

// Bat 12/25/2026 - The following pins are filled out based on the ACS PCB schematic

// Bat 12/25/2026 - SPI bus 0: IMU 0, barometer 0, barometer 2
constexpr uint8_t spi0DataOutPin = 11;   // MOSI0
constexpr uint8_t spi0DataInPin  = 12;   // MISO0
constexpr uint8_t spi0ClockPin   = 13;   // SCK0

// Bat 12/25/2026 - SPI bus 1: IMU 1, IMU 2, barometer 1
constexpr uint8_t spi1DataOutPin = 26;   // MOSI1
constexpr uint8_t spi1DataInPin  = 39;   // MISO1
constexpr uint8_t spi1ClockPin   = 27;   // SCK1

// Bat 12/25/2026 - IMU Chip select: LOW : talking
constexpr uint8_t imu0SelectPin = 9;         // bus 0
constexpr uint8_t imu1SelectPin = 15;        // bus 1

// Bat 12/25/2026 - IMU Conditional Pin Selection
#ifdef BREADBOARD
constexpr uint8_t imu2SelectPin    = 16;  // bus 1: BNO085 next to the blue board
constexpr uint8_t imu0InterruptPin = 38;  // BNO085 next to the BMPs (38 is the servo on the PCB)
constexpr uint8_t imu2InterruptPin = 28;  // BNO085 next to the blue board
constexpr uint8_t imu0ResetPin     = 2;   // LOW restarts the BNO085 next to the BMPs
constexpr uint8_t imu2ResetPin     = 3;   // LOW restarts the BNO085 next to the blue board
#else
constexpr uint8_t imu2SelectPin    = 17;  // bus 1
constexpr uint8_t imu0InterruptPin = 37;
constexpr uint8_t imu2InterruptPin = 29;
#endif

// Bat 12/25/2026 - Barometer Chip select, conditional selection based on if BREADBOARD is turned on in platformio.ini
#ifdef BREADBOARD
constexpr uint8_t barometer0SelectPin = 10;  // bus 0
constexpr uint8_t barometer1SelectPin = 41;  // bus 1
constexpr uint8_t barometer2SelectPin = 29;  // bus 0
#else
constexpr uint8_t barometer0SelectPin = 10;  // bus 0
constexpr uint8_t barometer1SelectPin = 14;  // bus 1
constexpr uint8_t barometer2SelectPin = 16;  // bus 0
#endif

// Bat 12/25/2026 - Interrupts: the sensor signals that data is ready
constexpr uint8_t imu1InterruptPin = 31;
constexpr uint8_t barometer0InterruptPin = 36;
constexpr uint8_t barometer1InterruptPin = 32;
constexpr uint8_t barometer2InterruptPin = 30;

// Bat 12/25/2026 - Lights and sound
constexpr uint8_t redLedPin    = 5;
constexpr uint8_t yellowLedPin = 6;
constexpr uint8_t greenLedPin  = 7;
constexpr uint8_t blueLedPin   = 8;
constexpr uint8_t buzzerPin    = 23;

// Bat 12/25/2026 - All other pins
constexpr uint8_t servoPin          = 38;
constexpr uint8_t voltageMonitorPin = 22;  // HIGH = 5 V supply is good