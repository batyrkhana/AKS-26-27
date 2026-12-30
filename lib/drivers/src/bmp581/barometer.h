#pragma once
#include <stdint.h>
#include "sample_types.h"
#include "spi_bus.h"
// Bat 12/30/2026 - Unlike other sensors this one actually corrects its own readings thank god so you dont need factory correction numbers
class Bmp581 {
    public:
        Bmp581(SpiBus bus, uint8_t selectPin);
        bool start();
        BarometerReading read();
    private:
        void readBytes(uint8_t firstRegister, uint8_t* data, uint8_t count);
        uint8_t readByte(uint8_t registerAddress);
        void writeByte(uint8_t registerAddress, uint8_t value);

        SpiBus bus;
        uint8_t selectPin;
};