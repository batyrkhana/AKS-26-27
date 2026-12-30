#pragma once
#include "sensor_name.h"

// Bat 12/29/2026 - Here the order is very IMPORTANT: 1st name = sensor 0, 2nd = sensor 1, 3rd = sensor 2
constexpr char boardName[] = "2027/breadboard";
constexpr SensorName imuNames[] = {
    {"BNO085_2", "BNO085"},
    {"ST_1",     "LSM6DSV80X"},
    {"BNO085_1", "BNO085"},
};
constexpr SensorName barometerNames[] = {
    {"BMP390_1", "BMP390"},
    {"BMP390_2", "BMP390"},
    {"BMP390_3", "BMP390"},
};