#ifdef ARDUINO
#include <Arduino.h>
#include "barometer.h"

// Bat 12/30/2026 - These are all of teh addresses for what happens inside of the chip
constexpr uint8_t idRegister            = 0x01;
constexpr uint8_t newDataEnableRegister = 0x15;
constexpr uint8_t dataRegister          = 0x1D;  // Bat 12/30/2026 - 3 bytes temperature, then 3 bytes pressure
constexpr uint8_t newDataRegister       = 0x27;  // Bat 12/30/2026 - clears itself when read
constexpr uint8_t statusRegister        = 0x28;
constexpr uint8_t filterSelectRegister  = 0x30;
constexpr uint8_t filterRegister        = 0x31;
constexpr uint8_t averageRegister       = 0x36;
constexpr uint8_t rateRegister          = 0x37;
constexpr uint8_t acceptedRegister      = 0x38;  // Bat 12/30/2026 - what the chip is really using
constexpr uint8_t commandRegister       = 0x7E;

constexpr uint8_t correctId = 0x50;
constexpr uint8_t restart   = 0xB6;

// Bat 12/30/2026 - these are all of the settings for the chip
constexpr uint8_t pressure8x     = 0x03 << 3;
constexpr uint8_t temperature2x  = 0x01;
constexpr uint8_t averageSetting = 0x40 | pressure8x | temperature2x;  // Bat 12/30/2026 - 0x40 = pressure on
constexpr uint8_t filterSetting  = (0x02 << 3) | 0x02;                 // Bat 12/30/2026 - 0x02 = coefficient 3
constexpr uint8_t useFiltered    = 0x20 | 0x08;                        // Bat 12/30/2026 - These are pressure and temperature
constexpr uint8_t standby        = 0x80 | (0x0A << 2);                 // Bat 12/30/2026 - no deep sleep, 100 Hz
constexpr uint8_t measuring      = standby | 0x01;
constexpr uint8_t accepted       = 0x80 | pressure8x | temperature2x;  // Bat 12/30/2026 - 0x80 = settings fit together

// Bat 12/30/2026 - The following is what defines communication to the chip
Bmp581::Bmp581(SpiBus bus, uint8_t selectPin) : bus(bus), selectPin(selectPin) {}

void Bmp581::readBytes(uint8_t firstRegister, uint8_t* data, uint8_t count) {
    readRegisters(bus, selectPin, firstRegister, data, count);
}

uint8_t Bmp581::readByte(uint8_t registerAddress) {
    uint8_t value = 0;
    readBytes(registerAddress, &value, 1);
    return value;
}

void Bmp581::writeByte(uint8_t registerAddress, uint8_t value) {
    writeRegisters(bus, selectPin, registerAddress, &value, 1);
}

bool Bmp581::start() {
    // Bat 12/30/2026 - STEP 1: Switch the chip to SPI 
    readByte(idRegister);
    if (readByte(idRegister) != correctId) return false;

    // Bat 12/30/2026 - STEP 2: Restart the chip
    writeByte(commandRegister, restart);
    delay(10);
    readByte(idRegister);

    // Bat 12/30/2026 - STEP 3: Check if the factory calibration numbers are loaded onto the chip Bit 1 = ready, bit 2 = error
    if (readByte(idRegister) != correctId || (readByte(statusRegister) & 0x06) != 0x02) return false;

    // Bat 12/30/2026 - STEP 4: Leave deep sleep and switch to standby to allow the filter to start working 
    writeByte(rateRegister, standby);
    delay(5);

    // Bat 12/30/2026 - STEP 5: Set Settings
    writeByte(averageRegister, averageSetting);
    writeByte(filterRegister, filterSetting);
    const uint8_t filterSelect = readByte(filterSelectRegister) | useFiltered; // Bat 12/30/2026 - SUPER DUPER IMPORTANT MAKE SURE THAT YOU ARE USING USEFILTERED
    writeByte(filterSelectRegister, filterSelect);
    writeByte(newDataEnableRegister, 0x01);

    // Bat 12/30/2026 - STEP 6: Start measuring
    writeByte(rateRegister, measuring);
    delay(100);

    // Bat 12/30/2026 - STEP 7: Check statuses for whether the chip was able to do everything it was asked
    return readByte(averageRegister)       == averageSetting
        && readByte(filterRegister)        == filterSetting
        && readByte(filterSelectRegister)  == filterSelect
        && readByte(newDataEnableRegister) == 0x01
        && readByte(rateRegister)          == measuring
        && (readByte(acceptedRegister) & 0xBF) == accepted;
}

// Bat 12/30/2026 - This is where the sensor actually does the reading
BarometerReading Bmp581::read() {
    BarometerReading reading = {};

    // Bat 12/30/2026 - Check if the reading is new
    reading.isNew = (readByte(newDataRegister) & 0x01) != 0;
    if (!reading.isNew) return reading;

    uint8_t d[6] = {};
    readBytes(dataRegister, d, 6);

    // Bat 12/30/2026 - Failsafe in case the temperature is negative, this is a bunch of fancy bit manipulation
    const uint32_t shifted = (uint32_t(d[2]) << 24) | (uint32_t(d[1]) << 16) | (uint32_t(d[0]) << 8);
    const double t = static_cast<int32_t>(shifted) / 256.0 / 65536.0;

    // Bat 12/30/2026 - Restriction to ensure that the pressure is alwasy positive
    const uint32_t rawPressure = (uint32_t(d[5]) << 16) | (uint32_t(d[4]) << 8) | d[3];
    const double pressure = rawPressure / 64.0;

    reading.pressurePa   = static_cast<float>(pressure);
    reading.temperatureC = static_cast<float>(t);
    reading.worked = pressure > 30000.0 && pressure < 125000.0 && t > -40.0 && t < 85.0;
    return reading;
}
#endif