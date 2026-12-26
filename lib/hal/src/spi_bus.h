#pragma once
#include <stdint.h>

enum class SpiBus { bus0, bus1 };

// Bat 12/26/2026 - This is supposed to be called 1 time in setup()
void startSpiBuses();

// Bat 12/26/2026 - Asking 1 sensor for 1 byte
uint8_t readRegister(SpiBus bus, uint8_t selectPin, uint8_t registerAddress);