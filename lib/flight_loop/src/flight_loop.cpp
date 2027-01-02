#include "flight_loop.h"
#include "board_clock.h"
#include "settings.h"
#include "sensing.h"
#include "apply_calibration.h"
#include "attitude.h"
#include "calibration.h"
#include "logging.h"
#include "pad_reference.h"
#include "flight_phase.h"
#include "estimation.h"

static LoopTimer timer(timeUsBetweenFlightLoops);
static AcsContext data = {};
static AttitudeTracker tiltTracker;
static PadReference padReference;
static FlightPhase flightPhase;
static Estimator estimator(activeFilter());

// TEMPORARY, BENCH ONLY: must be false from launch until landing before any flight
constexpr bool safeToSaveLog = true;

// Bat 12/28/2026 - In the most basic explanation, this whole program is whats called a fixed rate 100Hz superloop
// Bat 12/28/2026 - The program is now bounded and needs to run at a specified frequency
// Bat 12/28/2026 - Synchronous Operations run every 10 ms

// Bat 01/02/2027 - Collector for what flight needs from this loop's data
static PhaseInput makePhaseInput() {
    PhaseInput in;
    in.timeUs = data.sensors.timeUs;

    in.accelIsNew = verticalAccelFrom(data, in.verticalAccelMps2);
    if (data.baroHeight.valid && data.baroHeight.isNew) {
        in.baroHeightM = data.baroHeight.heightM;
        in.baroIsNew = true;
    }
    in.filterValid = data.vertical.valid;
    in.heightM     = data.vertical.heightM;
    in.speedMps    = data.vertical.speedMps;
    in.accelMps2   = data.vertical.accelMps2;
    return in;
}

static void runSyncTasks(){
    // Bat 12/28/2026 - 1. Obtain readings
    readSensors(data.sensors);
    applyCalibration(data.sensors, data.corrected);

    // Bat 12/28/2026 - 2. Raw data is logged at the end of the loop, together with the results (step 8)

    // Bat 12/28/2026 - 3. Filter: find height, speed, acceleration and tilt (use quaternions and kalman filters)
    const bool onPad = data.flight.phase == Phase::Ground && !data.flight.launchSuspected;  // Bat 01/02/2027 - Uses the phase from the last loop. Stops pad corrections as soon as a launch is suspected
    if (boardToRocket.ok) {         // Without the nose direction, tilt stays not valid
        tiltTracker.update(data.corrected.imus[attitudeSettings::imuUsed], onPad);
        data.tilt = tiltTracker.output();
    }
    padReference.update(data.corrected.barometers[padHeightSettings::barometerUsed], onPad);
    data.baroHeight = padReference.output();
    estimator.update(data,onPad);
    data.vertical = estimator.output();

    // Bat 12/28/2026 - 4. Flight State determination
    flightPhase.update(makePhaseInput());
    data.flight = flightPhase.output();
    data.flight.valid = true;

    // Bat 12/28/2026 - 5. Apogee Prediction


    if (timer.loopCount % syncRates::loopsPerControlUpdate == 0){
        // Bat 12/28/2026 - 6. Run the Controller every 4th loop
    }

    // Bat 12/28/2026 - 7. Perform safety checks and then move the tabs
    // Bat 12/28/2026 - 8. Log the raw data and the final results in one row
    const LoopCounts counts = {
        static_cast<uint32_t>(timer.loopCount),
        static_cast<uint32_t>(timer.lateLoops),
        static_cast<uint32_t>(timer.skippedLoops)
    };
    logLoop(data, counts);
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