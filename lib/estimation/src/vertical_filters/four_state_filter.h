#pragma once
#include "vertical_filter.h"
// Bat 12/31/2026 - Kalman filter tracker for height, speed, acceleratio and accelerometer bias

class FourStateFilter : public VerticalFilter {
    public:
        FourStateFilter() { reset(); }      // Bat 12/31/2026 - Always start very unsure

        // Bat 12/31/2026 - Every filter must have these
        void reset() override;
        void step(const FilterInput& input, const FilterTrust& trust) override;
        void holdOnPad() override;
        bool correctSpeed(double speed, double speedSigma) override;
        FilterOutput output() const override;
        const char* name() const override { return "four state"; }

        // Bat 12/31/2026 - The following pieces are public so that they can be tested and are used by step() function
        void setEstimate(double height, double speed, double accel, double bias);
        void predict(double dt, double processNoise);
        bool correctWithAccel(double accel, double noise, double limitSigma);
        bool correctWithHeight(double height, double noise, double limitSigma);
        double uncertaintyAt(int row, int col) const;

    private:
        void growUncertainty(double dt, double processNoise);
        bool correct(const double sees[4], double reading, double noise, double limitSigma);
        void shrinkUncertainty(const double sees[4], const double gain[4], double noiseVariance);

        bool accelUsed = false;             // Bat 12/31/2026 - Used in the latest loop
        bool heightUsed = false;            // Bat 12/31/2026 - Used in the latest loop
        bool hasHeight = false;             // Bat 12/31/2026 - Check if height was ever used 
        double estimate[4] = {};            // Bat 12/31/2026 - Height, speed, acceleration, bias
        double uncertainty[4][4] = {};      // Bat 12/31/2026 - How unsure the filter is about each one
};