#pragma once
// Bat 12/31/2026 - This is the only file that is included in th flight code for calibration 
// Bat 12/31/2026 - calibration_values.h comes from teh specific board folder
#include "settings.h"
#include "calibration_values.h"

template <typename List>
constexpr int calibrationCount(const List& list) { return sizeof(list) / sizeof(list[0]); }
static_assert(calibrationCount(imuCalibrations) == imuCount, "This board needs 1 calibration for every IMU");
static_assert(calibrationCount(barometerCalibrations) == barometerCount, "This board needs 1 calibration for every barometer");