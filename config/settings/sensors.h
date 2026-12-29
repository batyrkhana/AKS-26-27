#pragma once 
#include <stdint.h>

constexpr int imuCount          = 3;
constexpr int barometerCount    = 3; 

// Bat 12/28/2026 - Specify how long until a sensor is marked as not working
constexpr uint64_t maxReadingAgeUs = 100000;    // Bat 12/28/2026 - This is 0.1 s

