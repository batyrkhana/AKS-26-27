#pragma once
#include <cmath>
#include "constants/units.h"

#ifdef USE_FAST_MATH
#include <arm_math.h>
#endif

// Bat 12/30/2026 - Here are some faster methods of doing math, i can try to find resources later
namespace math_utils {
    inline void FastSinCos(float angle, float& sine, float& cosine) {
        #ifdef USE_FAST_MATH
            arm_sin_cos_f32(angle * degreesInOneRadian, &sine, &cosine);
        #else
            sine = std::sin(angle);
            cosine = std::cos(angle);
        #endif
    }

    inline void FastSinCos(double angle, double& sine, double& cosine) {
        sine = std::sin(angle);
        cosine = std::cos(angle);
    }
}