#pragma once
#include <stddef.h>
#include <stdint.h>

namespace logSettings {
    constexpr size_t   blockBytes        = 512;               
    constexpr size_t   bufferBytes       = 512 * blockBytes;  
    constexpr uint64_t fileBytes         = 1500000000ULL;     
    constexpr uint32_t timeUsBetweenSaves = 5000000;          

    constexpr uint32_t timeUsBetweenCardTries = 100000;     // Bat 01/01/2027 - Try again every 0.1 s
    constexpr uint32_t mostCardTries          = 20;         // Bat 01/01/2027 - Give up after this many in a row
    constexpr uint32_t longestCardWaitUs      = 50000;      // Bat 01/01/2027 - Give up fully if the loop waits this long
}