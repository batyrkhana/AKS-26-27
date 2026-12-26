#pragma once
#include <stdint.h>
#include "spi_bus.h"                // Bat 12/26/2026 - Bring in the code that communicates over SPI
#include "lsm6dsv80x_reg.h"         // Bat 12/26/2026 - Bring in the ST code for the chip

// Bat 12/26/2026 - Definition of a single set of measurements from the IMU

struct ImuReading {
    bool worked;                    // Bat 12/26/2026 - The following will be false if an error arises
    float accelX, accelY, accelZ;   // Bat 12/26/2026 - Defines the acceleration in g with 1g being gravity
    float turnX, turnY, turnZ;      // Bat 12/26/2026 - defines the turn rate in degrees per second
}; 

// Bat 12/26/2026 - Form a class for each of the IMU chips, if there are 3 IMUs then there should be 3 of these

class Imu { 
    public: 
        // Bat 12/26/2026 - This is supposed to remember the bus and the select pin for this particular IMU
        Imu(SpiBus bus, uint8_t selectPin); 

        // Bat 12/26/2026 - This is supposed to check the ID for the chip, set it up and give a true reading if correct
        bool start();

        // Bat 12/26/2026 - Obtain newest measurements
        ImuReading read();
    private:
        // Bat 12/26/2026 - Standard call for the ST library for the SPI bus
        // Bat 12/26/2026 - If inside the parenthesis "self" is written then it refers to the specific Imu that is requesting to read or write to the chip
        static int32_t readFromChip(void* self, uint8_t reg, uint8_t* data, uint16_t count);
        static int32_t writeToChip(void* self, uint8_t reg, const uint8_t* data, uint16_t count);

        SpiBus bus;             // Bat 12/26/2026 - Defines which bus this particular IMU is on
        uint8_t selectPin;      // Bat 12/26/2026 - Defines which pin selects this particular IMU
        stmdev_ctx_t chip = {}; // Bat 12/26/2026 - Defines what ST's code needs about this specific IMU

};