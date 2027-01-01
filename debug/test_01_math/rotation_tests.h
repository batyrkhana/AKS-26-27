#pragma once
#include <unity.h>
#include <cmath>
#include "basic_tests.h"
#include "quaternion_tests.h"
#include "constants/physics.h"
#include "math/rotation.h"

using namespace math_utils;

static const Vec3 nose{0, 0, 1};

// Builds a turn from its definition: cos(half angle) and axis * sin(half angle).
static Quaternion turnAbout(const Vec3& axis, float degrees) {
    const float half = radians(degrees) / 2;
    const float s = std::sin(half);
    return {std::cos(half), axis.x * s, axis.y * s, axis.z * s};
}
static Quaternion turnX(float degrees) { return turnAbout(Vec3{1, 0, 0}, degrees); }
static Quaternion turnY(float degrees) { return turnAbout(Vec3{0, 1, 0}, degrees); }
static Quaternion turnZ(float degrees) { return turnAbout(Vec3{0, 0, 1}, degrees); }

static float tiltDegrees(const Quaternion& q) { return ZenithAngle(q) * degreesInOneRadian; }

// Feeds the gyro update at 100 Hz until the rocket has turned this many degrees.
static void turnWithGyro(Quaternion& q, const Vec3& axis, float degrees) {
    const Vec3 gyro = Scale(axis, radians(degrees));    // Finishes in 1 second
    for (int i = 0; i < 100; i++) {
        TEST_ASSERT_TRUE(UpdateFromGyro(q, gyro, 0.01f));
    }
}

// ---------- Directions ----------
static void test_body_to_earth() {
    checkVector(0, 0, 1, BodyToEarth(noTurn, nose));
    checkVector(0, -1, 0, BodyToEarth(turnX(90), nose));
    checkVector(1, 0, 0, BodyToEarth(turnY(90), nose));
    checkVector(0, 1, 0, BodyToEarth(turnZ(90), Vec3{1, 0, 0}));
}

// Tilted 20 degrees: "up" seen from the rocket is sin(20) and cos(20).
static void test_up_in_body() {
    checkVector(0, 0.3420201f, 0.9396926f, UpInBody(turnX(20)));
    checkVector(-0.3420201f, 0, 0.9396926f, UpInBody(turnY(20)));
}

// UpPart is a shortcut, so it must match the full rotation.
static void test_up_part_matches_full_rotation() {
    const Quaternion q = Multiply(Multiply(turnX(20), turnZ(75)), turnY(-35));
    const Vec3 accel{3, -7, 50};
    TEST_ASSERT_FLOAT_WITHIN(0.001f, BodyToEarth(q, accel).z, UpPart(q, accel));
}

// ---------- Tilt ----------
static void test_zenith_angle() {
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0, tiltDegrees(noTurn));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 20, tiltDegrees(turnX(20)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 90, tiltDegrees(turnY(-90)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 180, tiltDegrees(turnX(180)));
}

static void test_roll_does_not_change_tilt() {
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0, tiltDegrees(turnZ(130)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 20, tiltDegrees(Multiply(turnX(20), turnZ(130))));
}

// Compares two IMUs on the same rocket. Their compass headings can differ, and that must not count.
static void test_tilt_between_ignores_heading() {
    const Quaternion a = turnX(20);
    const Quaternion b = Multiply(turnZ(130), turnX(50));
    const float angle = TiltBetween(a, b);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 30, angle * degreesInOneRadian);
}

// ---------- Starting tilt on the pad ----------
static void test_starting_tilt() {
    // Leaning 20 degrees: gravity splits between two axes
    const Vec3 accel{0.3420201f * gravityMps2, 0, 0.9396926f * gravityMps2};
    Quaternion q = noTurn;
    TEST_ASSERT_TRUE(StartingTilt(accel, q));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 20, tiltDegrees(q));
    // Turned into earth directions, the reading must point straight up
    checkVector(0, 0, gravityMps2, BodyToEarth(q, accel));
}

static void test_starting_tilt_sideways_lean() {
    const Vec3 accel{2, -3, 9};
    Quaternion q = noTurn;
    TEST_ASSERT_TRUE(StartingTilt(accel, q));
    checkVector(0, 0, 9.6953597f, BodyToEarth(q, accel));   // sqrt(4 + 9 + 81)
}

static void test_starting_tilt_rejects_bad_readings() {
    Quaternion q = turnX(20);
    TEST_ASSERT_FALSE(StartingTilt(Vec3{0, 0, 0}, q));
    TEST_ASSERT_FALSE(StartingTilt(Vec3{0, 0, -gravityMps2}, q));    // Upside down
    TEST_ASSERT_FALSE(StartingTilt(Vec3{NAN, 0, gravityMps2}, q));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 20, tiltDegrees(q));           // Old tilt is kept
}

// ---------- Gyro updates ----------
static void test_gyro_turns_the_right_way() {
    Quaternion q = noTurn;
    turnWithGyro(q, Vec3{1, 0, 0}, 90);
    checkVector(0, -1, 0, BodyToEarth(q, nose));
}

// THE IMPORTANT ONE: tilt 20 about X, roll 90, then tilt 20 about Y. After the roll, the
// Y turn undoes the first tilt, so the rocket is straight. With dq * q (last year's bug)
// it reads 40.
static void test_gyro_order_with_roll() {
    Quaternion q = noTurn;
    turnWithGyro(q, Vec3{1, 0, 0}, 20);
    turnWithGyro(q, Vec3{0, 0, 1}, 90);
    turnWithGyro(q, Vec3{0, 1, 0}, 20);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 0, tiltDegrees(q));
}

// Small and large turns use different math, so check both, and just past the switch.
static void test_gyro_small_and_large_steps() {
    const float stepsDegrees[] = {0.5f, 22, 24, 90};
    for (float degrees : stepsDegrees) {
        Quaternion q = noTurn;
        TEST_ASSERT_TRUE(UpdateFromGyro(q, Vec3{radians(degrees), 0, 0}, 1.0f));
        TEST_ASSERT_FLOAT_WITHIN(0.001f, degrees, tiltDegrees(q));
    }
}

static void test_still_gyro_changes_nothing() {
    Quaternion q = turnX(20);
    turnWithGyro(q, Vec3{0, 0, 0}, 0);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 20, tiltDegrees(q));
}

// 2 rolls per second for 60 seconds must not turn into tilt.
static void test_long_roll_keeps_tilt() {
    Quaternion q = turnX(5);
    for (int i = 0; i < 60; i++) {
        turnWithGyro(q, Vec3{0, 0, 1}, 720);
    }
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 5, tiltDegrees(q));
}

static void test_gyro_rejects_bad_input_and_keeps_tilt() {
    Quaternion q = turnX(20);
    const Vec3 gyro{1, 0, 0};
    TEST_ASSERT_FALSE(UpdateFromGyro(q, gyro, 0.0f));
    TEST_ASSERT_FALSE(UpdateFromGyro(q, gyro, -0.01f));
    TEST_ASSERT_FALSE(UpdateFromGyro(q, gyro, float(NAN)));
    TEST_ASSERT_FALSE(UpdateFromGyro(q, Vec3{NAN, 0, 0}, 0.01f));
    TEST_ASSERT_FALSE(UpdateFromGyro(q, Vec3{INFINITY, 0, 0}, 0.01f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 20, tiltDegrees(q));
}

static void runRotationTests() {
    RUN_TEST(test_body_to_earth);
    RUN_TEST(test_up_in_body);
    RUN_TEST(test_up_part_matches_full_rotation);
    RUN_TEST(test_zenith_angle);
    RUN_TEST(test_roll_does_not_change_tilt);
    RUN_TEST(test_tilt_between_ignores_heading);
    RUN_TEST(test_starting_tilt);
    RUN_TEST(test_starting_tilt_sideways_lean);
    RUN_TEST(test_starting_tilt_rejects_bad_readings);
    RUN_TEST(test_gyro_turns_the_right_way);
    RUN_TEST(test_gyro_order_with_roll);
    RUN_TEST(test_gyro_small_and_large_steps);
    RUN_TEST(test_still_gyro_changes_nothing);
    RUN_TEST(test_long_roll_keeps_tilt);
    RUN_TEST(test_gyro_rejects_bad_input_and_keeps_tilt);
}
