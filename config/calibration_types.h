#pragma once
#include <stdint.h>

// Bat 12/31/2026 - Structs that are filled in by calibration_values.h 
struct ImuCalibration {
    bool gyroOk;
    float gyroBias[3];      // Bat 12/31/2026 - rad/s, in the sensor's own axes
    bool accelOk;
    float accelBias[3];     // Bat 12/31/2026 - m/s^2, in the sensor's own axes
    float accelScale[3];
    bool axesOk;
    int8_t axisMap[3][3];   // Bat 12/31/2026 - board = axisMap * sensor
};

struct BarometerCalibration {
    bool offsetOk;
    float offsetPa;
};

struct RocketDirection {
    bool ok;
    int8_t axisMap[3][3];   // Bat 12/31/2026 - rocket = axisMap * board, where rocket +Z points out of the nose
};