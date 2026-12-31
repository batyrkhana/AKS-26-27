#include "debug_print.h"
#include "trust_table.h"
#include "vertical_filter.h"
#include "vertical_filters/four_state_filter.h"

int main() {
    FourStateFilter realFilter;
    VerticalFilter& filter = realFilter;

    checkClose("starts at height 0", filter.output().height, 0.0, 0.000001);
    checkClose("starts as not valid", filter.output().valid, 0.0, 0.000001);
    checkClose("default trust is 1", FilterTrust{}.accelNoiseScale, 1.0, 0.000001);
    
    FourStateFilter fourState;
    fourState.reset();
    fourState.setEstimate(0.0, 100.0, 20.0, 0.0);
    fourState.predict(0.01, 1.2);
    checkClose("predicted height", fourState.output().height, 1.001, 0.000001);
    checkClose("predicted speed", fourState.output().speed, 100.2, 0.000001);
    checkClose("predicted accel", fourState.output().accel, 20.0, 0.000001);
    checkClose("predicted bias", fourState.output().accelBias, 0.0, 0.000001);

    checkClose("height uncertainty", fourState.uncertaintyAt(0, 0), 1000.1, 0.000001);
    checkClose("speed uncertainty", fourState.uncertaintyAt(1, 1), 1000.001144, 0.000001);
    checkClose("accel uncertainty", fourState.uncertaintyAt(2, 2), 11.44, 0.000001);
    checkClose("bias uncertainty", fourState.uncertaintyAt(3, 3), 4.000025, 0.000001);
    checkClose("height and speed are linked", fourState.uncertaintyAt(0, 1), 10.000006, 0.000001);
    checkClose("grid is symmetric", fourState.uncertaintyAt(1, 0), fourState.uncertaintyAt(0, 1), 0.0);

    checkClose("accel 21 is used", fourState.correctWithAccel(21.0, 0.7, 4.0), 1.0, 0.0);
    checkClose("corrected height", fourState.output().height, 1.001036, 0.000001);
    checkClose("corrected speed", fourState.output().speed, 100.207181, 0.000001);
    checkClose("corrected accel", fourState.output().accel, 20.718141, 0.000001);
    checkClose("corrected bias", fourState.output().accelBias, 0.251100, 0.000001);

    checkClose("accel 500 is rejected", fourState.correctWithAccel(500.0, 0.7, 4.0), 0.0, 0.0);
    checkClose("NaN is rejected", fourState.correctWithAccel(NAN, 0.7, 4.0), 0.0, 0.0);
    checkClose("rejected readings change nothing", fourState.output().accel, 20.718141, 0.000001);

    checkClose("height 2 is used", fourState.correctWithHeight(2.0, 1.0, 3.5), 1.0, 0.0);
    checkClose("height moves to the barometer", fourState.output().height, 1.999002, 0.000001);
    checkClose("height reading also fixes speed", fourState.output().speed, 100.217160, 0.000001);

    checkClose("surer about height", fourState.uncertaintyAt(0, 0), 0.999001, 0.000001);
    checkClose("surer about speed", fourState.uncertaintyAt(1, 1), 999.900432, 0.000001);
    checkClose("surer about accel", fourState.uncertaintyAt(2, 2), 3.224470, 0.000001);
    checkClose("surer about bias", fourState.uncertaintyAt(3, 3), 2.995620, 0.000001);

    // Bat 12/31/2026 - Sit on the pad for 10 s with a 0.3 m/s^2 accelerometer error
    FilterInput input;
    input.verticalAccel = 0.3;
    input.accelIsNew = true;
    input.heightIsNew = true;
    for (int i = 0; i < 1000; i++) {
        filter.step(input, FilterTrust{});
        filter.holdOnPad();
    }
    checkClose("pad height stays near 0", filter.output().height, 0.0, 0.05);
    checkClose("pad speed stays near 0", filter.output().speed, 0.0, 0.05);
    checkClose("valid after a height reading", filter.output().valid, 1.0, 0.0);
    checkClose("both sensors were used", filter.output().accelUsed && filter.output().heightUsed, 1.0, 0.0);

    // Bat 12/31/2026 - If there are no new readings, the kalman filter should only predict and become less sure 
    const double unsureBefore = realFilter.uncertaintyAt(0, 0);
    input.accelIsNew = false;
    input.heightIsNew = false;
    filter.step(input, FilterTrust{});
    checkClose("no reading, none used", filter.output().accelUsed || filter.output().heightUsed, 0.0, 0.0);
    checkClose("no reading, less sure", realFilter.uncertaintyAt(0, 0) > unsureBefore, 1.0, 0.0);

    // Bat 12/31/2026 - A barometer speed should pull the speed toward it
    checkClose("speed 0.2 is used", filter.correctSpeed(0.2, 0.1), 1.0, 0.0);
    checkClose("speed moves up", filter.output().speed > 0.0, 1.0, 0.0);

    const FilterTrust ground = trustFor(Phase::Ground, false);
    checkClose("ground trusts the barometer more", ground.baroNoiseScale, 0.75, 0.0);
    checkClose("ground expects little movement", ground.processNoiseScale, 0.4, 0.0);

    const FilterTrust burn = trustFor(Phase::Burn, false);
    checkClose("burn trusts accel less", burn.accelNoiseScale, 2.2, 0.0);
    checkClose("burn trusts the barometer less", burn.baroNoiseScale, 3.0, 0.0);
    checkClose("burn expects fast changes", burn.processNoiseScale, 2.5, 0.0);

    const FilterTrust coast = trustFor(Phase::Coast, false);
    checkClose("coast is normal", coast.accelNoiseScale * coast.baroNoiseScale * coast.processNoiseScale, 1.0, 0.0);
    checkClose("overshoot matches coast", trustFor(Phase::Overshoot, false).baroNoiseScale, coast.baroNoiseScale, 0.0);
    checkClose("descent trusts accel less", trustFor(Phase::Descent, false).accelNoiseScale, 1.2, 0.0);

    const FilterTrust moving = trustFor(Phase::Coast, true);
    checkClose("moving tabs: trust the barometer less", moving.baroNoiseScale, 3.0, 0.0);
    checkClose("moving tabs: stricter limit", moving.baroLimitSigma, 2.5, 0.0);
    checkClose("unknown state acts like coast", trustFor(static_cast<Phase>(99), false).baroNoiseScale, 1.0, 0.0);

    std::printf("\nFilter: %s\n%d checks failed\n", filter.name(), failedChecks);
    return failedChecks == 0 ? 0 : 1;
}