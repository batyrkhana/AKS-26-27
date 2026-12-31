#pragma once
#include <cmath>

// Bat 12/30/2026 - Alright so notation here uses templates, if you are not familiar with templates, in this case they have a T which can beocme a ceraitn type
// Bat 12/30/2026 - In this case there are two types that the T can become, specificlaly float or double 
// Bat 12/30/2026 - constexpr allows the ocmpire to figure out the numbers early given some previous info
namespace math_utils {

// Bat 12/30/2026 - 3D Vector, basically an arrow
template <typename T>
struct Vec3T {
    T x;
    T y;
    T z;
};

using Vec3  =   Vec3T<float>;       // Bat 12/30/2026 - Lower precision
using Vec3d =   Vec3T<double>;      // Bat 12/30/2026 - Higher precision

// Bat 12/30/2026 - Here are basic operations like vector addition, subtraction, multiplication, and so on
template <typename T>
constexpr Vec3T<T> Add(const Vec3T<T>& a, const Vec3T<T>& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}


template <typename T>
constexpr Vec3T<T> Subtract(const Vec3T<T>& a, const Vec3T<T>& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

template <typename T>
constexpr Vec3T<T> Scale(const Vec3T<T>& v, T s) {
    return {v.x * s, v.y * s, v.z * s};
}

// Bat 12/30/2026 - This is a dot product, how much two vectors point in the same direction
template <typename T>
constexpr T Dot(const Vec3T<T>& a, const Vec3T<T>& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Bat 12/30/2026 - finding an orthogonal vector
template <typename T>
constexpr Vec3T<T> Cross(const Vec3T<T>& a, const Vec3T<T>& b) {
    return {a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}

// Bat 12/30/2026 - lengths squared comparison avoids square root computation
template <typename T>
constexpr T MagnitudeSquared(const Vec3T<T>& v) {
    return Dot(v, v);
}

template <typename T>
T Magnitude(const Vec3T<T>& v) {
    return std::sqrt(MagnitudeSquared(v));
}

// Bat 12/30/2026 - Find the normal vector of length one (This is just linear algebra stuff)
template <typename T>
Vec3T<T> Normalize(const Vec3T<T>& v) {
    const T length = Magnitude(v);
    if (!(length > T(0))) {            
        return {T(0), T(0), T(0)};
    }
    return Scale(v, T(1) / length);   
}

}  

