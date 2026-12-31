#include "vertical_filters/four_state_filter.h"
#include "settings/estimator.h"
#include <algorithm>
#include <cmath>

// Bat 12/31/2026 - This defines the accelerometer drift over time
static constexpr double biasNoise = 0.05;

// Bat 12/31/2026 - maximum surprise is the maximum of (sensor reading - what the filter expected)
static constexpr double maxSurprise = 250.0;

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
    
    accelUsed = false;
    heightUsed = false;
    hasHeight = false;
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

// Bat 12/31/2026 - Fix the estimate using one sensor reading and return false if the reading is rejected
bool FourStateFilter::correct(const double sees[4], double reading, double noise, double limitSigma) {
    // Bat 12/31/2026 - Step 1: throw out broken numbers
    if (!std::isfinite(reading) || !std::isfinite(noise) || noise <= 0.0) {
        return false;
    }
    const double noiseVariance = noise * noise;

    // Bat 12/31/2026 - Step 2: Figure out how far is the reading from what we expected
    double expected = 0.0;
    for (int i = 0; i < 4; i++) {
        expected += sees[i] * estimate[i];
    }
    double surprise = reading - expected;

    // Bat 12/31/2026 - Step 3: Figure out how big of a surprise would be normal
    double link[4] = {};        // Bat 12/31/2026 - How each estimate is linked to this sensor
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) {
            link[row] += uncertainty[row][col] * sees[col];
        }
    }
    double surpriseVariance = noiseVariance;
    for (int i = 0; i < 4; i++) {
        surpriseVariance += sees[i] * link[i];
    }

    // Bat 12/31/2026 - Step 4: Reject the reading if the reading is too far off (IF THE LIMIT IS 0 then this thing is off)
    if (limitSigma > 0.0 && std::fabs(surprise) > limitSigma * std::sqrt(surpriseVariance)) {
        return false;
    }
    surprise = std::clamp(surprise, -maxSurprise, maxSurprise);

    // Bat 12/31/2026 - Step 5: Move all four estimates
    double gain[4] = {};
    for (int i = 0; i < 4; i++) {
        gain[i] = link[i] / surpriseVariance;
        estimate[i] += gain[i] * surprise;
    }
    shrinkUncertainty(sees, gain, noiseVariance);
    return true;
}

// Bat 12/31/2026 - Every good reading makes the filter more sure
void FourStateFilter::shrinkUncertainty(const double sees[4], const double gain[4], double noiseVariance) {
    // Bat 12/31/2026 - Step 1: Determine how much of the old uncertainty is left
    double keep[4][4] = {};
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) {
            keep[row][col] = (row == col ? 1.0 : 0.0) - gain[row] * sees[col];
        }
    }

    // Bat 12/31/2026 - Step 2: keep x uncertainty
    double halfway[4][4] = {};
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) {
            for (int k = 0; k < 4; k++) {
                halfway[row][col] += keep[row][k] * uncertainty[k][col];
            }
        }
    }

    // Bat 12/31/2026 - Step 3: multiply by keep again with its rows and columns swapped then add the sensor's own noise
    double shrunk[4][4] = {};
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) {
            for (int k = 0; k < 4; k++) {
                shrunk[row][col] += halfway[row][k] * keep[col][k];
            }
            shrunk[row][col] += noiseVariance * gain[row] * gain[col];
        }
    }

    // Bat 12/31/2026 - Step 4: save the shrink uncertainty keeping both halves of the grid equal
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) {
            uncertainty[row][col] = 0.5 * (shrunk[row][col] + shrunk[col][row]);
        }
    }
}

// Bat 12/31/2026 - Accelerometer correction uses the accelerometer real acceleration + bias 
bool FourStateFilter::correctWithAccel(double accel, double noise, double limitSigma) {
    const double sees[4] = {0.0, 0.0, 1.0, 1.0};
    return correct(sees, accel, noise, limitSigma);
}

// Bat 12/31/2026 - Barometer sees only height
bool FourStateFilter::correctWithHeight(double height, double noise, double limitSigma) {
    const double sees[4] = {1.0, 0.0, 0.0, 0.0};
    return correct(sees, height, noise, limitSigma);
}

// Bat 12/31/2026 - This is one full loop of prediction and correction with whatever is new
void FourStateFilter::step(const FilterInput& input, const FilterTrust& trust) {
    accelUsed = false;
    heightUsed = false;
    if (!std::isfinite(input.dt) || input.dt <= 0.0) {
        return;
    }

    predict(input.dt, filterSettings::processNoise * trust.processNoiseScale);

    if (input.accelIsNew) {
        accelUsed = correctWithAccel(input.verticalAccel,
                                     filterSettings::accelNoise * trust.accelNoiseScale,
                                     filterSettings::accelLimitSigma);
    }
    if (input.heightIsNew) {
        heightUsed = correctWithHeight(input.height,
                                       filterSettings::heightNoise * trust.baroNoiseScale,
                                       trust.baroLimitSigma);
    }
    if (heightUsed) {
        hasHeight = true;
    }
}

// Bat 12/31/2026 - ONLY FOR COAST fix the speed using how fast the barometer height is changing
bool FourStateFilter::correctSpeed(double speed, double speedSigma) {
    const double sees[4] = {0.0, 1.0, 0.0, 0.0};
    return correct(sees, speed, speedSigma, filterSettings::speedLimitSigma);
}

// Bat 12/31/2026 - ONLY FOR GROUND communicate to the filter that the height and speed are 0 
void FourStateFilter::holdOnPad() {
    const double seesHeight[4] = {1.0, 0.0, 0.0, 0.0};
    const double seesSpeed[4]  = {0.0, 1.0, 0.0, 0.0};
    correct(seesHeight, 0.0, filterSettings::padHeightNoise, 0.0);
    correct(seesSpeed, 0.0, filterSettings::padSpeedNoise, 0.0);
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

    result.accelUsed = accelUsed;
    result.heightUsed = heightUsed;
    result.valid = hasHeight;
    return result;
}