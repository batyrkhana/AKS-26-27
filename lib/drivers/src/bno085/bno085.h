#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <SparkFun_BNO080_Arduino_Library.h>    // Bat 12/26/2026 - SparkFun code
#include "spi_bus.h"                            
#include "lsm6dsv80x/imu.h"                      // Bat 12/26/2026 - Reuse ImuReading

// Bat 12/26/2026 - Object for the Bno085
class Bno085 {
    public: 
        // Bat 12/26/2026 - Store for the bus and pins for BNO085
        Bno085(SpiBus bus, uint8_t selectPin, uint8_t interruptPin, uint8_t resetPin);

        // Bat 12/26/2026 - Chip restart + enable measurements
        bool start();

        // Bat 12/26/2026 - Collect data (call this at each loop() )
        void update();

        // Bat 12/26/2026 - Return newest measurements in g and deg /sec
        ImuReading read();
    private: 
        SpiBus bus;                 // Bat 12/26/2026 - Specify which SPI bus BNO is on
        uint8_t selectPin;          // Bat 12/26/2026 - CS LOW means talking
        uint8_t interruptPin;       // Bat 12/26/2026 - INT interrupt for when data is available
        uint8_t resetPin;           // Bat 12/26/2026 - RST is restart for the chip

        BNO080 chip;                // Bat 12/26/2026 - SparkFun Object for talking
        ImuReading latest = {};     // Bat 12/26/2026 - Fresh measurements

        bool haveAccel = false;     // Bat 12/26/2026 - sets to true if acceleration arrives
        bool haveTurn = false;      // Bat 12/26/2026 - sets to true if turn rate arrives
};