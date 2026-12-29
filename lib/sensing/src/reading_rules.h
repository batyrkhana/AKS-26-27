// Bat 12/28/2026 - What is this file: 
// Bat 12/28/2026 - This file is supposed to decide what to do with each sensor reading.
// Bat 12/28/2026 - Idea is this: either save the new one or keep last good one
// Bat 12/28/2026 - Basically it runs a function that checks for each sensor in each loop if its new and good

#pragma once
#include "settings.h"

template <typename Reading>
void saveReading(Reading& saved, Reading latest, uint64_t timeNow) {
    if (latest.isNew && latest.worked) {
        latest.timeUs       = timeNow;
        latest.newCount     = saved.newCount + 1;
        saved = latest;
        return;
    }

    // Bat 12/28/2026 - If there are no new readings keep old numbers label them as old
    // Bat 12/28/2026 - Basically this here is a freshness checker
    saved.isNew = false;
    if (timeNow - saved.timeUs > maxReadingAgeUs) saved.worked = false;
}