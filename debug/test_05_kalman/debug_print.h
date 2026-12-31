#pragma once
#include <cmath>
#include <cstdio>

inline int failedChecks = 0;

// Bat 12/31/2026 - Checks the filters number using a tolerance compared to the right number
inline void checkClose(const char* name, double actual, double expected, double tolerance) {
    const bool passed = std::fabs(actual - expected) <= tolerance;
    std::printf("%s  %s: got %.6f, expected %.6f\n", passed ? "PASS" : "FAIL", name, actual, expected);
    if (!passed) {
        failedChecks++;
    }
}