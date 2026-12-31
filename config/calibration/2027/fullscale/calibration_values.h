#pragma once
// Made by the calibration tool. Do not edit: change it by calibrating again
#include "calibration_types.h"

constexpr char calibrationBoard[] = "2027/fullscale";
constexpr char calibrationId[]    = "B631E456";

constexpr RocketDirection boardToRocket = {false, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};

// gyro OK, gyro bias, accel OK, accel bias, accel scale, axes OK, axis map
constexpr ImuCalibration imuCalibrations[] = {
    {false, {0.0f, 0.0f, 0.0f}, false, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, false, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}},  // ST_1
    {false, {0.0f, 0.0f, 0.0f}, false, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, false, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}},  // ST_2
    {false, {0.0f, 0.0f, 0.0f}, false, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, false, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}},  // ST_3
};

// offset OK, offset
constexpr BarometerCalibration barometerCalibrations[] = {
    {false, 0.0f},  // BMP581_1
    {false, 0.0f},  // BMP581_2
    {false, 0.0f},  // BMP581_3
};
