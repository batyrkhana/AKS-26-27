#include "estimation.h"
#include <algorithm>
#include <cmath>
#include "constants/physics.h"
#include "math/rotation.h"
#include "settings/estimator.h"
#include "trust_table.h"

// With no readings for this long, the filter is only guessing
static constexpr uint64_t maxQuietUs = 500000;              // 0.5 s
// The pressure is still settling right after burnout
static constexpr uint64_t waitAfterBurnoutUs = 200000;      // 0.2 s

bool verticalAccelFrom(const AcsContext& data, double& accelMps2) {
    const ImuReading& imu = data.corrected.imus[attitudeSettings::imuUsed];
    if (!imu.worked || !imu.isNew || !data.tilt.valid) return false;

    const math_utils::Vec3 accel{imu.accelX, imu.accelY, imu.accelZ};
    accelMps2 = math_utils::UpPart(data.tilt.rotation, accel) - gravityMps2;
    return std::isfinite(accelMps2);
}

// Bat 01/02/2027 - Without motor, the speed of the barometer is good enough to correct kalman filter
void Estimator::correctSpeedInCoast(const AcsContext& data, double baroNoiseScale) {
    const Phase phase = data.flight.phase;
    if (phase != Phase::Coast && phase != Phase::Overshoot) return;
    if (data.sensors.timeUs - data.flight.burnoutUs < waitAfterBurnoutUs) return;

    const double heightNoise = filterSettings::heightNoise * std::max(1.0, baroNoiseScale);
    double speed = 0, sigma = 0;
    if (baroSpeed.estimate(heightNoise, speed, sigma)) filter.correctSpeed(speed, sigma);
}

void Estimator::update(const AcsContext& data, bool onPad) {
    const uint64_t nowUs = data.sensors.timeUs;
    if (lastLoopUs == 0) {              
        lastLoopUs = nowUs;
        return;
    }

    // Bat 01/02/2027 - PART 1: obtain the readings for the loop
    FilterInput input;
    input.dt = (nowUs - lastLoopUs) * 1e-6;
    lastLoopUs = nowUs;
    input.accelIsNew = verticalAccelFrom(data, input.verticalAccel);
    input.heightIsNew = data.baroHeight.valid && data.baroHeight.isNew;
    input.height = data.baroHeight.heightM;
    if (input.accelIsNew || input.heightIsNew) lastReadingUs = nowUs;

    // Bat 01/02/2027 - PART 2: The filter must be run with the trust for the current phase (GO TO TRUST TABLE)
    const bool tabsMoving = false;      // Bat 01/02/2027 - LATER: use the real tab movement
    const FilterTrust trust = trustFor(data.flight.phase, tabsMoving);
    filter.step(input, trust);
    if (onPad) filter.holdOnPad();      // Bat 01/02/2027 - On the pad, height and speed are 0
    if (input.heightIsNew) {
        baroSpeed.add(nowUs, input.height);
        correctSpeedInCoast(data, trust.baroNoiseScale);
    }

    // Bat 01/02/2027 - PART 3: Save the output of the filter and give use a bad number
    const FilterOutput result = filter.output();
    vertical.heightM   = static_cast<float>(result.height);
    vertical.speedMps  = static_cast<float>(result.speed);
    vertical.accelMps2 = static_cast<float>(result.accel);
    vertical.valid = result.valid
        && nowUs - lastReadingUs <= maxQuietUs
        && std::isfinite(vertical.heightM)
        && std::isfinite(vertical.speedMps)
        && std::isfinite(vertical.accelMps2);
}
