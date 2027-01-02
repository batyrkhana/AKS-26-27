#pragma once
#include <stdint.h>
#include "acs_context.h"
#include "baro_speed.h"
#include "vertical_filter.h"

// Bat 01/02/2027 - Upward acceleration with gravity removed. This results to false if there is no new reading or tilt is not ready
bool verticalAccelFrom(const AcsContext& data, double& accelMps2);

// Bat 01/02/2027 - Prepares the readings, runs the Kalman filter once per loop and saves result
class Estimator {
    public:
        explicit Estimator(VerticalFilter& filter) : filter(filter) {}
        void update(const AcsContext& data, bool onPad);
        const VerticalState& output() const { return vertical; }

    private:
        void correctSpeedInCoast(const AcsContext& data, double baroNoiseScale);

        VerticalFilter& filter;
        BaroSpeed baroSpeed;
        VerticalState vertical;
        uint64_t lastLoopUs = 0;
        uint64_t lastReadingUs = 0;
};
