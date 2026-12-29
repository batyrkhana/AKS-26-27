#pragma once
#include <stdint.h>

enum class SpiBus { bus0, bus1 };

// Bat 12/26/2026 - This is supposed to be called 1 time in setup()
void startSpiBuses();

// Bat 12/26/2026 - Asking 1 sensor for multiple bytes
void readRegisters(SpiBus bus, 
                    uint8_t selectPin, 
                    uint8_t firstRegister, 
                    uint8_t* data, 
                    uint16_t count);

void writeRegisters(SpiBus bus, 
                    uint8_t selectPin, 
                    uint8_t firstRegister, 
                    const uint8_t* data, 
                    uint16_t count);