#pragma once

// Bat 12/30/2026 - Determine on a range of 0 to 1 how much of a new reading to use
// Bat 12/30/2026 - tau is the smoothing time in seconds, if the tau is larger then its smoother but slower
namespace math_utils {
    template <typename T>
    constexpr T SmoothingAlpha(T dt, T tau) {
        if (dt <= T(0) || tau <= T(0)) {
            return T(1);
        }
        return dt / (tau + dt);
    }

    // Bat 12/30/2026 - The following specifically restrains the command to be between low and high bound
    // Bat 12/30/2026 - set the limits from 0 to 100 of the specified bounds and make it so that the tabs couldn't extend past the limits
    template <typename T>
    constexpr T ClampToRange(T value, T low, T high) {
        if (!(value > low)) {
            return low;
        }
        if (value > high) {
            return high;
        }
        return value;
    }

    // Bat 12/30/2026 - Prevent a number from jumping too far in a single step
    template <typename T>
    constexpr T ApplySlewLimit(T previous, T target, T maxStep) {
        if (maxStep <= T(0)) {
            return target;
        }
        const T change = target - previous;     // Bat 12/30/2026 - Remaining distance that is yet to be traversed
        if (change > maxStep) {                 // Bat 12/30/2026 - if too far up you can only go up by the max step
            return previous + maxStep;          
        }
        if (change < -maxStep) {                // Bat 12/30/2026 - if too far down then you can only go down by the max step
            return previous - maxStep;
        }
        return target;
    }
}
