#pragma once
#include "vertical_filter.h"
// Bat 12/31/2026 - Kalman filter tracker for height, speed, acceleratio and accelerometer bias

class FourStateFilter {
    public:
        void reset();
        void setEstimate(double height, double speed, double accel, double bias);
        void predict(double dt, double processNoise);
        FilterOutput output() const;

    private:
        double estimate[4] = {};            // Height, speed, acceleration, bias
        double uncertainty[4][4] = {};      // How unsure the filter is about each one
};