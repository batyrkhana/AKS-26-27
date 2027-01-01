#pragma once
#include <stddef.h>
#include <stdint.h>

namespace logSettings {
    constexpr size_t   blockBytes        = 512;               
    constexpr size_t   bufferBytes       = 512 * blockBytes;  
    constexpr uint64_t fileBytes         = 1500000000ULL;     
    constexpr uint32_t timeUsBetweenSaves = 5000000;          
}