#pragma once
#include "loop_timer.h"

void startFlightLoop();             // Bat 12/28/2026 - Runs once at the end of setup()
void updateFlightLoop();            // Bat 12/28/2026 - Executes each time loop() runs
const LoopTimer& flightLoopTimer(); // Bat 12/28/2026 - Reads counters to be printed