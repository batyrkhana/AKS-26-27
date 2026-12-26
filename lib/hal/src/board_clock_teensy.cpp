#ifdef ARDUINO
#include <Arduino.h>
#include "board_clock.h"

uint64_t currentMicros() {
  static uint32_t lastReading = 0;
  static uint64_t totalTime = 0;

  const uint32_t newReading = micros();
  totalTime += static_cast<uint32_t>(newReading - lastReading);
  lastReading = newReading;
  return totalTime;
}
#endif