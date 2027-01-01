#pragma once
#include <stdint.h>

namespace attitudeSettings {
    constexpr int imuUsed                  = 1;        // Bat 12/31/2026 - ST_1 on the breadboard. The BNO085s will not fly
    constexpr int padReadings              = 200;      // Bat 12/31/2026 - About 2 s at 100 Hz
    constexpr float stillAccelLimit        = 0.5f;     // Bat 12/31/2026 - m/s^2 away from 1 g
    constexpr float stillTurnLimit         = 0.05f;    // Bat 12/31/2026 - rad/s, about 3 deg/s
    constexpr float maxGyroBias            = 0.01f;    // Bat 12/31/2026 - rad/s. More than this is real motion or a bad sensor
    constexpr uint64_t maxGapUs            = 100000;   // Bat 12/31/2026 - 0.1 s. Turns are missed if readings stop for longer
}