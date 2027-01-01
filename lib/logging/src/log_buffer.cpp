#include "log_buffer.h"
#include "settings/logging.h"
#include <string.h>

// Bat 01/01/2027 - copy a row of sensor data into a waiting area where the rows sit in memory until SD card is ready
using logSettings::blockBytes;

bool LogBuffer::add(const void* row, size_t bytes) {
    if (bytes > capacity - used) return false;

    // Bat 01/01/2027 - How much fits before end
    const size_t roomBeforeEnd = capacity - writeAt;
    const size_t firstPart = bytes < roomBeforeEnd ? bytes : roomBeforeEnd; 
    // Bat 01/01/2027 - treat row as plain bytes
    const uint8_t* rowBytes = static_cast<const uint8_t*>(row);
    memcpy(memory + writeAt, rowBytes, firstPart);              // Bat 01/01/2027 - memcpy fills copies bytes, here first line fills up to end
    memcpy(memory, rowBytes + firstPart, bytes - firstPart);    // Bat 01/01/2027 - here whatever is remaining is put at the start of next line

    writeAt = (writeAt + bytes) % capacity;
    used += bytes;
    return true;
}

// Bat 01/01/2027 - show the card writer where the oldest 512 bytes are
const uint8_t* LogBuffer::nextBlock() const {
    if (used < blockBytes) return nullptr;     
    return memory + readAt;
}

// Bat 01/01/2027 - Once said oldest bytes are in the card, remove them from the memory
void LogBuffer::blockWritten() {
    if (used < blockBytes) return;           
    readAt = (readAt + blockBytes) % capacity;
    used -= blockBytes;
}

// Bat 01/01/2027 - Establish conditions for copying last bytes at shutdown
size_t LogBuffer::copyLastBytes(uint8_t* block512) {
    memset(block512, 0, blockBytes);                // Bat 01/01/2027 - Fill the block with zeros first
    if (used == 0 || used >= blockBytes) return 0;  // Bat 01/01/2027 - Nothing left, or full blocks must go first

    const size_t realBytes = used;
    memcpy(block512, memory + readAt, realBytes);

    readAt = (readAt + blockBytes) % capacity;      // Bat 01/01/2027 - This keeps readAt a multiple of 512
    writeAt = readAt;
    used = 0;
    return realBytes;
}