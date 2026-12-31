#pragma once
#include <stdint.h>

// Bat 12/28/2026 - Format for a single Barometer measurement
struct BarometerReading {
    bool worked;            // Bat 12/28/2026 - Trustworthiness status
    bool isNew;             // Bat 12/28/2026 - Arrival status 
    uint64_t timeUs;        // Bat 12/28/2026 - Time when measurement was received
    uint32_t newCount;      // Bat 12/28/2026 - # of measurements to date
    float pressurePa;       // Bat 12/28/2026 - Air pressure units:         pascals
    float temperatureC;     // Bat 12/28/2026 - Chip temperature units:     degrees c
};

struct ImuReading {
    bool worked;
    bool isNew;
    uint64_t timeUs;
    uint32_t newCount;
    float accelX, accelY, accelZ;   // Bat 12/28/2026 - Units: m/s^2, where 1 g is 9.80665
    float turnX, turnY, turnZ;      // Bat 12/28/2026 - Units: radians per second
};
