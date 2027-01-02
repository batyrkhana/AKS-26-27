#include <unity.h>
#include <cmath>
#include "flight_phase.h"

void setUp() {}
void tearDown() {}

// A simple made-up flight: 2 s on the pad, 3 s of thrust, then coast, then a parachute
struct FakeFlight {
    FlightPhase phase;
    double timeS = 0, height = 0, speed = 0, accel = 0;
    bool accelWorks = true, baroWorks = true, filterWorks = true;

    void step(double newAccel) {
        const double dt = 0.01;
        timeS += dt;
        accel = newAccel;
        height += speed * dt + 0.5 * accel * dt * dt;
        speed += accel * dt;
        send();
    }
    void send() {
        PhaseInput in;
        in.timeUs = static_cast<uint64_t>(std::llround(timeS * 1e6));
        in.accelIsNew = accelWorks;
        in.verticalAccelMps2 = accel;
        in.baroIsNew = baroWorks;
        in.baroHeightM = height;
        in.filterValid = filterWorks;
        in.heightM = height;
        in.speedMps = speed;
        in.accelMps2 = accel;
        phase.update(in);
    }
    void run(double seconds, double newAccel) {
        const int loops = static_cast<int>(std::lround(seconds * 100));
        for (int i = 0; i < loops; i++) step(newAccel);
    }
    void coastToApogee() {
        while (speed > 0) step(-9.81 - 0.0004 * speed * speed);
    }
    Phase now() const { return phase.output().phase; }
};

static void expectPhase(Phase expected, const FakeFlight& flight) {
    TEST_ASSERT_EQUAL_STRING(phaseName(expected), phaseName(flight.now()));
}

static void test_normal_flight_skips_overshoot() {
    FakeFlight f;
    f.run(2, 0);      expectPhase(Phase::Ground, f);
    f.run(0.3, 50);   expectPhase(Phase::Burn, f);
    f.run(2.7, 50);   expectPhase(Phase::Burn, f);
    f.run(0.1, -20);  expectPhase(Phase::Coast, f);
    f.coastToApogee();
    TEST_ASSERT_TRUE(f.height < 1554);
    f.run(0.02, -9.8); expectPhase(Phase::Descent, f);
}

static void test_high_flight_reaches_every_phase() {
    FakeFlight f;
    f.run(2, 0);
    f.run(3, 90);     expectPhase(Phase::Burn, f);
    f.run(0.1, -20);  expectPhase(Phase::Coast, f);
    while (f.height < 1550) f.step(-12);
    expectPhase(Phase::Coast, f);
    f.run(0.2, -12);  expectPhase(Phase::Overshoot, f);
    f.coastToApogee();
    f.run(0.02, -9.8); expectPhase(Phase::Descent, f);
}

static void test_times_are_saved() {
    FakeFlight f;
    f.run(2, 0);
    f.run(3, 50);
    f.run(0.1, -20);
    f.coastToApogee();
    const double apogeeS = f.timeS;
    f.run(1, -9.8);
    const PhaseState& s = f.phase.output();
    TEST_ASSERT_FLOAT_WITHIN(0.03, 2.0, s.liftoffUs * 1e-6);
    TEST_ASSERT_FLOAT_WITHIN(0.06, 5.0, s.burnoutUs * 1e-6);
    TEST_ASSERT_FLOAT_WITHIN(0.02, apogeeS, s.apogeeUs * 1e-6);
}

static void test_bump_on_pad_is_not_a_launch() {
    FakeFlight f;
    f.run(2, 0);
    f.accel = 100;                                  // Hit for 50 ms, but it goes nowhere
    for (int i = 0; i < 5; i++) { f.timeS += 0.01; f.send(); }
    TEST_ASSERT_TRUE(f.phase.output().launchSuspected);
    expectPhase(Phase::Ground, f);
    f.accel = 0; f.timeS += 0.01; f.send();
    TEST_ASSERT_FALSE(f.phase.output().launchSuspected);
}

static void test_suspicion_clears_if_accelerometer_goes_quiet() {
    FakeFlight f;
    f.run(2, 0);
    f.accel = 100;
    for (int i = 0; i < 5; i++) { f.timeS += 0.01; f.send(); }
    TEST_ASSERT_TRUE(f.phase.output().launchSuspected);
    f.accelWorks = false;
    for (int i = 0; i < 60; i++) { f.timeS += 0.01; f.send(); }
    TEST_ASSERT_FALSE(f.phase.output().launchSuspected);
    expectPhase(Phase::Ground, f);
}

static void test_one_spike_is_ignored() {
    FakeFlight f;
    f.run(2, 0);
    f.accel = 100; f.timeS += 0.01; f.send();
    TEST_ASSERT_FALSE(f.phase.output().launchSuspected);
}

static void test_two_separate_spikes_are_ignored() {
    FakeFlight f;
    f.run(2, 0);
    for (int i = 0; i < 2; i++) {
        f.accel = 100; f.timeS += 0.01; f.send();
        TEST_ASSERT_FALSE(f.phase.output().launchSuspected);
        f.accel = 0;
        for (int j = 0; j < 20; j++) { f.timeS += 0.01; f.send(); }
    }
}

static void test_quick_pressure_change_is_not_a_launch() {
    FakeFlight f;
    f.run(2, 0);
    f.accel = 0; f.speed = 20;                      // Wind gust: looks like 20 m up in 1 s
    f.run(1, 0);
    f.speed = 0;
    f.run(1, 0);
    expectPhase(Phase::Ground, f);
}

static void test_barometer_jump_alone_is_not_a_launch() {
    FakeFlight f;
    f.run(2, 0);
    f.height = 60; f.timeS += 0.01; f.send();       // One bad reading
    f.height = 0;
    for (int i = 0; i < 50; i++) { f.timeS += 0.01; f.send(); }
    expectPhase(Phase::Ground, f);
}

static void test_slow_height_drift_is_not_a_launch() {
    FakeFlight f;
    f.run(2, 0);
    f.speed = 1;                                    // Weather slowly moves the barometer height
    f.run(60, 0);
    TEST_ASSERT_TRUE(f.height > 50);
    expectPhase(Phase::Ground, f);
}

static void test_launch_without_accelerometer() {
    FakeFlight f;
    f.accelWorks = false;
    f.run(2, 0);
    f.run(3, 50);     expectPhase(Phase::Burn, f);
}

static void test_no_burnout_in_first_second() {
    FakeFlight f;
    f.run(2, 0);
    f.run(0.5, 50);
    f.run(0.3, 0);    expectPhase(Phase::Burn, f);  // Thrust dips early
    f.run(1, 50);     expectPhase(Phase::Burn, f);
}

static void test_short_thrust_dip_is_not_burnout() {
    FakeFlight f;
    f.run(2, 0);
    f.run(2, 50);
    f.run(0.04, 0);   expectPhase(Phase::Burn, f);  // 4 readings, one too few
    f.run(0.5, 50);   expectPhase(Phase::Burn, f);
    f.run(0.05, 0);   expectPhase(Phase::Coast, f); // 5 readings
}

static void test_one_high_reading_is_not_overshoot() {
    FakeFlight f;
    f.run(2, 0);
    f.run(3, 50);
    f.run(0.2, -12);  expectPhase(Phase::Coast, f);
    const double real = f.height;
    f.height = 2000; f.timeS += 0.01; f.send();
    f.height = real;
    f.run(0.1, -12);  expectPhase(Phase::Coast, f);
}

static void test_filter_lost_keeps_phase() {
    FakeFlight f;
    f.run(2, 0);
    f.run(3, 50);
    f.filterWorks = false;
    f.run(1, -12);    expectPhase(Phase::Burn, f);  // Tabs stay closed
    f.filterWorks = true;
    f.run(0.1, -12);  expectPhase(Phase::Coast, f);
}

static void test_bad_numbers_change_nothing() {
    FakeFlight f;
    f.run(2, 0);
    PhaseInput in;
    in.accelIsNew = in.baroIsNew = in.filterValid = true;
    in.verticalAccelMps2 = in.baroHeightM = in.heightM = in.speedMps = in.accelMps2 = NAN;
    for (int i = 0; i < 100; i++) {
        f.timeS += 0.01;
        in.timeUs = static_cast<uint64_t>(std::llround(f.timeS * 1e6));
        f.phase.update(in);
    }
    expectPhase(Phase::Ground, f);
    f.run(0.3, 50);   expectPhase(Phase::Burn, f);  // Still works afterwards
}

static void test_never_goes_back() {
    FakeFlight f;
    f.run(2, 0);
    f.run(3, 50);
    f.run(0.1, -20);
    f.coastToApogee();
    f.run(0.1, -9.8); expectPhase(Phase::Descent, f);
    f.run(0.5, 100);  expectPhase(Phase::Descent, f); // Parachute jerk
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_normal_flight_skips_overshoot);
    RUN_TEST(test_high_flight_reaches_every_phase);
    RUN_TEST(test_times_are_saved);
    RUN_TEST(test_bump_on_pad_is_not_a_launch);
    RUN_TEST(test_suspicion_clears_if_accelerometer_goes_quiet);
    RUN_TEST(test_one_spike_is_ignored);
    RUN_TEST(test_two_separate_spikes_are_ignored);
    RUN_TEST(test_quick_pressure_change_is_not_a_launch);
    RUN_TEST(test_barometer_jump_alone_is_not_a_launch);
    RUN_TEST(test_slow_height_drift_is_not_a_launch);
    RUN_TEST(test_launch_without_accelerometer);
    RUN_TEST(test_no_burnout_in_first_second);
    RUN_TEST(test_short_thrust_dip_is_not_burnout);
    RUN_TEST(test_one_high_reading_is_not_overshoot);
    RUN_TEST(test_filter_lost_keeps_phase);
    RUN_TEST(test_bad_numbers_change_nothing);
    RUN_TEST(test_never_goes_back);
    return UNITY_END();
}
