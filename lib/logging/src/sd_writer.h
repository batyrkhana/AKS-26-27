#pragma once
#include <stddef.h>
#include <stdint.h>
#include "log_record.h"

enum class CardState : uint8_t { notStarted, ready, noCard, full, failed };

bool startCard(const FileHeader& header);   // Bat 01/01/2027 - Only call in setup(), this thing just makes a new file
bool cardIsFree();                          // Bat 01/01/2027 - True if the card can take a block now
bool writeBlock(const uint8_t* block512);   // Bat 01/01/2027 - Writes exactly 512 bytes
bool saveProgress();                        // Bat 01/01/2027 - Should only be called when it is safe to do so 
void closeCard();                           // Bat 01/01/2027 - Only after landing
CardState cardState();

uint32_t cardProblems();                    // Bat 01/01/2027 - How many times a write or save went wrong
const char* cardFileName();                 // Bat 01/01/2027 - "" if no file is open