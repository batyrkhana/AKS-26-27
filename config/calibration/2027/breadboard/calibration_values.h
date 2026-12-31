#pragma once
// Made by the calibration tool. Do not edit: change it by calibrating again
#include "calibration_types.h"

constexpr char calibrationBoard[] = "2027/breadboard";
constexpr char calibrationId[]    = "6757EF79";

constexpr RocketDirection boardToRocket = {false, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};

// gyro OK, gyro bias, accel OK, accel bias, accel scale, axes OK, axis map
constexpr ImuCalibration imuCalibrations[] = {
    {true, {3.05868044e-05f, -1.17140953e-05f, 7.1586138e-06f}, true, {-0.0186874276f, 0.00202629f, -0.054036315f}, {1.01572908f, 1.00712409f, 1.00141592f}, true, {{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}},  // BNO085_2
    {true, {-0.0102948401f, -0.00269332894f, -0.00334510817f}, true, {0.0865259943f, -0.16592098f, -0.0326877729f}, {1.00246218f, 1.00112547f, 1.00598626f}, true, {{-1, 0, 0}, {0, -1, 0}, {0, 0, 1}}},  // ST_1
    {true, {0.0f, 0.0f, 0.0f}, true, {-0.0176089927f, 0.0056178022f, 0.000353597607f}, {1.00605126f, 0.999966002f, 1.00384079f}, true, {{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}},  // BNO085_1
};

// offset OK, offset
constexpr BarometerCalibration barometerCalibrations[] = {
    {true, -14.8326223f},  // BMP390_1
    {true, 7.17393359f},  // BMP390_2
    {true, 7.6586887f},  // BMP390_3
};
