#include "flight_phase.h"
#include <cmath>

// Bat 01/02/2026 - STEP 1: Convert microseconds to seconds
static double secondsBetween(uint64_t startUs, uint64_t endUs) {
    return (endUs - startUs) * 1e-6;
}

// Bat 01/02/2026 - STEP 2: Begin the hold so that later if this timer is more than threshold switch occurs
bool HoldTimer::check(bool isTrue, uint64_t timeUs, double holdS) {
    if (!isTrue) {
        running = false;            // One bad reading starts the wait over
        return false;
    }
    if (!running) {
        running = true;
        startUs = timeUs;
    }
    return secondsBetween(startUs, timeUs) >= holdS;
}

// Bat 01/02/2026 - STEP 3: Advance flight phase state machine
void FlightPhase::update(const PhaseInput& in) {
    // Bat 01/02/2026 - STEP 3.1: Check for liftoff using raw barometric sensor readings ONLY ON GROUND
    if (state.phase == Phase::Ground) checkLiftoff(in);

    // Bat 01/02/2026 - STEP 3.2: Check for filter validity, if the vilter is not valid then the burnout hold and overshoot hold are reset and the current phase is maintained
    if (!in.filterValid) {
        burnoutHold.reset();
        overshootHold.reset();
        return;
    }
    if (state.phase == Phase::Burn)  checkBurnout(in);
    if (state.phase == Phase::Coast) checkOvershoot(in);
    if (state.phase == Phase::Coast || state.phase == Phase::Overshoot) checkDescent(in);
}

// Bat 01/02/2026 - STEP 4: Compute a lightly smoothed vertical speed, to determine how fast teh barometer height is changing. 

void FlightPhase::updateBaroSpeed(const PhaseInput& in) {
    if (hasBaro && in.timeUs > lastBaroUs) {        const double dt = secondsBetween(lastBaroUs, in.timeUs);
        const double rawSpeed = (in.baroHeightM - lastBaroHeightM) / dt;
        const double part = 1.0 - std::exp(-dt / limits.baroSpeedSmoothS);
        baroSpeedMps += part * (rawSpeed - baroSpeedMps);
    }
    lastBaroHeightM = in.baroHeightM;
    lastBaroUs = in.timeUs;
    hasBaro = true;
}

// Bat 01/02/2026 - STEP 5: Check for ground to burn transition with the help of 2 sensors: a accelerometer and a barometer, the fallback is using only barometer but it is mushc stricter values
void FlightPhase::checkLiftoff(const PhaseInput& in) {
    const bool accelOk = in.accelIsNew && std::isfinite(in.verticalAccelMps2);
    const bool baroOk  = in.baroIsNew && std::isfinite(in.baroHeightM);

    // Bat 01/02/2026 - STEP 5.1: Check if the accelerometer detected a launch
    if (accelOk) {
        lastAccelUs = in.timeUs;
        const bool pushing = in.verticalAccelMps2 > limits.liftoffAccelMps2;
        const bool longEnough = accelHold.check(pushing, in.timeUs, limits.liftoffHoldS);
        if (longEnough && !state.launchSuspected) {
            state.launchSuspected = true;
            state.liftoffUs = in.timeUs;
        }
        if (!pushing) state.launchSuspected = false;    // Bat 01/02/2026 - False trigger
    } else if (state.launchSuspected
               && secondsBetween(lastAccelUs, in.timeUs) > limits.suspectTimeoutS) {
        state.launchSuspected = false;      // Bat 01/02/2026 - FAILSAFE: If a sensor is dead this is the failsafe to make sure that the detection process can continue
        accelHold.reset();
    }
    if (!baroOk) return;

    // Bat 01/02/2026 - STEP 5.2: Check is the barometer detected a launch 
    updateBaroSpeed(in);
    const bool high = in.baroHeightM > limits.liftoffHeightM;
    const bool fast = baroSpeedMps > limits.liftoffSpeedMps;
    const bool baroSure = baroHold.check(high && fast, in.timeUs, limits.baroLiftoffHoldS);

    // Bat 01/02/2026 - STEP 5.3: Make a decision and conditionally transition to next phase
    if (state.launchSuspected && (high || fast)) {
        state.phase = Phase::Burn;
    } else if (baroSure) {
        state.phase = Phase::Burn;
        state.liftoffUs = in.timeUs;
    }
}

// Bat 01/02/2026 - STEP 6: Detect a burn to coast transition
void FlightPhase::checkBurnout(const PhaseInput& in) {
    const bool motorLooksOff =
        secondsBetween(state.liftoffUs, in.timeUs) >= limits.minimumBurnS
        && in.accelMps2 < limits.burnoutAccelMps2       // Bat 01/02/2026 - No thrust
        && in.speedMps > limits.burnoutSpeedMps;        // Bat 01/02/2026 - Rocket continues to still move upward

    // Bat 01/02/2026 - If transition conditions are met, conditionally transition to coast
    if (burnoutHold.check(motorLooksOff, in.timeUs, limits.burnoutHoldS)) {
        state.phase = Phase::Coast;
        state.burnoutUs = in.timeUs;
    }
}

// Bat 01/02/2026 - STEP 7: IMPORTANT OVERSHOOT MEANS THAT THE FLIGHT VEHICLE AREADY HAS PASSED THE TARGET, this doesn't mean that IT IS PREDICTED TO BE. this is the state that APOGEE is already higher than we declared, overshoot is BAD
void FlightPhase::checkOvershoot(const PhaseInput& in) {
    const bool aboveTarget =
        in.heightM >= limits.targetM && in.accelMps2 < limits.burnoutAccelMps2;

    if (overshootHold.check(aboveTarget, in.timeUs, limits.overshootHoldS)) {
        state.phase = Phase::Overshoot;
    }
}

// Bat 01/02/2026 - STEP 8: Detect a transition from (coast OR overshoot) to descent 

void FlightPhase::checkDescent(const PhaseInput& in) {
    if (in.speedMps <= 0 && in.accelMps2 < 0) {
        state.phase = Phase::Descent;
        state.apogeeUs = in.timeUs;
    }
}