// Bat 01/01/2026 - Checks the air model against the standard atmosphere
#include <unity.h>
#include <cmath>
#include "air_model.h"
#include "constants/physics.h"

void setUp() {}
void tearDown() {}

static Air standardAir(float heightM) {
    return airAt(heightM, standardPressurePa, standardTemperatureK);
}

static void test_standard_day_on_the_pad() {
    const Air air = standardAir(0);
    TEST_ASSERT_TRUE(air.valid);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.225f, air.densityKgM3);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 340.3f, air.speedOfSoundMps);
}

static void test_standard_day_at_1000_m() {
    const Air air = standardAir(1000);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 281.65f, air.temperatureK);
    TEST_ASSERT_FLOAT_WITHIN(20.0f, 89875.0f, air.pressurePa);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.112f, air.densityKgM3);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 336.4f, air.speedOfSoundMps);
}

static void test_air_thins_with_height() {
    for (float h = 0; h < 3000; h += 50) {
        TEST_ASSERT_TRUE(standardAir(h + 50).densityKgM3 < standardAir(h).densityKgM3);
        TEST_ASSERT_TRUE(standardAir(h + 50).speedOfSoundMps < standardAir(h).speedOfSoundMps);
    }
}

static void test_hot_day_has_thinner_air_and_faster_sound() {
    const Air cool = airAt(0, standardPressurePa, fahrenheitToKelvin(50));
    const Air hot = airAt(0, standardPressurePa, fahrenheitToKelvin(90));
    TEST_ASSERT_TRUE(hot.densityKgM3 < cool.densityKgM3);
    TEST_ASSERT_TRUE(hot.speedOfSoundMps > cool.speedOfSoundMps);
}

static void test_fahrenheit() {
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 288.15f, fahrenheitToKelvin(59));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 273.15f, fahrenheitToKelvin(32));
}

static void test_bad_inputs_are_refused() {
    TEST_ASSERT_FALSE(standardAir(NAN).valid);
    TEST_ASSERT_FALSE(standardAir(INFINITY).valid);
    TEST_ASSERT_FALSE(standardAir(20000).valid);
    TEST_ASSERT_FALSE(airAt(0, 0, standardTemperatureK).valid);         // Bat 01/01/2026 - No pad pressure yet
    TEST_ASSERT_FALSE(airAt(0, 1013.25f, standardTemperatureK).valid);  // Bat 01/01/2026 - hPa by mistake
    TEST_ASSERT_FALSE(airAt(0, NAN, standardTemperatureK).valid);
    TEST_ASSERT_FALSE(airAt(0, standardPressurePa, 59).valid);          // Bat 01/01/2026 - Fahrenheit by mistake
    TEST_ASSERT_FALSE(airAt(0, standardPressurePa, NAN).valid);
}

int runAllTests() {
    UNITY_BEGIN();
    RUN_TEST(test_standard_day_on_the_pad);
    RUN_TEST(test_standard_day_at_1000_m);
    RUN_TEST(test_air_thins_with_height);
    RUN_TEST(test_hot_day_has_thinner_air_and_faster_sound);
    RUN_TEST(test_fahrenheit);
    RUN_TEST(test_bad_inputs_are_refused);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
    delay(2000);        // Bat 01/01/2026 - Gives the laptop time to connect to the Teensy
    runAllTests();
}
void loop() {}
#else
int main() { return runAllTests(); }
#endif