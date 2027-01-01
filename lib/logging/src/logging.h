#pragma once
#include <stdint.h>
#include "acs_context.h"
#include "sd_writer.h"

struct LoopCounts { uint32_t loop; uint32_t late; uint32_t skipped; };

struct LogHealth {
    CardState card;
    uint32_t rowsSaved;             
    uint32_t rowsLost;              
    uint32_t blocksWritten;
    uint32_t bufferUsedBytes;
    uint32_t fullestBufferBytes;
    uint32_t longestPauseUs;        
};

bool startLogging();                    
void logSensors(const SensorFrame& sensors, const LoopCounts& loop);    
void writeLogInSpareTime(bool safeToSave);  
void stopLogging();                     
const LogHealth& logHealth();