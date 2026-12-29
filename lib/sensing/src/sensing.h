#pragma once
#include "acs_context.h"

void startSensors();
void readSensors(SensorFrame& sensors);  // Bat 12/28/2026 - We are passing in the SensorFrame because it is like a box that holds all of the sensor readings
