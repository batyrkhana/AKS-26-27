#include <Arduino.h>
#include "settings.h"
#include "board_clock.h"
#include "sensing.h"
#include "flight_loop.h"
#include "calibration.h"
#include "constants/units.h"
#include "logging.h"
#include "air_model.h"

uint64_t timeLastPrint = 0; 

// Bat 01/01/2026 - The following prints the LOGGER Status
void printLogStatus() {
  const LogHealth& log = logHealth();
  Serial.printf("Log     %s   saved %lu   lost %lu   blocks %lu   fullest %lu bytes   longest pause %lu us\n",
    cardFileName(), (unsigned long)log.rowsSaved, (unsigned long)log.rowsLost,
    (unsigned long)log.blocksWritten, (unsigned long)log.fullestBufferBytes,
    (unsigned long)log.longestPauseUs);
  if (log.card != CardState::ready) {
    Serial.printf("*** NOT LOGGING, card state: %d ***\n", (int)log.card);
  }
}

// Bat 12/28/2026 - The following ONLY prints the saved data
void printStatus() {
  if (Serial.availableForWrite() < 2048) return;    // Bat 01/01/2026 - Laptop is not reading ->  skip this print
  const LoopTimer& timer = flightLoopTimer();
  const SensorFrame& sensors = flightData().sensors;
  const SensorFrame& corrected = flightData().corrected;
  const TiltState& tilt = flightData().tilt;
  const HeightState& baroHeight = flightData().baroHeight;
  const PhaseState& flight = flightData().flight;

  // Bat 01/02/2027 - One line marks where each new print starts
  Serial.println("--------------------------------------------------------------------------------------------");

  // Bat 01/02/2027 - The most important values go first. NOT READY = do not trust the number
  Serial.printf("Phase   %s%s\n", phaseName(flight.phase), flight.launchSuspected ? "   (launch suspected)" : "");
  Serial.printf("Height  %8.2f m      pad pressure %9.1f Pa       %s\n",
    baroHeight.heightM, baroHeight.padPressurePa, baroHeight.valid ? "OK" : "NOT READY");

  const VerticalState& vertical = flightData().vertical;
  Serial.printf("Filter  %8.2f m      speed        %9.2f m/s      %s\n",
    vertical.heightM, vertical.speedMps, vertical.valid ? "OK" : "NOT READY");

  Serial.printf("Tilt    %8.2f deg    gyro error   %9.2f deg      %s\n",
    tilt.angleRad * degreesInOneRadian, tilt.gyroErrorRad * degreesInOneRadian,
    tilt.valid ? "OK" : "NOT READY");

  // Bat 01/01/2026 - BENCH CHECK: the apogee prediction will call airAt itself
  const Air air = airAt(baroHeight.heightM, baroHeight.padPressurePa,
    fahrenheitToKelvin(padWeatherSettings::padTemperatureF));
  Serial.printf("Air     %8.4f kg/m3  sound speed  %9.2f m/s      %s\n",
    air.densityKgM3, air.speedOfSoundMps, air.valid ? "OK" : "NOT READY");

  // Bat 12/28/2026 - Loop timing and logger
  Serial.printf("Loop    %lu   late %lu   skipped %lu   longest %lu us\n",
    (unsigned long)timer.loopCount, (unsigned long)timer.lateLoops,
    (unsigned long)timer.skippedLoops, (unsigned long)timer.longestLoopUs);
  printLogStatus();

  // Bat 01/02/2027 - raw = straight from the sensor, fixed = after calibration
  for (int i = 0; i < barometerCount; i++) {
    const BarometerReading& baro = sensors.barometers[i];
    Serial.printf("Baro %d  raw %9.1f Pa   fixed %9.1f Pa   %5.1f C   new %-8lu %s\n",
      i, baro.pressurePa, corrected.barometers[i].pressurePa, baro.temperatureC,
      (unsigned long)baro.newCount, baro.worked ? "OK" : "BAD");
  }

  for (int i = 0; i < imuCount; i++) {
    const ImuReading& raw = sensors.imus[i];
    const ImuReading& fixed = corrected.imus[i];
    Serial.printf("IMU %d   raw    m/s2 %7.2f %7.2f %7.2f   rad/s %7.3f %7.3f %7.3f   new %-8lu %s\n",
      i, raw.accelX, raw.accelY, raw.accelZ, raw.turnX, raw.turnY, raw.turnZ,
      (unsigned long)raw.newCount, raw.worked ? "OK" : "BAD");
    Serial.printf("        fixed  m/s2 %7.2f %7.2f %7.2f   rad/s %7.3f %7.3f %7.3f                %s\n",
      fixed.accelX, fixed.accelY, fixed.accelZ, fixed.turnX, fixed.turnY, fixed.turnZ,
      fixed.worked ? "OK" : "NOT READY");
  }

  // Bat 12/31/2026 - The calibration tool reads this line to check which values are running
  Serial.printf("CALIBRATION,%s,%s\n", calibrationBoard, calibrationId);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}

  startSensors();
  startLogging();
  timeLastPrint = currentMicros();
  startFlightLoop();
}

void loop() {
  updateFlightLoop();
  if (Serial.read() == 's') stopLogging();    // Bat 01/01/2026 - BENCH ONLY: type s to close the file
  
  // Bat 12/28/2026 - Continuously Print the Status
  if (currentMicros() - timeLastPrint >= timeUsBetweenPrints) {
    timeLastPrint += timeUsBetweenPrints;
    printStatus();
  }
}