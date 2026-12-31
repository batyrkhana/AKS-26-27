#pragma once
#include "vertical_filter.h"
// Bat 12/31/2026 - Kalman filter tracker for height, speed, acceleratio and accelerometer bias

class FourStateFilter {
    public:
        void reset();
        void setEstimate(double height, double speed, double accel, double bias);
        void predict(double dt, double processNoise);
        bool correctWithAccel(double accel, double noise, double limitSigma);
        bool correctWithHeight(double height, double noise, double limitSigma);
        FilterOutput output() const;
        double uncertaintyAt(int row, int col) const;   // Bat 12/31/2026 - used for testing

    private:
        void growUncertainty(double dt, double processNoise);
        bool correct(const double sees[4], double reading, double noise, double limitSigma);
        void shrinkUncertainty(const double sees[4], const double gain[4], double noiseVariance);
        double estimate[4] = {};            // Bat 12/31/2026 - Height, speed, acceleration, bias
        double uncertainty[4][4] = {};      // Bat 12/31/2026 - How unsure the filter is about each one
};