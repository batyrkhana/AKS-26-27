// Bat 12/25/2026 This file is meant to be the struct that stores all of the important data

#pragma once
#include "sample_types.h"
#include "settings.h"

// Bat 12/28/2026 - All the sensors in 1 loop
struct SensorFrame {
    uint64_t timeUs;        // Bat 12/28/2026 - Beginning of reading for the loop
    ImuReading imus[imuCount];
    BarometerReading barometers[barometerCount];
};

// Bat 12/28/2026 - All of the data in 1 loop
struct AcsContext {
    SensorFrame sensors;
    SensorFrame corrected;  // Bat 12/31/2026 - These are post calibration readings that will be passed into filter
};