#pragma once
#include "acs_context.h"

// Bat 12/31/2026 - Tracks the tilt of ONE IMU. Prerequisites are calibrated readings and board converted to rocket frame
class AttitudeTracker {
    public:
        void reset() { *this = AttitudeTracker{}; }
        void update(const ImuReading& imu, bool onPad);
        const TiltState& output() const { return tilt; }

    private:
        TiltState tilt;
        uint64_t lastTimeUs = 0;

        // Sums for the pad average
        math_utils::Vec3 accelSum{0, 0, 0};
        math_utils::Vec3 turnSum{0, 0, 0};
        int stillCount = 0;

        void clearPadAverage();
        void addPadReading(const math_utils::Vec3& accel, const math_utils::Vec3& turn);
        void finishPadAverage();
};