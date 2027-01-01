#pragma once
#include <unity.h>
#include <cmath>
#include "math/quaternion.h"

using namespace math_utils;

static void checkQuaternion(float w, float x, float y, float z, const Quaternion& got) {
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, w, got.w);
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, x, got.x);
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, y, got.y);
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, z, got.z);
}

static const Quaternion noTurn{1, 0, 0, 0};
static const Quaternion turnX90{0.70710678f, 0.70710678f, 0, 0};    // cos(45), sin(45)

// ---------- Multiply ----------
static void test_multiply_by_no_turn_changes_nothing() {
    const Quaternion q{0.5f, -0.5f, 0.5f, 0.5f};
    checkQuaternion(0.5f, -0.5f, 0.5f, 0.5f, Multiply(noTurn, q));
    checkQuaternion(0.5f, -0.5f, 0.5f, 0.5f, Multiply(q, noTurn));
}

// Worked out by hand, so it checks all 16 signs.
static void test_multiply_by_hand() {
    const Quaternion a{1, 2, 3, 4};
    const Quaternion b{5, 6, 7, 8};
    checkQuaternion(-60, 12, 30, 24, Multiply(a, b));
}

// Swapping the order gives a different answer. Last year's tilt bug was a swapped order.
static void test_multiply_order_matters() {
    const Quaternion a{1, 2, 3, 4};
    const Quaternion b{5, 6, 7, 8};
    checkQuaternion(-60, 20, 14, 32, Multiply(b, a));
}

static void test_inverse_undoes_a_turn() {
    const Quaternion q{0.5f, -0.5f, 0.5f, 0.5f};
    checkQuaternion(1, 0, 0, 0, Multiply(q, Inverse(q)));
}

// ---------- CleanUp ----------
static void test_cleanup_fixes_small_error() {
    Quaternion q{1.0004f, 0, 0, 0};         // Uses the quick fix
    TEST_ASSERT_TRUE(CleanUp(q));
    checkQuaternion(1, 0, 0, 0, q);
}

static void test_cleanup_fixes_bigger_error() {
    Quaternion q{0.66f, 0, 0.88f, 0};       // Length 1.1, uses the square root
    TEST_ASSERT_TRUE(CleanUp(q));
    checkQuaternion(0.6f, 0, 0.8f, 0, q);
}

static void test_cleanup_limits() {
    Quaternion justLongEnough{0.71f, 0, 0, 0};      // 0.71 squared = 0.504
    Quaternion tooShort{0.70f, 0, 0, 0};            // 0.70 squared = 0.490
    Quaternion justShortEnough{1.41f, 0, 0, 0};     // 1.41 squared = 1.988
    Quaternion tooLong{1.42f, 0, 0, 0};             // 1.42 squared = 2.016
    TEST_ASSERT_TRUE(CleanUp(justLongEnough));
    TEST_ASSERT_FALSE(CleanUp(tooShort));
    TEST_ASSERT_TRUE(CleanUp(justShortEnough));
    TEST_ASSERT_FALSE(CleanUp(tooLong));
}

static void test_cleanup_rejects_bad_numbers() {
    Quaternion zero{0, 0, 0, 0};
    Quaternion notANumber{1, NAN, 0, 0};
    Quaternion infinite{1, 0, INFINITY, 0};
    TEST_ASSERT_FALSE(CleanUp(zero));
    TEST_ASSERT_FALSE(CleanUp(notANumber));
    TEST_ASSERT_FALSE(CleanUp(infinite));
}

static void test_cleanup_leaves_rejected_value_alone() {
    Quaternion q{3, 0, 4, 0};
    TEST_ASSERT_FALSE(CleanUp(q));
    checkQuaternion(3, 0, 4, 0, q);
}

// 60 seconds at 100 Hz. Without CleanUp, rounding errors slowly add up.
static void test_length_stays_one_for_a_whole_flight() {
    const Quaternion smallTurn{0.99995f, 0.006f, -0.005f, 0.0062f};
    Quaternion q = noTurn;
    for (int i = 0; i < 6000; i++) {
        q = Multiply(q, smallTurn);
        TEST_ASSERT_TRUE(CleanUp(q));
    }
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, 1, Dot(q, q));
}

// ---------- Normalize ----------
static void test_quaternion_normalize() {
    checkQuaternion(0.6f, 0, 0.8f, 0, Normalize(Quaternion{3, 0, 4, 0}));
}

static void test_quaternion_normalize_bad_input_gives_no_turn() {
    checkQuaternion(1, 0, 0, 0, Normalize(Quaternion{0, 0, 0, 0}));
    checkQuaternion(1, 0, 0, 0, Normalize(Quaternion{NAN, 0, 0, 0}));
}

// ---------- Slerp ----------
static void test_slerp_ends() {
    checkQuaternion(1, 0, 0, 0, Slerp(noTurn, turnX90, 0.0f));
    checkQuaternion(0.70710678f, 0.70710678f, 0, 0, Slerp(noTurn, turnX90, 1.0f));
}

static void test_slerp_outside_range_stops_at_the_ends() {
    checkQuaternion(1, 0, 0, 0, Slerp(noTurn, turnX90, -1.0f));
    checkQuaternion(1, 0, 0, 0, Slerp(noTurn, turnX90, float(NAN)));
    checkQuaternion(0.70710678f, 0.70710678f, 0, 0, Slerp(noTurn, turnX90, 2.0f));
}

// One third of 90 degrees is 30 degrees, stored as cos(15) and sin(15).
static void test_slerp_one_third() {
    checkQuaternion(0.9659258f, 0.2588190f, 0, 0, Slerp(noTurn, turnX90, 1.0f / 3.0f));
}

// q and -q are the same tilt, so the mix must not go the long way around.
static void test_slerp_takes_the_short_way() {
    const Quaternion sameTilt{-0.70710678f, -0.70710678f, 0, 0};
    checkQuaternion(0.9659258f, 0.2588190f, 0, 0, Slerp(noTurn, sameTilt, 1.0f / 3.0f));
}

// Dividing by sin(0) would give "not a number" here.
static void test_slerp_between_equal_tilts() {
    const Quaternion q{0.5f, 0.5f, 0.5f, 0.5f};
    checkQuaternion(0.5f, 0.5f, 0.5f, 0.5f, Slerp(q, q, 0.5f));
}

static void runQuaternionTests() {
    RUN_TEST(test_multiply_by_no_turn_changes_nothing);
    RUN_TEST(test_multiply_by_hand);
    RUN_TEST(test_multiply_order_matters);
    RUN_TEST(test_inverse_undoes_a_turn);
    RUN_TEST(test_cleanup_fixes_small_error);
    RUN_TEST(test_cleanup_fixes_bigger_error);
    RUN_TEST(test_cleanup_limits);
    RUN_TEST(test_cleanup_rejects_bad_numbers);
    RUN_TEST(test_cleanup_leaves_rejected_value_alone);
    RUN_TEST(test_length_stays_one_for_a_whole_flight);
    RUN_TEST(test_quaternion_normalize);
    RUN_TEST(test_quaternion_normalize_bad_input_gives_no_turn);
    RUN_TEST(test_slerp_ends);
    RUN_TEST(test_slerp_outside_range_stops_at_the_ends);
    RUN_TEST(test_slerp_one_third);
    RUN_TEST(test_slerp_takes_the_short_way);
    RUN_TEST(test_slerp_between_equal_tilts);
}
