#pragma once
#include <stdint.h>

// Bat 12/25/2026 - Microseconds since board turned on
uint64_t currentMicros();

#ifndef ARDUINO
// Bat 12/25/2026 - Laptop: Set Fake time
void setFakeMicros(uint64_t newTime);
#endif