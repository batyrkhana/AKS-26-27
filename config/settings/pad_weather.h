#pragma once

namespace padWeatherSettings {
    // CHANGE EVERY LAUNCH: shaded thermometer reading, plus the forecast change until liftoff
    constexpr float padTemperatureF = 59.0f;

    // Outside these limits the input is treated as a mistake
    constexpr float minTemperatureF = -20.0f;
    constexpr float maxTemperatureF = 120.0f;
    constexpr float minPressurePa   = 80000.0f;
    constexpr float maxPressurePa   = 110000.0f;
}