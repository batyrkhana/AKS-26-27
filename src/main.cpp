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
  if (log.card != CardState::ready) {
    Serial.printf("*** NOT LOGGING, card state: %d ***\n", (int)log.card);
  }
  Serial.printf("Log %s saved: %lu lost: %lu blocks: %lu fullest: %lu bytes longest pause: %lu us\n",
    cardFileName(), (unsigned long)log.rowsSaved, (unsigned long)log.rowsLost,
    (unsigned long)log.blocksWritten, (unsigned long)log.fullestBufferBytes,
    (unsigned long)log.longestPauseUs);
}

// Bat 12/28/2026 - The following ONLY prints the saved data
void printStatus() {
  if (Serial.availableForWrite() < 2048) return;    // Bat 01/01/2026 - Laptop is not reading ->  skip this print
  const LoopTimer& timer = flightLoopTimer();
  const SensorFrame& sensors = flightData().sensors;

  // Bat 12/28/2026 - Display all of the loop statuses
  Serial.printf("Loops: %lu late: %lu skipped: %lu longest: %lu us\n",
    (unsigned long)timer.loopCount, (unsigned long)timer.lateLoops,
    (unsigned long)timer.skippedLoops, (unsigned long)timer.longestLoopUs);

  // Bat 12/28/2026 - Display all of the barometer readings
  for (int i = 0; i < barometerCount; i++) {
    const BarometerReading& baro = sensors.barometers[i];
    Serial.printf("Barometer %d: %8.1f Pa %5.1f C  new: %lu %s\n",
      i, baro.pressurePa, baro.temperatureC,
      (unsigned long)baro.newCount, baro.worked ? "OK" : "BAD");
  }

  // Bat 12/28/2026 - Display all of the imu readings
  for (int i = 0; i < imuCount; i++) {
    const ImuReading& imu = sensors.imus[i];
    Serial.printf("IMU %d accel (m/s2) %6.2f %6.2f %6.2f turn (rad/s): %7.3f %7.3f %7.3f  new: %lu %s\n", 
    i, imu.accelX, imu.accelY, imu.accelZ, imu.turnX, imu.turnY, imu.turnZ,
    (unsigned long)imu.newCount, imu.worked ? "OK" : "BAD");
  }

  // Bat 12/31/2026 - IMU readings post calibration, NOT READY = this IMU has no axis map yet
  const SensorFrame& corrected = flightData().corrected;
  for (int i = 0; i < imuCount; i++) {
    const ImuReading& imu = corrected.imus[i];
    Serial.printf("IMU %d corrected    %6.2f %6.2f %6.2f turn (rad/s): %7.3f %7.3f %7.3f  %s\n",
      i, imu.accelX, imu.accelY, imu.accelZ, imu.turnX, imu.turnY, imu.turnZ, imu.worked ? "OK" : "NOT READY");
  }
  for (int i = 0; i < barometerCount; i++) {
    Serial.printf("Barometer %d corrected: %8.1f Pa\n", i, corrected.barometers[i].pressurePa);
  }

  // Bat 12/31/2026 - Tilt from vertical, NOT READY = do not trust the angle
  const TiltState& tilt = flightData().tilt;
  Serial.printf("Tilt: %6.2f deg  gyro error: %5.2f deg  %s\n",
    tilt.angleRad * degreesInOneRadian, tilt.gyroErrorRad * degreesInOneRadian,
    tilt.valid ? "OK" : "NOT READY");

  const HeightState& baroHeight = flightData().baroHeight;
  Serial.printf("Height: %6.2f m  pad pressure: %8.1f Pa  %s\n",
    baroHeight.heightM, baroHeight.padPressurePa, baroHeight.valid ? "OK" : "NOT READY");
  
  // Bat 01/01/2026 - BENCH CHECK: the apogee prediction will call airAt itself
  const Air air = airAt(baroHeight.heightM, baroHeight.padPressurePa,
    fahrenheitToKelvin(padWeatherSettings::padTemperatureF));
  Serial.printf("Air: %6.4f kg/m3  speed of sound: %6.2f m/s  %s\n",
    air.densityKgM3, air.speedOfSoundMps, air.valid ? "OK" : "NOT READY");

  const PhaseState& flight = flightData().flight;
  Serial.printf("Phase: %s%s\n", phaseName(flight.phase), flight.launchSuspected ? "  (launch suspected)" : "");  
  printLogStatus();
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