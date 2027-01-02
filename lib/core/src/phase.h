#pragma once
#include <stdint.h>

// Bat 12/31/2026 - All flight phases in order
// Bat 12/31/2026 - This is meant to be in core becaseu filter, flight states, logger, and allof the safety code will be referencing it
enum class Phase : uint8_t { Ground, Burn, Coast, Overshoot, Descent };
inline const char* phaseName(Phase phase) {
    switch (phase) {
        case Phase::Ground:    return "Ground";
        case Phase::Burn:      return "Burn";
        case Phase::Coast:     return "Coast";
        case Phase::Overshoot: return "Overshoot";
        case Phase::Descent:   return "Descent";
    }
    return "?";
}