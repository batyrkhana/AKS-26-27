#pragma once

// Bat 12/31/2026 - If the noise is big then trust it less 
namespace filterSettings {
    constexpr double accelNoise       = 0.7;    // Bat 12/31/2026 - m/s^2
    constexpr double heightNoise      = 1.0;    // Bat 12/31/2026 - m
    constexpr double processNoise     = 1.2;    // Bat 12/31/2026 - How much acceleration can change per loop
    constexpr double accelLimitSigma  = 4.0;    // Bat 12/31/2026 - Reject acceleration past this. 0 = off
    constexpr double speedLimitSigma  = 4.0;    // Bat 12/31/2026 - Reject barometer speed past this
    constexpr double padHeightNoise   = 0.25;   // Bat 12/31/2026 - m, used while sitting on the pad
    constexpr double padSpeedNoise    = 0.15;   // Bat 12/31/2026 - m/s, used while sitting on the pad
}