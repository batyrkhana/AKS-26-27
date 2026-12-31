#pragma once
#include <algorithm>
#include <cmath>

// Bat 12/30/2026 - What the rotation does: the rotation always turns the directions for the rocket inot the earth directions

namespace math_utils {
    // Bat 12/30/2026 - Quaternion math here. Let me give you like a quick breakdown so its like easier for you to maitain it later:
    // Bat 12/30/2026 - What this thing code does it store the rotation as a set of four numbers with the rotation being w,x,y,z
    // Bat 12/30/2026 - For a rotation to be used it is always applied having a length of 1 to prevent rescaling problems

    template <typename T>
    struct QuaternionT {
        T w;
        T x;
        T y;
        T z;
    };

    // Bat 12/30/2026 - Setting up templates expressed as T so that precision can be accounted for in calcuations if somehting needs to be more rpecise later down the line
    using Quaternion    =   QuaternionT<float>;
    using Quaterniond   =   QuaternionT<double>;

    // Bat 12/30/2026 - Gives how much the rotation is similar in one direction
    template <typename T>
    constexpr T Dot(const QuaternionT<T>& a, const QuaternionT<T>&b) {
        return a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
    }

    // Bat 12/30/2026 - Apply a rotation
    template <typename T>
    constexpr QuaternionT<T> Multiply(const QuaternionT<T>& a, const QuaternionT<T>& b) {
        return {
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, 
            a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, 
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, 
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        };
    }

    // Bat 12/30/2026 - Obtain a rotation that is exactly opposite
    template <typename T>
    constexpr QuaternionT<T> Inverse(const QuaternionT<T>& q) {
        return {q.w, -q.x, -q.y, -q.z};
    }

    // Bat 12/30/2026 - This part just rejects bad numbers and is meant to maintain the length at 1 (again to prevent scaling)
    // Bat 12/30/2026 - CleanUp is supposed to give True if the output is good and False if it is not
    template <typename T>
    [[nodiscard]] bool CleanUp(QuaternionT<T>& q) {                 // Bat 12/30/2026 - nodiscard is a built in c++ feature that makes the compiler output a warning if the output of a function is ignored 
        const T lengthSquared = Dot(q,q);
        if (!(lengthSquared >= T(0.5) && lengthSquared <= T(2))) {  // Bat 12/30/2026 - these are the bounds for what is considered to be good data
            return false;
        }

        const T error = lengthSquared - T(1);                       // Bat 12/30/2026 - error calculation for how off the rotation is 
        const bool nearOne = error > T(-0.001) && error < T(0.001);
        const T scale = nearOne ? T(1.5) - T(0.5) * lengthSquared   // Bat 12/30/2026 - if the length is near one then it computes the top portion of the line
                                : T(1) / std::sqrt(lengthSquared);  // Bat 12/30/2026 - if the length is not near one then this bottom portion is executed
        q = {q.w * scale, q.x * scale, q.y * scale, q.z * scale};   // Bat 12/30/2026 - scaling to prevent direction change
        return true;
    }

    // Bat 12/30/2026 - Sets the length as 1
    template <typename T>
    QuaternionT<T> Normalize(const QuaternionT<T>& q) {
        const T length = std::sqrt(Dot(q,q));
        if (!(length > T(0))) {
            return {T(1), T(0), T(0), T(0)};
        }
        const T scale = T(1) / length;
        return {q.w * scale, q.x * scale, q.y * scale, q.z * scale};
    }

    // Bat 12/30/2026 - Slerp is short for spherical linear interpolation and what it does is rotate between two rotations and smoothly turns along the shortest path
    // Bat 12/30/2026 - you would usually use slerp if you want to mix the tilt from two IMUs and set like weights for how much to trust each imu for the mix
    // Bat 12/30/2026 - always run CleanUp so that the imputs are checked at the beginning
    template <typename T>
    QuaternionT<T> Slerp(const QuaternionT<T>& a, const QuaternionT<T>& b , T t) {
        if (!(t>T(0))) return a;
        if (t >= T(1)) return b;

        // Bat 12/30/2026 - Shortest path that can be taken
        T cosHalfAngle = Dot(a,b);
        QuaternionT<T> end = b;
        if (cosHalfAngle < T(0)) {
            end = {-b.w, -b.x, -b.y, -b.z};
            cosHalfAngle = -cosHalfAngle;
        }

        // Bat 12/30/2026 - The weights define how much of each rotation is to be used
        T weightA = T(1) - t;
        T weightB = t;

        // Bat 12/30/2026 - The following code is for curve corrections
        if (cosHalfAngle <= T(0.9995)) {
            const T halfAngle = std::acos(std::min(cosHalfAngle, T(1)));    // Bat 12/30/2026 - acos converts dot to an angle
            const T sinHalfAngle = std::sin(halfAngle);                     // Bat 12/30/2026 - sin adjusts weights so that the ball sphere is followed
            weightA = std::sin((T(1) - t) * halfAngle) / sinHalfAngle;
            weightB = std::sin(t * halfAngle) / sinHalfAngle;
        }

        return Normalize(QuaternionT<T> {
            weightA * a.w + weightB * end.w, 
            weightA * a.x + weightB * end.x, 
            weightA * a.y + weightB * end.y, 
            weightA * a.z + weightB * end.z,
        });
    }

}