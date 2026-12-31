// Runs every math test and prints PASS or FAIL for each one.
#include <unity.h>
#include "basic_tests.h"
#include "quaternion_tests.h"
#include "rotation_tests.h"

void setUp() {}
void tearDown() {}

int runAllTests() {
    UNITY_BEGIN();
    runBasicTests();
    runQuaternionTests();
    runRotationTests();
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
    delay(2000);        // Gives the laptop time to connect to the Teensy
    runAllTests();
}
void loop() {}
#else
int main() { return runAllTests(); }
#endif
