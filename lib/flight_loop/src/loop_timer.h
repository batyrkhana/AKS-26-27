#pragma once
#include <stdint.h>

// Bat 12/28/2026 - The following code is a fixed-period loop scheduler. 
// Why we need it: you need to know when an operation is supposed to execute 
// Thus, this program goes and tracks whether the processor holds up to the workload and if it skips loops (overflows)

class LoopTimer {
    // Bat 12/28/2026 - public variables expose the rest of the program to the information contained within
    public:
        // Bat 12/28/2026 - Constructor: Initializes time between consecutive loops
        explicit LoopTimer(uint32_t timeUsBetweenLoops) : period(timeUsBetweenLoops) {}

        // Bat 12/28/2026 - This tells when the first loop execution happens
        void start(uint64_t timeNow) { nextStart = timeNow + period; }

        // Bat 12/28/2026 - Determines when its time to execute, tracks missed loops, and updates next execution time
        bool ready(uint64_t timeNow) {
            if (timeNow < nextStart) return false; 

            const uint64_t missed = (timeNow - nextStart) / period; 
            skippedLoops += missed;

            nextStart += (missed + 1) * period;
            startedAt = timeNow; 
            loopCount++;
            return true;
        }

        // Bat 12/28/2026 - Determines execution time
        void finish(uint64_t timeNow) {
            const uint64_t timeTaken = timeNow - startedAt;
            if (timeTaken > longestLoopUs) longestLoopUs = timeTaken;
            if (timeNow > nextStart) lateLoops++;
        }

        uint64_t loopCount      = 0;
        uint64_t lateLoops      = 0;
        uint64_t skippedLoops   = 0;
        uint64_t longestLoopUs  = 0;

    // Bat 12/28/2026 - Private variables are only kept within the internal scheduling state
    private: 
        uint64_t period;
        uint64_t nextStart = 0 ;
        uint64_t startedAt = 0 ; 
};

