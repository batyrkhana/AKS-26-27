// Bat 12/25/2026 This file is meant to be the struct that stores all of the important data

#pragma once
#include "sample_types.h"
#include "settings.h"
#include "math/vec3.h"
#include "math/quaternion.h"
#include "phase.h"

// Bat 12/28/2026 - All the sensors in 1 loop
struct SensorFrame {
    uint64_t timeUs;        // Bat 12/28/2026 - Beginning of reading for the loop
    ImuReading imus[imuCount];
    BarometerReading barometers[barometerCount];
};

struct TiltState {
    math_utils::Quaternion rotation{1, 0, 0, 0};    // Bat 12/31/2026 - Turns rocket directions into earth directions
    math_utils::Vec3 gyroBias{0, 0, 0};             // Bat 12/31/2026 - rad/s, measured on the pad
    float angleRad = 0;                             // Bat 12/31/2026 - Tilt from vertical. Only use it if valid is true
    float gyroErrorRad = 0;                         // Bat 12/31/2026 - How far off the gyro was at the last pad correction
    bool valid = false;
};

struct HeightState {
    float padPressurePa = 0;    // Bat 01/01/2026 - Air pressure on the pad
    float heightM = 0;          // Bat 01/01/2026 - Height above the pad only if valid
    bool isNew = false;         // Bat 01/01/2026 - True only in a loop with a new barometer reading
    bool valid = false;
};

// Bat 01/02/2026 - What the Kalman filter responds with 
struct VerticalState {
    float heightM = 0;          // Bat 01/02/2026 - Height above the pad
    float speedMps = 0;         // Bat 01/02/2026 - Positive is up
    float accelMps2 = 0;        // Bat 01/02/2026 - Positive is up, gravity already removed
    bool valid = false;         // Bat 01/02/2026 - False until the filter runs
};

struct PhaseState {
    Phase phase = Phase::Ground;
    bool launchSuspected = false;   // Bat 01/02/2026 - Accelerometer feels a launch, barometer has not confirmed it yet
    uint64_t liftoffUs = 0;         // Bat 01/02/2026 - These times are 0 until they happen
    uint64_t burnoutUs = 0;
    uint64_t apogeeUs = 0;
    bool valid = false;             // Bat 01/02/2026 - False until the flight state code runs
};

// Bat 12/28/2026 - All of the data in 1 loop
struct AcsContext {
    SensorFrame sensors;
    SensorFrame corrected;  // Bat 12/31/2026 - These are post calibration readings that will be passed into filter
    TiltState tilt;
    HeightState baroHeight;
    VerticalState vertical;
    PhaseState flight;
};