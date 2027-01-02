#pragma once

namespace padHeightSettings {
    constexpr int barometerUsed   = 0;          // Bat 01/01/2026 - IMPORTANT, CHECK LATER: for now only a single barometer is being used so all 3 barometric measurements still ahve to be combined lateer
    constexpr int startReadings   = 100;        // Bat 01/01/2026 - Amount of readings averaged for the first pad pressure
    constexpr float followSeconds = 30.0f;      // Bat 01/01/2026 - How slowly the pad pressure follows the weather
}