#include "attitude.h"
#include <cmath>
#include "constants/physics.h"
#include "math/rotation.h"

// Bat 12/31/2026 - This whole file just keeps track of the lean of the rocket
using namespace math_utils;
using namespace attitudeSettings;

static bool isStill(const Vec3& accel, const Vec3& turn) {
    return std::fabs(Magnitude(accel) - gravityMps2) < stillAccelLimit
        && Magnitude(turn) < stillTurnLimit;
}

void AttitudeTracker::clearPadAverage() {
    accelSum = {0, 0, 0};
    turnSum = {0, 0, 0};
    stillCount = 0;
}

void AttitudeTracker::addPadReading(const Vec3& accel, const Vec3& turn) {
    // Bat 12/31/2026 - Any movement throws the whole average away
    if (!isStill(accel, turn)) {
        clearPadAverage();
        return;
    }
    accelSum = Add(accelSum, accel);
    turnSum = Add(turnSum, turn);
    stillCount++;
    if (stillCount >= padReadings) {
        finishPadAverage();
        clearPadAverage();
    }
}

void AttitudeTracker::finishPadAverage() {
    const float share = 1.0f / stillCount;
    const Vec3 bias = Scale(turnSum, share);
    if (Magnitude(bias) > maxGyroBias) return;

    Quaternion start;
    if (!StartingTilt(Scale(accelSum, share), start)) return;

    // Bat 12/31/2026 - How far off the gyro was before gravity corrected it
    if (tilt.valid) tilt.gyroErrorRad = TiltBetween(tilt.rotation, start);

    tilt.rotation = start;
    tilt.gyroBias = bias;
    tilt.valid = true;
}

void AttitudeTracker::update(const ImuReading& imu, bool onPad) {
    // Bat 12/31/2026 - The sensor stopped working
    if (!imu.worked) {
        tilt.valid = false;
        clearPadAverage();
        return;
    }
    // Bat 12/31/2026 - Never add the same turn twice
    if (!imu.isNew) return;

    const Vec3 accel{imu.accelX, imu.accelY, imu.accelZ};
    const Vec3 turn{imu.turnX, imu.turnY, imu.turnZ};

    // Bat 12/31/2026 - STEP 1. Add the turn since the last reading
    if (tilt.valid) {
        const uint64_t gapUs = imu.timeUs - lastTimeUs;
        const float dt = gapUs * 1e-6f;
        if (gapUs > maxGapUs || !UpdateFromGyro(tilt.rotation, Subtract(turn, tilt.gyroBias), dt)) {
            tilt.valid = false;
            clearPadAverage();
        }
    }
    lastTimeUs = imu.timeUs;

    // Bat 12/31/2026 - STEP 2. On the pad only: gravity gives the tilt, and a still gyro gives its bias
    if (onPad) addPadReading(accel, turn);
    else clearPadAverage();

    // Bat 12/31/2026 - STEP 3. Save the angle
    if (tilt.valid) tilt.angleRad = ZenithAngle(tilt.rotation);
}