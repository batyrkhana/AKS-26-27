#include "vertical_filters/four_state_filter.h"

// Bat 12/31/2026 - Start at zero and very unsure
void FourStateFilter::reset() {
    for (int row = 0; row < 4; row++) {
        estimate[row] = 0.0;
        for (int col = 0; col < 4; col++) {
            uncertainty[row][col] = 0.0;
        }
    }
    uncertainty[0][0] = 1000.0;
    uncertainty[1][1] = 1000.0;
    uncertainty[2][2] = 10.0;
    uncertainty[3][3] = 4.0;
}

// Bat 12/31/2026 - Only used by the tests
void FourStateFilter::setEstimate(double height, double speed, double accel, double bias) {
    estimate[0] = height;
    estimate[1] = speed;
    estimate[2] = accel;
    estimate[3] = bias;
}

// Bat 12/31/2026 - Move the estimate forward by one loop
void FourStateFilter::predict(double dt, double /*processNoise*/) {
    const double height = estimate[0];
    const double speed = estimate[1];
    const double accel = estimate[2];

    estimate[0] = height + speed * dt + 0.5 * accel * dt * dt;  // Bat 12/31/2026 - Physics motion equations
    estimate[1] = speed + accel * dt;
}

FilterOutput FourStateFilter::output() const {
    FilterOutput result;
    result.height = estimate[0];
    result.speed = estimate[1];
    result.accel = estimate[2];
    result.accelBias = estimate[3];
    return result;
}