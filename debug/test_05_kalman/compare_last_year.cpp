// K7: runs our filter next to last year's on the same made-up flights. They must match exactly.
// Both sides use the numbers in estimator.h, so this still works after those are tuned.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string.h>

// Lets this test read last year's uncertainty grid, which is private. Only ever do this in a test
#define private public
#include "last_year/kalman_filters.h"
#undef private

#include "settings/estimator.h"
#include "vertical_filters/four_state_filter.h"

static long differences = 0;

static void compare(const char* name, double ours, double lastYear, int flight, double time) {
    if (ours == lastYear) {
        return;
    }
    if (differences == 0) {
        std::printf("First difference: %s in flight %d at %.2f s: ours %.12g, last year %.12g\n",
                    name, flight, time, ours, lastYear);
    }
    differences++;
}

int main() {
    enum Stage { pad, burn, coast };
    // Last year's trust for each stage: acceleration, barometer, process
    const double scales[3][3] = {{0.85, 0.75, 0.4}, {2.2, 3.0, 2.5}, {1.0, 1.0, 1.0}};
    const char* estimateNames[4] = {"height", "speed", "accel", "bias"};
    constexpr int flights = 100;
    constexpr int loopsPerFlight = 1500;
    constexpr double dt = 0.01;

    std::mt19937 random(1);     // Same seed every run, so the result never changes
    std::normal_distribution<double> noise(0.0, 1.0);
    long used = 0;
    long rejected = 0;

    for (int flight = 0; flight < flights; flight++) {
        FourStateFilter ours;
        KalmanFilterAccelAlt lastYear;
        double trueHeight = 0.0;
        double trueSpeed = 0.0;

        for (int loop = 0; loop < loopsPerFlight; loop++) {
            // The made-up flight: 5 s on the pad, 3 s burn, then coast
            const double time = loop * dt;
            const Stage stage = time < 5.0 ? pad : time < 8.0 ? burn : coast;
            double trueAccel = 0.0;
            if (stage == burn) {
                trueAccel = 90.0;
            } else if (stage == coast) {
                trueAccel = -9.8 - 0.0008 * trueSpeed * std::fabs(trueSpeed);
            }
            trueSpeed += trueAccel * dt;
            trueHeight += trueSpeed * dt;

            // Sensor readings with noise, a bias, missing readings, spikes and NaN
            FilterInput input;
            input.dt = dt;
            input.verticalAccel = trueAccel + 0.3 + 0.7 * noise(random);
            input.height = trueHeight + noise(random);
            input.accelIsNew = loop % 11 != 0;
            input.heightIsNew = loop % 2 == 1;
            if (loop % 97 == 0) input.verticalAccel = 1000.0;
            if (loop % 113 == 0) input.height = NAN;
            if (loop % 131 == 0) input.height += 400.0;

            FilterTrust trust;
            trust.accelNoiseScale = scales[stage][0];
            trust.baroNoiseScale = scales[stage][1];
            trust.processNoiseScale = scales[stage][2];
            trust.baroLimitSigma = (loop / 50) % 7 == 0 ? 2.5 : 3.5;

            // Ours
            ours.step(input, trust);

            // Last year's
            bool oldAccelUsed = false;
            bool oldHeightUsed = false;
            lastYear.SetMeasurementSigmas(filterSettings::accelNoise * trust.accelNoiseScale,
                                          filterSettings::heightNoise * trust.baroNoiseScale);
            lastYear.Predict(dt, filterSettings::processNoise * trust.processNoiseScale);
            if (input.accelIsNew) {
                oldAccelUsed = lastYear.UpdateAccelOnly(input.verticalAccel, filterSettings::accelLimitSigma);
            }
            if (input.heightIsNew) {
                oldHeightUsed = lastYear.UpdateAltitudeOnly(input.height, 1.0, trust.baroLimitSigma);
            }

            compare("accel used", ours.output().accelUsed, oldAccelUsed, flight, time);
            compare("height used", ours.output().heightUsed, oldHeightUsed, flight, time);
            used += oldAccelUsed + oldHeightUsed;
            rejected += (input.accelIsNew && !oldAccelUsed) + (input.heightIsNew && !oldHeightUsed);

            if (stage == pad) {
                ours.holdOnPad();
                lastYear.ApplyGroundConstraints(filterSettings::padHeightNoise, filterSettings::padSpeedNoise);
            } else if (stage == coast) {
                const double baroSpeed = trueSpeed + 4.0 * noise(random);
                const bool oursUsed = ours.correctSpeed(baroSpeed, 5.0);
                const bool oldUsed = lastYear.UpdateVelocityOnly(baroSpeed, 5.0, filterSettings::speedLimitSigma);
                compare("speed used", oursUsed, oldUsed, flight, time);
            }

            const FilterOutput result = ours.output();
            const double estimates[4] = {result.height, result.speed, result.accel, result.accelBias};
            for (int row = 0; row < 4; row++) {
                compare(estimateNames[row], estimates[row], lastYear.state_[row], flight, time);
                for (int col = 0; col < 4; col++) {
                    compare("uncertainty", ours.uncertaintyAt(row, col), lastYear.covariance_[row][col], flight, time);
                }
            }
        }
    }

    std::printf("%s  %d loops: %ld differences\n", differences == 0 ? "PASS" : "FAIL",
                flights * loopsPerFlight, differences);
    std::printf("Readings used: %ld, rejected: %ld\n", used, rejected);
    return differences == 0 ? 0 : 1;
}
