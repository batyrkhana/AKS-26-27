#include "apply_calibration.h"
#include "calibration.h"

void applyCalibration(const SensorFrame& raw, SensorFrame& corrected) {
    corrected.timeUs = raw.timeUs;
    for (int i = 0; i < imuCount; i++) {
        corrected.imus[i] = correctImu(raw.imus[i], imuCalibrations[i], boardToRocket);
    }
    for (int i = 0; i < barometerCount; i++) {
        corrected.barometers[i] = correctBarometer(raw.barometers[i], barometerCalibrations[i]);
    }
}