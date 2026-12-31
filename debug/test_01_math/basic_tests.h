#pragma once
#include <unity.h>
#include <cmath>
#include "constants/physics.h"
#include "constants/units.h"
#include "math/fast_math.h"
#include "math/filters.h"
#include "math/scalar.h"
#include "math/vec3.h"

using namespace math_utils;

static float radians(float degrees) { return degrees / degreesInOneRadian; }

static void checkVector(float x, float y, float z, const Vec3& got) {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, x, got.x);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, y, got.y);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, z, got.z);
}

// ---------- Vectors ----------
static void test_vector_add_subtract_scale() {
    const Vec3 a{1, 2, 3};
    const Vec3 b{4, 6, 8};
    checkVector(5, 8, 11, Add(a, b));
    checkVector(3, 4, 5, Subtract(b, a));
    checkVector(2, 4, 6, Scale(a, 2.0f));
}

static void test_vector_dot() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 32, Dot(Vec3{1, 2, 3}, Vec3{4, 5, 6}));
}

// Right-hand rule. A wrong sign here makes every rotation turn the wrong way.
static void test_vector_cross() {
    checkVector(0, 0, 1, Cross(Vec3{1, 0, 0}, Vec3{0, 1, 0}));
    checkVector(0, 0, -1, Cross(Vec3{0, 1, 0}, Vec3{1, 0, 0}));
    checkVector(-3, 6, -3, Cross(Vec3{1, 2, 3}, Vec3{4, 5, 6}));
}

static void test_vector_length() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 49, MagnitudeSquared(Vec3{2, 3, 6}));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 7, Magnitude(Vec3{2, 3, 6}));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 7, float(Magnitude(Vec3d{2, 3, 6})));
}

static void test_vector_normalize() {
    checkVector(0.6f, 0, 0.8f, Normalize(Vec3{3, 0, 4}));
}

static void test_vector_normalize_bad_input_gives_zero() {
    checkVector(0, 0, 0, Normalize(Vec3{0, 0, 0}));
    checkVector(0, 0, 0, Normalize(Vec3{NAN, 1, 0}));
}

// ---------- Safe functions ----------
static void test_safe_sqrt() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 3, SafeSqrt(9.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0, SafeSqrt(-1.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0, SafeSqrt(float(NAN)));
}

// Rounding can give 1.0001, and a normal acos would return "not a number".
static void test_safe_acos() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, radians(60), SafeAcos(0.5f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0, SafeAcos(1.0001f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, radians(180), SafeAcos(-1.0001f));
}

static void test_wrap_to_pi() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, radians(90), WrapToPi(radians(90)));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, radians(-170), WrapToPi(radians(190)));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, radians(170), WrapToPi(radians(-190)));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, radians(10), WrapToPi(radians(730)));
}

static void test_wrap_to_pi_bad_input_gives_zero() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0, WrapToPi(float(NAN)));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0, WrapToPi(float(INFINITY)));
}

static void test_median_every_order() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2, MedianOf3(1.0f, 2.0f, 3.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2, MedianOf3(1.0f, 3.0f, 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2, MedianOf3(2.0f, 1.0f, 3.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2, MedianOf3(2.0f, 3.0f, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2, MedianOf3(3.0f, 1.0f, 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2, MedianOf3(3.0f, 2.0f, 1.0f));
}

// One broken sensor must not change the answer much.
static void test_median_ignores_one_bad_sensor() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 101, MedianOf3(100.0f, 9999.0f, 101.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.51f, 100.5f, MedianOf3(float(NAN), 100.0f, 101.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.51f, 100.5f, MedianOf3(100.0f, float(NAN), 101.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.51f, 100.5f, MedianOf3(100.0f, 101.0f, float(NAN)));
}

// ---------- Filters ----------
static void test_smoothing_amount() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.1f, SmoothingAlpha(0.01f, 0.09f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1, SmoothingAlpha(0.01f, 0.0f));  // No smoothing
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1, SmoothingAlpha(0.0f, 0.09f));
}

static void test_clamp() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0, ClampToRange(-20.0f, 0.0f, 100.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 50, ClampToRange(50.0f, 0.0f, 100.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 100, ClampToRange(150.0f, 0.0f, 100.0f));
}

// This protects the tabs: a broken command must mean "closed".
static void test_clamp_bad_input() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0, ClampToRange(float(NAN), 0.0f, 100.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 100, ClampToRange(float(INFINITY), 0.0f, 100.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0, ClampToRange(float(-INFINITY), 0.0f, 100.0f));
}

static void test_slew_limit() {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 15, ApplySlewLimit(10.0f, 80.0f, 5.0f));   // Too far up
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 5, ApplySlewLimit(10.0f, -80.0f, 5.0f));   // Too far down
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 12, ApplySlewLimit(10.0f, 12.0f, 5.0f));   // Close enough
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 80, ApplySlewLimit(10.0f, 80.0f, 0.0f));   // Limit turned off
}

// The slew limit lets "not a number" through, so always clamp first.
static void test_clamp_then_slew_handles_bad_command() {
    const float safe = ClampToRange(float(NAN), 0.0f, 100.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 5, ApplySlewLimit(10.0f, safe, 5.0f));
}

// ---------- Sine, cosine and constants ----------
static void test_fast_sin_cos() {
    float sine, cosine;
    FastSinCos(radians(30), sine, cosine);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, sine);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.8660254f, cosine);
    FastSinCos(radians(-90), sine, cosine);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, -1, sine);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0, cosine);
}

static void test_constants() {
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, 3.1415927f, radians(180));
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, gravityMps2, metersPerSecond2InOneG);
    // Known values for standard air at sea level
    const float density = standardPressurePa / (airGasConstant * standardTemperatureK);
    const float speedOfSound = std::sqrt(airGamma * airGasConstant * standardTemperatureK);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.225f, density);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 340.3f, speedOfSound);
}

static void runBasicTests() {
    RUN_TEST(test_vector_add_subtract_scale);
    RUN_TEST(test_vector_dot);
    RUN_TEST(test_vector_cross);
    RUN_TEST(test_vector_length);
    RUN_TEST(test_vector_normalize);
    RUN_TEST(test_vector_normalize_bad_input_gives_zero);
    RUN_TEST(test_safe_sqrt);
    RUN_TEST(test_safe_acos);
    RUN_TEST(test_wrap_to_pi);
    RUN_TEST(test_wrap_to_pi_bad_input_gives_zero);
    RUN_TEST(test_median_every_order);
    RUN_TEST(test_median_ignores_one_bad_sensor);
    RUN_TEST(test_smoothing_amount);
    RUN_TEST(test_clamp);
    RUN_TEST(test_clamp_bad_input);
    RUN_TEST(test_slew_limit);
    RUN_TEST(test_clamp_then_slew_handles_bad_command);
    RUN_TEST(test_fast_sin_cos);
    RUN_TEST(test_constants);
}
