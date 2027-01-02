#pragma once
#include <stdint.h>

// Bat 01/02/2027 - Holds the vertical speed from the barometer alone
class BaroSpeed {
    public:
        void add(uint64_t timeUs, double heightM);
        // Bat 01/02/2027 - False if there are not enough readings. Sigma = how unsure the speed is
        bool estimate(double heightNoiseM, double& speedMps, double& sigmaMps) const;

    private:
        static constexpr int maxReadings = 64;
        uint64_t timesUs[maxReadings] = {};
        double heights[maxReadings] = {};
        int count = 0;
        int next = 0;      
};
