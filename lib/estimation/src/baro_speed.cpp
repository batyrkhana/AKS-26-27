#include "baro_speed.h"
#include <algorithm>
#include <cmath>

// Bat 01/02/2027 - These are the tuning constants
static constexpr double windowS       = 0.35;   // Bat 01/02/2027 - This is a short sliding time window which means that only readings within this (ms) timeframe are included, this makes the estimate responsive to speed changes
static constexpr double minimumSpanS  = 0.18;   // Bat 01/02/2027 - SAFETY GUARDS: Ensures that enough data is spread across enough time
static constexpr int minimumReadings  = 4;
static constexpr double smallestSigma = 4.0;    // Bat 01/02/2027 - Hadcoded bounds on the resported standard deviation uncertainty
static constexpr double largestSigma  = 18.0;   // m/s

void BaroSpeed::add(uint64_t timeUs, double heightM) {
    if (!std::isfinite(heightM)) return;
    timesUs[next] = timeUs;
    heights[next] = heightM;
    next = (next + 1) % maxReadings;
    if (count < maxReadings) count++;
}

bool BaroSpeed::estimate(double heightNoiseM, double& speedMps, double& sigmaMps) const {
    if (count < minimumReadings) return false;

    // Bat 01/02/2027 - Step 1: Collect the readings in a given time window
    const int newest = (next + maxReadings - 1) % maxReadings;
    double ages[maxReadings];
    double used[maxReadings];
    int n = 0;
    double ageSum = 0, heightSum = 0;
    for (int i = 0; i < count; i++) {
        const int spot = (newest + maxReadings - i) % maxReadings;
        const double age = (timesUs[newest] - timesUs[spot]) * 1e-6;
        if (age > windowS) break;
        ages[n] = age;
        used[n] = heights[spot];
        ageSum += age;
        heightSum += heights[spot];
        n++;
    }
    if (n < minimumReadings || ages[n - 1] < minimumSpanS) return false;

    // Bat 01/02/2027 - Step 2: Perform a linear regression, basically fit a straight line
    const double ageMean = ageSum / n;
    const double heightMean = heightSum / n;
    double timeSpread = 0, together = 0;
    for (int i = 0; i < n; i++) {
        const double time = ageMean - ages[i];     
        timeSpread += time * time;
        together += time * (used[i] - heightMean);
    }
    if (timeSpread <= 1e-6) return false;
    speedMps = together / timeSpread;

    // Bat 01/02/2027 - Step 3: Estimate uncertainty, basically noisier heights or a shorter window make the speed less sure
    sigmaMps = std::clamp(heightNoiseM / std::sqrt(timeSpread), smallestSigma, largestSigma);
    return std::isfinite(speedMps) && std::isfinite(sigmaMps);
}
