#pragma once

// Bat 12/31/2026 - Filter.h is in short a set of rules that will be true for any kalman filter, having all of these defintiions for a kalman filter in one place allows to reuse the same format to backtest kalman filters
struct FilterInput {
    double dt = 0.01;
    double verticalAccel = 0.0;
    double height = 0.0;
    bool accelIsNew = false;
    bool heightIsNew = false;
};

// Bat 12/31/2026 - Defines how much to believe each of teh sources
struct FilterTrust {
    double accelNoiseScale = 1.0;
    double baroNoiseScale = 1.0;
    double processNoiseScale = 1.0;
    double baroLimitSigma = 3.5;
};

// Bat 12/31/2026 - What is spit out of a kalman filter (the end result)
struct FilterOutput {
    double height = 0.0;
    double speed = 0.0;
    double accel = 0.0;
    double accelBias = 0.0;
    bool accelUsed = false;
    bool heightUsed = false;
    bool valid = false;
};

// Bat 12/31/2026 - virtual allows each filter to have a different version of this same function 
class VerticalFilter {
    public:
        virtual ~VerticalFilter() = default;

        virtual void reset() = 0 ;
        virtual void step(const FilterInput& input, const FilterTrust& trust) = 0;
        virtual void holdOnPad() = 0;
        virtual bool correctSpeed(double speed, double speedSigma) = 0;
        virtual FilterOutput output() const = 0;
        virtual const char* name() const = 0;
};

// Bat 01/01/2027 - This is the filter we actually fly and it is chosen in vertical_filter.cpp
VerticalFilter& activeFilter();