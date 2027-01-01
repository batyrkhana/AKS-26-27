#pragma once
#include <stddef.h>
#include <stdint.h>

// Bat 01/01/2027 - This is whats called a ring buffer: rows go in, 512-byte blocks come out
class LogBuffer {
    public:
        LogBuffer(uint8_t* memory, size_t memoryBytes) : memory(memory), capacity(memoryBytes) {}

        bool add(const void* row, size_t bytes);    // Bat 01/01/2027 - False if the whole row does not fit
        size_t bytesUsed() const { return used; }

        const uint8_t* nextBlock() const;           
        void blockWritten();                        // Bat 01/01/2027 - Removes that block once it is on the card
        size_t copyLastBytes(uint8_t* block512);    // Bat 01/01/2027 - At shutdown: the last piece, filled with zeros

    private:
        uint8_t* memory;
        size_t capacity;
        size_t writeAt = 0;
        size_t readAt  = 0;                         // Bat 01/01/2027 - Always a multiple of 512
        size_t used    = 0;
};