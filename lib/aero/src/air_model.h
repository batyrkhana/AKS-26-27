#pragma once

// Bat 01/01/2026 - Air conditions at a single height, should only be used if said numbers are valid
struct Air {
    float temperatureK = 0;
    float pressurePa = 0;
    float densityKgM3 = 0;
    float speedOfSoundMps = 0;
    bool valid = false;
};

float fahrenheitToKelvin(float temperatureF);

// Bat 01/01/2026 - IMPORTANT: heightM is measured from the pad and not from sea level
Air airAt(float heightM, float padPressurePa, float padTemperatureK);