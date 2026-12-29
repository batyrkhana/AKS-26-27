#pragma once
#include "loop_timer.h"
#include "acs_context.h"

void startFlightLoop();             // Bat 12/28/2026 - Runs once at the end of setup()
void updateFlightLoop();            // Bat 12/28/2026 - Executes each time loop() runs
const LoopTimer& flightLoopTimer(); // Bat 12/28/2026 - Reads counters to be printed
const AcsContext& flightData();     // Bat 12/28/2026 - read latest data to be printed