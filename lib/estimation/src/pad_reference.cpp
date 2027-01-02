#include "pad_reference.h"
#include "settings/pad_height.h"
#include <algorithm>
#include <cmath>

// Bat 01/01/2026 - This is the height above the pad from two pressures using the standard atmosphere
static float heightFromPressure(float pressurePa, float padPressurePa) {
    return 44330.8f * (1.0f - std::pow(pressurePa / padPressurePa, 0.190263f));
}

void PadReference::update(const BarometerReading& baro, bool onPad) {
    height.isNew = false;
    if (!baro.worked || !baro.isNew || !std::isfinite(baro.pressurePa) || baro.pressurePa <= 0) return;

    // Bat 01/01/2026 - PART 1: average the first readings to get the pad pressure
    if (!height.valid) {
        if (!onPad) return;         // Bat 01/01/2026 - Never learn the pad pressure in the air
        startSum += baro.pressurePa;
        startCount++;
        lastTimeUs = baro.timeUs;
        if (startCount < padHeightSettings::startReadings) return;
        padPressure = startSum / startCount;
        height.valid = true;
    }

    // Bat 01/01/2026 - PART 2: slowly follow the weather on the pad and never change it in flight
    const float dt = (baro.timeUs - lastTimeUs) * 1e-6f;
    lastTimeUs = baro.timeUs;
    if (onPad) {
        const double part = std::min(dt / padHeightSettings::followSeconds, 1.0f);
        padPressure += part * (baro.pressurePa - padPressure);
    }

    // Bat 01/01/2026 - PART 3: Pressure conversion to a height
    height.padPressurePa = padPressure;
    height.heightM = heightFromPressure(baro.pressurePa, height.padPressurePa);
    height.isNew = true;
}