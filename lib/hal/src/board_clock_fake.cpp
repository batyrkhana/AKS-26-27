#ifndef ARDUINO
#include "board_clock.h"

static uint64_t fakeTime = 0;

uint64_t currentMicros() { return fakeTime; }
void setFakeMicros(uint64_t newTime) { fakeTime = newTime; }
#endif