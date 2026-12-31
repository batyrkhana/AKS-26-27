#include "debug_print.h"
#include "vertical_filter.h"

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

    std::printf("\nFilter: %s\n%d checks failed\n", filter.name(), failedChecks);
    return failedChecks == 0 ? 0 : 1;
}