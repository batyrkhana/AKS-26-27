#pragma once
#include <stdint.h>
#include "acs_context.h"
#include "settings/flight_phase.h"

// Bat 01/02/2026 - The only stuff that the flight phase logic is allowed to read during each loop
struct PhaseInput {
    uint64_t timeUs = 0;

    // Bat 01/02/2026 - RAW SENSOR INPUTS, these are used for pre-lauch and liftoff detection
    bool accelIsNew = false;
    double verticalAccelMps2 = 0;   // Bat 01/02/2026 - Gravity removed, so 0 when sitting still
    bool baroIsNew = false;
    double baroHeightM = 0;         // Bat 01/02/2026 - Above the pad

    // Bat 01/02/2026 - FILTERED KALMAN OUTPUTS: these are used post launch 
    bool filterValid = false;
    double heightM = 0;
    double speedMps = 0;
    double accelMps2 = 0;
};

// Bat 01/02/2026 - Check if a certain boolean condition ie FALSE or TRUE has stayed the same for a certain required duration
// Bat 01/02/2026 - Basically this is mainly used for checking if the transition conditions between flight phases are met
class HoldTimer {
    public:
        void reset() { running = false; }
        bool check(bool isTrue, uint64_t timeUs, double holdS);

    private:
        bool running = false;
        uint64_t startUs = 0;
};

// Bat 01/02/2026 - Definition for the only allowed transition order is Ground -> Burn -> Coast -> (Overshoot) -> Descent
// Bat 01/02/2026 - You CANNOT return backward
class FlightPhase {
    public:
        explicit FlightPhase(const PhaseLimits& limits = PhaseLimits{}) : limits(limits) {}
        void update(const PhaseInput& in);
        const PhaseState& output() const { return state; }

    private:
        void checkLiftoff(const PhaseInput& in);
        void checkBurnout(const PhaseInput& in);
        void checkOvershoot(const PhaseInput& in);
        void checkDescent(const PhaseInput& in);
        void updateBaroSpeed(const PhaseInput& in);

        PhaseLimits limits;
        PhaseState state;

        HoldTimer accelHold, baroHold, burnoutHold, overshootHold;

        uint64_t lastAccelUs = 0;

        // Barometer speed on the pad
        double baroSpeedMps = 0;
        double lastBaroHeightM = 0;
        uint64_t lastBaroUs = 0;
        bool hasBaro = false;
};