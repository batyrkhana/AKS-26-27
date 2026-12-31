#pragma once
#include "phase.h"
#include "vertical_filter.h"

// Bat 12/31/2026 - Determine how much each sensor must be trusted at each flight phase. If the number is bigger then it means to trust it less 
inline FilterTrust trustFor(Phase phase, bool tabsMoving) {
    FilterTrust trust;      // Bat 12/31/2026 - Starts at 1.0 for everything

    switch (phase) {
        case Phase::Ground:
            trust.accelNoiseScale   = 0.85;
            trust.baroNoiseScale    = 0.75;
            trust.processNoiseScale = 0.4;
            break;
        case Phase::Burn:
            trust.accelNoiseScale   = 2.2;
            trust.baroNoiseScale    = 3.0;
            trust.processNoiseScale = 2.5;
            break;
        case Phase::Descent:
            trust.accelNoiseScale   = 1.2;
            trust.processNoiseScale = 1.2;
            break;
        case Phase::Coast:
        case Phase::Overshoot:
            break;          // Bat 12/31/2026 - Keep the normal 1.0
    }

    // Bat 12/31/2026 - Trust the barometer less when moving tabs (I need to check what the settings gotta be here)
    if (tabsMoving) {
        trust.baroNoiseScale *= 3.0;
        trust.baroLimitSigma = 2.5;
    }
    return trust;
}