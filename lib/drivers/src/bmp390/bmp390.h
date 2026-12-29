#pragma once
#include <stdint.h>
#include "sample_types.h"
#include "spi_bus.h"

// Bat 12/25/2026 - Breadboard Barometer

class Bmp390 {
    public: 
        Bmp390(SpiBus bus, uint8_t selectPin);
        bool start();               // Bat 12/25/2026 - Check up the barometer ID at startup
        BarometerReading read();    // Bat 12/25/2026 - obtain newest measurement
    private: 
        void readBytes(uint8_t firstRegister, uint8_t* data, uint8_t count);
        void writeByte(uint8_t registerAddress, uint8_t value);
        void loadFactoryNumbers();

        SpiBus bus;
        uint8_t selectPin;

        // Bat 12/25/2026 - The following are factory correction numbers
        double t1,t2,t3;                                // Bat 12/25/2026 - temperature corrections
        double p1,p2,p3,p4,p5,p6,p7,p8,p9,p10,p11;      // Bat 12/25/2026 - Pressure corrections
};

