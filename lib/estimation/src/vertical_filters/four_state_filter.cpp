#include "vertical_filters/four_state_filter.h"

// Bat 12/31/2026 - This defines the accelerometer drift over time
static constexpr double biasNoise = 0.05;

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
void FourStateFilter::predict(double dt, double processNoise) {
    const double height = estimate[0];
    const double speed = estimate[1];
    const double accel = estimate[2];
    const double halfDtSquared = 0.5 * dt * dt;

    estimate[0] = height + dt * speed + halfDtSquared * accel;
    estimate[1] = speed + dt * accel;

    growUncertainty(dt, processNoise);
}

// Bat 12/31/2026 - This defines the uncertainty of the filter, with each successive prediction, there is less certainty for the filter
void FourStateFilter::growUncertainty(double dt, double processNoise) {
    const double halfDtSquared = 0.5 * dt * dt;

    // Bat 12/31/2026 - Step 0: Establish the equations for motion as a grid with a new number being in each row
    const double motion[4][4] = {
        {1.0, dt,  halfDtSquared, 0.0},     // Bat 12/31/2026 - Height
        {0.0, 1.0, dt,            0.0},     // Bat 12/31/2026 - Speed
        {0.0, 0.0, 1.0,           0.0},     // Bat 12/31/2026 - Acceleration
        {0.0, 0.0, 0.0,           1.0},     // Bat 12/31/2026 - Bias
    };

    // Bat 12/31/2026 - Step 1: Multiply motion x uncertainty
    double halfway[4][4] = {};
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) {
            for (int k = 0; k < 4; k++) {
                halfway[row][col] += motion[row][k] * uncertainty[k][col];
            }
        }
    }

    // Bat 12/31/2026 - Step 2: Multiply by motion again, with its rows and columns swapped
    double grown[4][4] = {};
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) {
            for (int k = 0; k < 4; k++) {
                grown[row][col] += halfway[row][k] * motion[col][k];
            }
        }
    }

    // Bat 12/31/2026 - Step 3: add doubt to account for the real acceleration changing between loops
    const double accelVariance = processNoise * processNoise;
    const double accelEffect[4] = {halfDtSquared, dt, 1.0, 0.0};
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) {
            grown[row][col] += accelVariance * accelEffect[row] * accelEffect[col];
        }
    }
    grown[3][3] += biasNoise * biasNoise * dt;

    // Bat 12/31/2026 - Step 4: save the filter uncertainty keeping both halves of the grid equal
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) {
            uncertainty[row][col] = 0.5 * (grown[row][col] + grown[col][row]);
        }
    }
}

double FourStateFilter::uncertaintyAt(int row, int col) const {
    return uncertainty[row][col];
}

FilterOutput FourStateFilter::output() const {
    FilterOutput result;
    result.height = estimate[0];
    result.speed = estimate[1];
    result.accel = estimate[2];
    result.accelBias = estimate[3];
    return result;
}