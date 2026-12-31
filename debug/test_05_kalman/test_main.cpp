#include "debug_print.h"

int main() {
    checkClose("this should pass", 2.0 + 2.0, 4.0, 0.000001);

    std::printf("\n%d checks failed\n", failedChecks);
    return failedChecks == 0 ? 0 : 1;
}