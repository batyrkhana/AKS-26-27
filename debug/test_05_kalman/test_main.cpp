#include "debug_print.h"
#include "vertical_filter.h"
#include "vertical_filters/four_state_filter.h"

class EmptyFilter : public VerticalFilter {
public:
    void reset() override {}
    void step(const FilterInput&, const FilterTrust&) override {}
    void holdOnPad() override {}
    bool correctSpeed(double, double) override { return false; }
    FilterOutput output() const override { return {}; }
    const char* name() const override { return "empty"; }
};

int main() {
    EmptyFilter emptyFilter;
    VerticalFilter& filter = emptyFilter;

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

    std::printf("\nFilter: %s\n%d checks failed\n", filter.name(), failedChecks);
    return failedChecks == 0 ? 0 : 1;
}