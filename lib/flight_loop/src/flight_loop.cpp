#include "flight_loop.h"
#include "board_clock.h"
#include "settings.h"
#include "sensing.h"
#include "apply_calibration.h"
#include "attitude.h"
#include "calibration.h"
#include "logging.h"
#include "pad_reference.h"

static LoopTimer timer(timeUsBetweenFlightLoops);
static AcsContext data = {};
static AttitudeTracker tiltTracker;
static PadReference padReference;
// TEMPORARY, BENCH ONLY: must be false from launch until landing before any flight
constexpr bool safeToSaveLog = true;

// Bat 12/28/2026 - In the most basic explanation, this whole program is whats called a fixed rate 100Hz superloop
// Bat 12/28/2026 - The program is now bounded and needs to run at a specified frequency
// Bat 12/28/2026 - Synchronous Operations run every 10 ms
static void runSyncTasks(){
    // Bat 12/28/2026 - 1. Obtain readings
    readSensors(data.sensors);
    applyCalibration(data.sensors, data.corrected);
    // Bat 12/28/2026 - 2. Log raw data
    const LoopCounts counts = {
        static_cast<uint32_t>(timer.loopCount),
        static_cast<uint32_t>(timer.lateLoops),
        static_cast<uint32_t>(timer.skippedLoops)
    };
    logSensors(data.sensors, counts);
    // Bat 12/28/2026 - 3. Filter: find height, speed, acceleration and tilt (use quaternions and kalman filters)
    const bool onPad = true;        // TEMPORARY: replace with flight state == Ground before any flight
    if (boardToRocket.ok) {         // Without the nose direction, tilt stays not valid
        tiltTracker.update(data.corrected.imus[attitudeSettings::imuUsed], onPad);
        data.tilt = tiltTracker.output();
    }
    padReference.update(data.corrected.barometers[padHeightSettings::barometerUsed], onPad);
    data.baroHeight = padReference.output();
    // Bat 12/28/2026 - 4. Flight State determination
    // Bat 12/28/2026 - 5. Apogee Prediction


    if (timer.loopCount % syncRates::loopsPerControlUpdate == 0){
        // Bat 12/28/2026 - 6. Run the Controller every 4th loop
    }

    // Bat 12/28/2026 - 7. Perform safety checks and then move the tabs
    // Bat 12/28/2026 - 8. Log the final results
}

void startFlightLoop() { timer.start(currentMicros());}

void updateFlightLoop() {
    if (!timer.ready(currentMicros())) {
        // Bat 12/28/2026 - In the spare time, write to the SD Card
            writeLogInSpareTime(safeToSaveLog);
        return;
    }
    runSyncTasks();
    timer.finish(currentMicros());
}
// Bat 12/28/2026 - These are the latest loop counters containing loops, late, skipped, and longest
const LoopTimer& flightLoopTimer() { return timer; }   
// Bat 12/28/2026 - These are the latest sensor readings, height, flight state and ....
const AcsContext& flightData() {return data; }