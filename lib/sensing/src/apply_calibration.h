#pragma once
#include "acs_context.h"
#include "calibration_types.h"

// Bat 12/31/2026 - new = map * old. The map only has -1, 0 and 1, so it only swaps and flips axes
constexpr void turnAxes(const int8_t (&map)[3][3], float& x, float& y, float& z) {
    const float oldX = x, oldY = y, oldZ = z;
    x = map[0][0] * oldX + map[0][1] * oldY + map[0][2] * oldZ;
    y = map[1][0] * oldX + map[1][1] * oldY + map[1][2] * oldZ;
    z = map[2][0] * oldX + map[2][1] * oldY + map[2][2] * oldZ;
}

// Bat 12/31/2026 - The order matters: bias, scale, turn to the board's axes, then turn to the rocket's axes
constexpr ImuReading correctImu(ImuReading r, const ImuCalibration& c, const RocketDirection& rocket) {
    if (c.accelOk) {
        r.accelX = (r.accelX - c.accelBias[0]) * c.accelScale[0];
        r.accelY = (r.accelY - c.accelBias[1]) * c.accelScale[1];
        r.accelZ = (r.accelZ - c.accelBias[2]) * c.accelScale[2];
    }
    if (c.gyroOk) {
        r.turnX -= c.gyroBias[0];
        r.turnY -= c.gyroBias[1];
        r.turnZ -= c.gyroBias[2];
    }
    if (!c.axesOk) {
        r.worked = false;       // Bat 12/31/2026 - Unknown direction: later code must not use this IMU
        return r;
    }
    turnAxes(c.axisMap, r.accelX, r.accelY, r.accelZ);
    turnAxes(c.axisMap, r.turnX, r.turnY, r.turnZ);
    if (rocket.ok) {
        turnAxes(rocket.axisMap, r.accelX, r.accelY, r.accelZ);
        turnAxes(rocket.axisMap, r.turnX, r.turnY, r.turnZ);
    }
    return r;
}

constexpr BarometerReading correctBarometer(BarometerReading r, const BarometerCalibration& c) {
    if (c.offsetOk) r.pressurePa -= c.offsetPa;
    return r;
}

// Bat 12/31/2026 - The following fills in the calibration params based on raw data

void applyCalibration(const SensorFrame& raw, SensorFrame& corrected);