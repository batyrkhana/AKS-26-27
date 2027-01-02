#pragma once

// Bat 01/01/2026 - Limits in terms of seconds for changing flight phase. The reason why this is in seconds (s) this year v.s. a set number of consecutive readings is the following
// Bat 01/01/2026 - If the loop rate is different, the amount of readings is consequently going to be different each time
// Bat 01/01/2026 - Keeping the phase transitions in seconds makes it so that the logic is not dependent on teh frequency of the loop
// Bat 01/01/2026 - Hold times are set 5ms under target duration to minimize the possibility of a loop timing mishap from causing an extra cycle
struct PhaseLimits {
    // Bat 01/01/2026 - Transition from Ground -> Burn
    double liftoffAccelMps2  = 20.0;
    double liftoffHeightM    = 40.0;    // Bat 01/01/2026 - From the barometer, barometric altitude gain threshhold in m for liftoff
    double liftoffSpeedMps   = 10.0;    // Bat 01/01/2026 - From the barometer, barometric vertical speed threshhold in m/s for liftoff
    double liftoffHoldS      = 0.015;   // Bat 01/01/2026 - 3 readings at 100 Hz, how long the main liftoff condition must stay true
    double baroLiftoffHoldS  = 0.035;   // Bat 01/01/2026 - Backup that uses only the barometer, so it is stricter, has longer hold time becasue barometers are noisier and dont have confirmation from teh accelerometer
    double suspectTimeoutS   = 0.5;     // Bat 01/01/2026 - Forget a suspected launch if the accelerometer goes quiet, this accounts if there is a random big spike so that there isn't a false launch detection
    double baroSpeedSmoothS  = 0.045;   // Bat 01/01/2026 - Bigger = smoother but slower, the time constant is in (s) to smooth vertical barometric speed, if the value is larger, less noise but more lag

    // Bat 01/01/2026 - Transition from Burn -> Coast
    double burnoutAccelMps2  = 2.0;     // Bat 01/01/2026 - Acceleration threshold in (m/s^2) below which the motor is considered to be done burning
    double burnoutSpeedMps   = 5.0;     // Bat 01/01/2026 - Minimum speed threshold (m/s) for burnout check
    double minimumBurnS      = 1.0;     // Bat 01/01/2026 - Never call burnout earlier than this, prevents burnout to be declared less than 1.0 after liftoff
    double burnoutHoldS      = 0.035;   // Bat 01/01/2026 - 5 readings at 100 Hz, how long the conditions must persist before the transition happens

    // Bat 01/01/2026 - Transition from Coast -> Overshoot
    double targetM           = 1554.48; // Bat 01/01/2026 - 5100 ft. INTEGRATION REMINDER FOR MYSEFL: Move to this year's rocket file later
    double overshootHoldS    = 0.035;   // Bat 01/01/2026 - 5 readings at 100 Hz, how long the flight vehicle must be past the overshoot condition before switching to overshoot, in overshoot tabs fully extend to maximize drag
};