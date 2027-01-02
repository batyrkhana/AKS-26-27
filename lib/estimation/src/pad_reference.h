#pragma once
#include "acs_context.h"

// Bat 01/01/2026 - Storage for the pad air pressure and conversion to height above pad
class PadReference {
    public:
        void reset() { *this = PadReference{}; }
        void update(const BarometerReading& baro, bool onPad);
        const HeightState& output() const { return height; }

    private:
        HeightState height;
        double padPressure = 0;     // Bat 01/01/2026 - This is put a double due to a significant effect of float rounding on the tiny weather steps
        double startSum = 0;
        int startCount = 0;
        uint64_t lastTimeUs = 0;
};