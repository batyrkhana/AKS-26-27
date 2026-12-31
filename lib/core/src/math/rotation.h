#pragma once 
#include <cmath>
#include "math/scalar.h"
#include "math/vec3.h"
#include "math/quaternion.h"
#include "math/fast_math.h"

// Bat 12/30/2026 - here is probably the most IMPORTANT RULE that you need to know if you are working on this at some point
// Bat 12/30/2026 - q turns converts rocket directions into earth directions (so in other terms from local to world frame)
// Bat 12/30/2026 - gyro updates are always defined to be q * dq and are not allowed to be dq * q so here order is important
// Bat 12/30/2026 - rocket +Z is out of the nose and earth +Z points upwards
// Bat 12/30/2026 - th ereadings for teh board must already be turned into the directions for the rocket

namespace math_utils{
    // Bat 12/30/2026 - Convert rocket direction to earth direction
    template <typename T>
    constexpr Vec3T<T> BodyToEarth(const QuaternionT<T>& q, const Vec3T<T>& v) {
        const Vec3T<T> axis{q.x, q.y, q.z};
        const Vec3T<T> first = Scale(Cross(axis,v), T(2));
        const Vec3T<T> second = Cross(axis, first);
        return {
            v.x + q.w * first.x + second.x,
            v.y + q.w * first.y + second.y,
            v.z + q.w * first.z + second.z,
        };
    }

    // Bat 12/30/2026 - Extablish UP as seen from the rocket
    template <typename T>
    constexpr Vec3T<T> UpInBody(const QuaternionT<T>& q) {
        return {
            T(2) * (q.x * q.z - q.w * q.y),
            T(2) * (q.y * q.z + q.w * q.x),
            T(1) - T(2) * (q.x * q.x + q.y * q.y),
        };
    }

    // Bat 12/30/2026 - For a height filter only take the upwards part fo the rocket direction
    // Bat 12/30/2026 - For an accelerometer subtract g from this only vertical value
    template <typename T>
    constexpr T UpPart(const QuaternionT<T>& q, const Vec3T<T>& v) {
        return Dot(UpInBody(q), v);
    }

    // Bat 12/30/2026 - The Zenith angle is the tilt from the VERTICAL: you will get to this at some point in your degree basically this is what it is:
    // Bat 12/30/2026 - Here zenith angle is defined as 0 if a rocket is pointing straight up and pi if straight down (I hope we dont get pi often lol)
    template <typename T>
    T ZenithAngle(const QuaternionT<T>& q) {
        return T(2) * std::atan2(std::sqrt(q.x * q.x + q.y * q.y),
                                std::sqrt(q.w * q.w + q.z * q.z));
    }

    // Bat 12/30/2026 - Computing the radian angle between two tilts
    template <typename T>
    T TiltBetween(const QuaternionT<T>& a, const QuaternionT<T>& b) {
        const Vec3T<T> upA = UpInBody(a);
        const Vec3T<T> upB = UpInBody(b);
        return std::atan2(Magnitude(Cross(upA, upB)), Dot(upA, upB));
    }

    // Bat 12/30/2026 - This runs only one time at the beginning of the program in order to figure out which way a rocket leans at launchpad
    template <typename T>
    [[nodiscard]] bool StartingTilt(const Vec3T<T>& accelOnPad, QuaternionT<T>& q) {
        const T length = Magnitude(accelOnPad);
        const T sum = length + accelOnPad.z;
        if (!(length > T(0) && sum > T(0.01) * length)) {
            return false;
        }
        QuaternionT<T> start{sum, accelOnPad.y, -accelOnPad.x, T(0)};
        const T scale = T(1) / std::sqrt(T(2) * length * sum);              // Bat 12/30/2026 - Rescales to len 1 so magnitude is not changed if applied somewhere
        start = {start.w * scale, start.x * scale, start.y * scale, T(0)};  
        if (!CleanUp(start)) {      // Bat 12/30/2026 - Safety check
            return false;
        }
        q = start;
        return true;
    }

    // Bat 12/30/2026 - Here is a calculation of the distance that has been turned since the initial reading, this distance is obtained with teh help of a gyro
    template <typename T>
    [[nodiscard]] bool UpdateFromGyro(QuaternionT<T>& q, const Vec3T<T>& gyro, T dt) {
        if (!(dt > T(0))) {
            return false;
        }

        const Vec3T<T> half = Scale(gyro, T(0.5) * dt);     
        const T halfSquared = MagnitudeSquared(half);

        T cosine;
        T sineOverAngle;
        if (halfSquared < T(0.04)) {
            cosine = T(1) - halfSquared * (T(0.5) - halfSquared * T(1.0 / 24.0));
            sineOverAngle = T(1) - halfSquared * (T(1.0 / 6.0) - halfSquared * T(1.0 / 120.0));
        } else {
            const T angle = std::sqrt(halfSquared);
            T sine;
            FastSinCos(angle, sine, cosine);
            sineOverAngle = sine / angle;
        }

        const QuaternionT<T> turn{cosine,
                                half.x * sineOverAngle,
                                half.y * sineOverAngle,
                                half.z * sineOverAngle};
        QuaternionT<T> next = Multiply(q, turn);            // q * dq
        if (!CleanUp(next)) {       // Bat 12/30/2026 - Safety Check
            return false;
        }
        q = next;
        return true;
    }

} 