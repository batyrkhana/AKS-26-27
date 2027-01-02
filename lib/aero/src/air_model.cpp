#include "air_model.h"
#include "constants/physics.h"
#include "settings/pad_weather.h"
#include <cmath>

// Bat 01/01/2026 - IMPORTANT The formulas only work in the lowest layer of the atmosphere
static constexpr float minHeightM = -500.0f;
static constexpr float maxHeightM = 11000.0f;

static bool inRange(float value, float low, float high) {
    return value >= low && value <= high;
}

float fahrenheitToKelvin(float temperatureF) {
    return (temperatureF - 32.0f) / 1.8f + 273.15f;
}

// Bat 01/01/2026 - Account for different physical behaviors of the air and bad data
Air airAt(float heightM, float padPressurePa, float padTemperatureK) {
    using namespace padWeatherSettings;
    Air air;

    // Bat 01/01/2026 - STEP 1: refuse bad inputs instead of guessing
    if (!inRange(heightM, minHeightM, maxHeightM)) return air;
    if (!inRange(padPressurePa, minPressurePa, maxPressurePa)) return air;
    if (!inRange(padTemperatureK, fahrenheitToKelvin(minTemperatureF),
                 fahrenheitToKelvin(maxTemperatureF))) return air;

    // Bat 01/01/2026 - STEP 2: Physical behavior is that higher air is colder
    air.temperatureK = padTemperatureK - airCoolingKPerM * heightM;

    // Bat 01/01/2026 - STEP 3: Physical behavior is that higher air has less air pushing down on it
    air.pressurePa = padPressurePa * std::pow(air.temperatureK / padTemperatureK, airPressureExponent);

    // Bat 01/01/2026 - STEP 4: Computation for drag and speed of sound for Mach number
    air.densityKgM3 = air.pressurePa / (airGasConstant * air.temperatureK);
    air.speedOfSoundMps = std::sqrt(airGamma * airGasConstant * air.temperatureK);

    air.valid = true;
    return air;
}