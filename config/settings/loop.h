#pragma once
#include <stdint.h>

// Bat 12/28/2026 - Asynchronous Portion: Sensors collect measurements on their own internal clock

namespace asyncRates {
    constexpr uint32_t imuReadingsPerSecond = 480; 

    #ifdef BREADBOARD
    constexpr uint32_t barometerReadingsPerSecond = 50;     // Bat 12/28/2026 - BMP390
    #else

    constexpr uint32_t barometerReadingsPerSecond = 100;    // Bat 12/28/2026 - BMP581
    #endif
}

// Bat 12/28/2026 - Synchronous Portion: Based on the Teensy's clock

namespace syncRates {
    constexpr uint32_t loopsPerSecond           = 100;
    constexpr uint32_t loopsPerControlUpdate    = 4;        // Bat 12/28/2026 - 100/4 = 25 Hz
}

constexpr uint32_t timeUsBetweenFlightLoops = 1000000 / syncRates::loopsPerSecond;  // Bat 12/28/2026 - 10,000us
constexpr uint32_t timeUsBetweenPrints      = 1000000;      // Bat 12/28/2026 - 1Hz
