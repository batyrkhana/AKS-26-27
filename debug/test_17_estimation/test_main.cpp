#include <unity.h>
#include <algorithm>
#include <cmath>
#include <random>
#include "constants/physics.h"
#include "estimation.h"
#include "flight_phase.h"
#include "math/rotation.h"
#include "vertical_filters/four_state_filter.h"

void setUp() {}
void tearDown() {}

// Bat 01/02/2027 - Run the estimator and the flight states together, in the same order as the flight loop
struct FakeBoard {
    FourStateFilter filter;
    Estimator estimator{filter};
    FlightPhase flightPhase;
    AcsContext data = {};
    std::mt19937 random{1};
    std::normal_distribution<double> noise{0.0, 1.0};
    double timeS = 1, height = 0, speed = 0;
    double accelNoise = 0.1, baroNoise = 0.1;
    bool imuWorks = true, baroWorks = true;

    explicit FakeBoard(float leanRad = 0) {
        data.tilt.rotation = {std::cos(leanRad / 2), std::sin(leanRad / 2), 0, 0};  // Bat 01/02/2027 - Lean about X
        data.tilt.valid = true;
    }

    void step(double accel) {
        const double dt = 0.01;
        timeS += dt;
        height += speed * dt + 0.5 * accel * dt * dt;
        speed += accel * dt;
        data.sensors.timeUs = static_cast<uint64_t>(std::llround(timeS * 1e6));

        // Bat 01/02/2027 - Definitions for what a leaning accelerometer would read: thrust and gravity, both straight up
        const float up = static_cast<float>(accel + gravityMps2 + accelNoise * noise(random));
        const math_utils::Vec3 reading = math_utils::Scale(math_utils::UpInBody(data.tilt.rotation), up);
        ImuReading& imu = data.corrected.imus[attitudeSettings::imuUsed];
        imu.worked = imu.isNew = imuWorks;
        imu.accelX = reading.x;
        imu.accelY = reading.y;
        imu.accelZ = reading.z;
        data.baroHeight.valid = true;
        data.baroHeight.isNew = baroWorks;
        data.baroHeight.heightM = static_cast<float>(height + baroNoise * noise(random));

        const bool onPad = data.flight.phase == Phase::Ground && !data.flight.launchSuspected;
        estimator.update(data, onPad);
        data.vertical = estimator.output();

        PhaseInput in;
        in.timeUs = data.sensors.timeUs;
        in.accelIsNew = verticalAccelFrom(data, in.verticalAccelMps2);
        in.baroIsNew = data.baroHeight.isNew;
        in.baroHeightM = data.baroHeight.heightM;
        in.filterValid = data.vertical.valid;
        in.heightM = data.vertical.heightM;
        in.speedMps = data.vertical.speedMps;
        in.accelMps2 = data.vertical.accelMps2;
        flightPhase.update(in);
        data.flight = flightPhase.output();
    }
    void run(double seconds, double accel) {
        for (int i = 0; i < std::lround(seconds * 100); i++) step(accel);
    }
};

static void test_gravity_is_removed_at_any_lean() {
    for (float lean : {0.0f, 0.2f, 1.0f, 1.57f}) {
        FakeBoard board(lean);
        board.accelNoise = 0;
        board.step(0);
        double accel = 99;
        TEST_ASSERT_TRUE(verticalAccelFrom(board.data, accel));
        TEST_ASSERT_FLOAT_WITHIN(0.001, 0, accel);
    }
}

static void test_no_acceleration_without_tilt_or_new_reading() {
    FakeBoard board;
    board.step(0);
    double accel = 0;
    board.data.tilt.valid = false;
    TEST_ASSERT_FALSE(verticalAccelFrom(board.data, accel));
    board.data.tilt.valid = true;
    board.data.corrected.imus[attitudeSettings::imuUsed].isNew = false;
    TEST_ASSERT_FALSE(verticalAccelFrom(board.data, accel));
}

static void test_still_board_reads_zero() {
    FakeBoard board(0.2f);
    board.run(20, 0);
    TEST_ASSERT_TRUE(board.data.vertical.valid);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 0, board.data.vertical.heightM);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 0, board.data.vertical.speedMps);
    TEST_ASSERT_TRUE(board.data.flight.phase == Phase::Ground);
}

static void test_not_valid_before_any_height() {
    FakeBoard board;
    board.baroWorks = false;
    board.run(2, 0);
    TEST_ASSERT_FALSE(board.data.vertical.valid);
}

static void test_not_valid_when_all_sensors_go_quiet() {
    FakeBoard board;
    board.run(2, 0);
    board.imuWorks = board.baroWorks = false;
    board.run(0.3, 0);
    TEST_ASSERT_TRUE(board.data.vertical.valid);
    board.run(0.3, 0);
    TEST_ASSERT_FALSE(board.data.vertical.valid);
    board.baroWorks = true;
    board.run(0.1, 0);
    TEST_ASSERT_TRUE(board.data.vertical.valid);
}

static void test_barometer_speed() {
    BaroSpeed baro;
    double speed = 0, sigma = 0;
    for (int i = 0; i < 10; i++) baro.add(1000000 + i * 10000, 5.0 + 1.2 * i);
    TEST_ASSERT_FALSE(baro.estimate(1.0, speed, sigma));        // Bat 01/02/2027 - Only 0.09 s of readings
    for (int i = 10; i < 200; i++) baro.add(1000000 + i * 10000, 5.0 + 1.2 * i);
    TEST_ASSERT_TRUE(baro.estimate(1.0, speed, sigma));
    TEST_ASSERT_FLOAT_WITHIN(0.001, 120, speed);                // Bat 01/02/2027 - 1.2 m every 0.01 s
    TEST_ASSERT_FLOAT_WITHIN(0.001, 4, sigma);
    for (int i = 200; i < 240; i++) baro.add(1000000 + i * 10000, 245.0 - 0.5 * i);
    TEST_ASSERT_TRUE(baro.estimate(1.0, speed, sigma));
    TEST_ASSERT_FLOAT_WITHIN(0.001, -50, speed);                // Bat 01/02/2027 - Falling is negative
}

static void test_whole_flight_reaches_descent() {
    FakeBoard board(0.05f);
    board.run(10, 0);
    TEST_ASSERT_TRUE(board.data.flight.phase == Phase::Ground);
    board.run(3, 80);
    TEST_ASSERT_TRUE(board.data.flight.phase == Phase::Burn);
    board.run(1, -20);
    TEST_ASSERT_TRUE(board.data.flight.phase == Phase::Coast);
    double worst = 0;
    while (board.speed > 0) {
        board.step(-9.81 - 0.0006 * board.speed * board.speed);
        if (board.speed < 150) worst = std::max(worst, std::fabs(board.data.vertical.speedMps - board.speed));
    }
    std::printf("worst speed error late in coast: %.2f m/s, at apogee: %.2f m/s\n", worst, board.data.vertical.speedMps);
    board.run(1, -9.81);
    TEST_ASSERT_TRUE(board.data.flight.phase == Phase::Descent);
    std::printf("apogee found %.2f s after the real one\n",
                board.data.flight.apogeeUs * 1e-6 - (board.timeS - 1));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_gravity_is_removed_at_any_lean);
    RUN_TEST(test_no_acceleration_without_tilt_or_new_reading);
    RUN_TEST(test_still_board_reads_zero);
    RUN_TEST(test_not_valid_before_any_height);
    RUN_TEST(test_not_valid_when_all_sensors_go_quiet);
    RUN_TEST(test_barometer_speed);
    RUN_TEST(test_whole_flight_reaches_descent);
    return UNITY_END();
}
