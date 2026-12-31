#pragma once 
#include <algorithm>
#include <cmath>

// Bat 12/30/2026 - All of the operations here have built in safe guards to prevent unwanted edgecases from impacting performance
namespace math_utils {

    // Bat 12/30/2026 - Safety: sqrt is 0 for negative or nonnumber
    template <typename T>
    T SafeSqrt(T value) {
        return value > T(0) ? std::sqrt(value) : T(0);
    }

    // Bat 12/30/2026 - Safety: acos niche rounding case
    template <typename T>
    T SafeAcos(T cosine) {
        return std::acos(std::clamp(cosine, T(-1), T(1)));
    }

    // Bat 12/30/2026 - Safety: puts an angle in range of -pi to pi with a nonnumber being 0
    template <typename T>
    T WrapToPi(T angle) {
        if (!std::isfinite(angle)) {
            return T(0);
        }
        return std::remainder(angle, T(6.283185307179586));
    }

    // Bat 12/30/2026 - Safety: this basically picks the middle number so if there are three numbers and one of them is absurd it doesn't impact the rest of the math
    template <typename T>
    T MedianOf3(T a, T b, T c) {
        return std::fmax(std::fmin(a,b), std::fmin(std::fmax(a,b),c));
    }
}