#ifdef ARDUINO          // Bat 12/26/2026 - This builds the file only for the Teensy
#include <Arduino.h>
#include "imu.h"
#include "constants/units.h"

// Bat 12/26/2026 - This stores the bus and select pin for later use
Imu::Imu(SpiBus bus, uint8_t selectPin) : bus(bus), selectPin(selectPin) {}

// Bat 12/26/2026 - ST's code makes this call to read from the chip
int32_t Imu::readFromChip(void* self, uint8_t reg, uint8_t* data, uint16_t count) { 
    Imu* imu = static_cast<Imu*> (self);    // Bat 12/26/2026 - This determines which IMU is asking
    readRegisters(imu->bus, imu->selectPin, reg, data, count);
    return 0;                               // Bat 12/26/2026 - A 0 means no error
}

// Bat 12/26/2026 - ST's code makes this call to write to the chip
int32_t Imu::writeToChip(void* self, uint8_t reg, const uint8_t* data, uint16_t count) {
    Imu* imu = static_cast<Imu*>(self);     // Bat 12/26/2026 - This determines which IMU is asking
    writeRegisters(imu->bus, imu->selectPin, reg, data, count);
    return 0; 
}

bool Imu::start() {
    // Bat 12/26/2026 - Definitions for how to read, write, and wait
    chip.read_reg   = readFromChip;
    chip.write_reg  = writeToChip;
    chip.mdelay     = delay;
    chip.handle     = this;     // Bat 12/26/2026 - This becomes "self"

    // Bat 12/26/2026 - This is supposed to ask the chip who it is 
    uint8_t id = 0;

    // The first message after power-on can get garbled, so try up to 5 times
    for (int attempt = 1; attempt <= 5; attempt++) {
        lsm6dsv80x_device_id_get(&chip, &id);
        Serial.printf("IMU ID attempt %d: 0x%02X\n", attempt, id);
        if (id == LSM6DSV80X_ID) {
            break;      // right answer, stop trying
        }
        delay(10);
    }
    if (id != LSM6DSV80X_ID) {
        return false;
    }

    // Bat 12/26/2026 - This is supposed to restart the chip
    lsm6dsv80x_sw_por(&chip);

    // Bat 12/26/2026 - Prevent update
    lsm6dsv80x_block_data_update_set(&chip,1);

    // Bat 12/26/2026 - Accelerometer is supposed to measure up to 16g, 480 times a second
    lsm6dsv80x_xl_full_scale_set(&chip, LSM6DSV80X_16g);
    const int32_t accelError = lsm6dsv80x_xl_setup(
        &chip, LSM6DSV80X_ODR_AT_480Hz, LSM6DSV80X_XL_HIGH_PERFORMANCE_MD);

    // Bat 12/26/2026 - Gyroscope is supposed to measure up to 2000 degrees per second, 480 times a second
    lsm6dsv80x_gy_full_scale_set(&chip, LSM6DSV80X_2000dps);
    const int32_t gyroError = lsm6dsv80x_gy_setup(
        &chip, LSM6DSV80X_ODR_AT_480Hz, LSM6DSV80X_GY_HIGH_PERFORMANCE_MD);

    // Bat 12/26/2026 - Pause to ensure readings stabilize
    delay(100);

    // Bat 12/26/2026 - Check that the setup worked if no errors exist
    return accelError == 0 && gyroError == 0;
}

ImuReading Imu::read() { 
    // Bat 12/26/2026 - This takes in the raw chip numbers (as X,Y,Z)
    int16_t accel[3]    = {};
    int16_t turn[3]     = {};
    ImuReading reading = {};    // Bat 12/26/2026 - Initializes the reading to be at 0 

    // Bat 12/28/2026 - Ask chip for any new measurements from accelerometer and gyroscope
    lsm6dsv80x_data_ready_t ready = {};
    lsm6dsv80x_flag_data_ready_get(&chip, &ready);
    reading.isNew = ready.drdy_xl && ready.drdy_gy;     // Bat 12/28/2026 - This basically goes into the manufacturer's struct and pulls the information from there
    if (!reading.isNew) return reading;

    // Bat 12/26/2026 - Obtains the two sets of numbers
    reading.worked =    lsm6dsv80x_acceleration_raw_get(&chip, accel) == 0 
                    &&  lsm6dsv80x_angular_rate_raw_get(&chip, turn) == 0;
    
    // Bat 12/28/2026 - Check if a chip is not connected
    const bool allOnes  = accel[0] == -1 && accel[1] == -1 && accel[2] == -1;
    const bool allZeros = accel[0] == 0 && accel[1] == 0 && accel[2] == 0;
    if (allOnes || allZeros) reading.worked = false;

    // Bat 12/26/2026 - Turn the numbers you obtained into real units, with teh values for fs16 and fs2000 having to matchh the chosen ranges in the start()
    reading.accelX = lsm6dsv80x_from_fs16_to_mg(accel[0]) / 1000.0f * metersPerSecond2InOneG;   // Bat 12/29/2026 - here you also go and convert acceleration and turn rate into standardized units
    reading.accelY = lsm6dsv80x_from_fs16_to_mg(accel[1]) / 1000.0f * metersPerSecond2InOneG;
    reading.accelZ = lsm6dsv80x_from_fs16_to_mg(accel[2]) / 1000.0f * metersPerSecond2InOneG;
    reading.turnX  = lsm6dsv80x_from_fs2000_to_mdps(turn[0]) / 1000.0f / degreesInOneRadian;
    reading.turnY  = lsm6dsv80x_from_fs2000_to_mdps(turn[1]) / 1000.0f / degreesInOneRadian;
    reading.turnZ  = lsm6dsv80x_from_fs2000_to_mdps(turn[2]) / 1000.0f / degreesInOneRadian;

    return reading;
}
#endif