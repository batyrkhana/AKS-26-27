#pragma once
#include "sensor_name.h"

constexpr char boardName[] = "2027/fullscale";
constexpr SensorName imuNames[] = {
    {"ST_1", "LSM6DSV80X"},
    {"ST_2", "LSM6DSV80X"},
    {"ST_3", "LSM6DSV80X"},
};
constexpr SensorName barometerNames[] = {
    {"BMP581_1", "BMP581"},
    {"BMP581_2", "BMP581"},
    {"BMP581_3", "BMP581"},
};