#ifdef ARDUINO
#include "sd_writer.h"
#include <SdFat.h>
#include <stdio.h>

constexpr uint64_t smallestFileBytes = 90000000ULL;     // About 1 hour of today's sensor rows
constexpr unsigned lastFileNumber = 9999;

static SdFs sd;                             // Bat 01/01/2027 - The card
static FsFile logFile;                      // Bat 01/01/2027 - The open log file
static CardState state = CardState::notStarted;
static char fileName[16] = "";
static uint64_t reservedBytes = 0;          // Bat 01/01/2027 - Space claimed on the card
static uint64_t bytesWritten = 0;           // Bat 01/01/2027 - Space used so far
static bool nextWriteStartsFresh = true;    

// Bat 01/01/2027 - Close the file after a problem has occured
static bool stopWith(CardState problem) {
    logFile.close();
    fileName[0] = '\0';
    state = problem;
    return false;
}

// Bat 01/01/2027 - Creates the next unused name: LOG0001.BIN, LOG0002.BIN, ...
static bool openNewFile() {
    for (unsigned number = 1; number <= lastFileNumber; number++) {
        snprintf(fileName, sizeof(fileName), "LOG%04u.BIN", number);
        if (sd.exists(fileName)) continue;

        // Bat 01/01/2027 - O_EXCL makes this fail if the file already exists, thus an old flight is never overwritten
        return logFile.open(fileName, O_WRONLY | O_CREAT | O_EXCL);
    }
    return false;
}

static bool reserveSpace() {
    for (uint64_t bytes = logSettings::fileBytes; bytes >= smallestFileBytes; bytes /= 2) {
        if (logFile.preAllocate(bytes)) {
            reservedBytes = bytes;
            return true;
        }
        if (sd.sdErrorCode() != 0) return false;    // Bat 01/01/2027 - The card itself failed
    }
    return false;
}

bool startCard(const FileHeader& header) {
    state = CardState::notStarted;
    fileName[0] = '\0';
    reservedBytes = 0;
    bytesWritten = 0;
    nextWriteStartsFresh = true;

    // Bat 01/01/2027 - Card fails if the formatting is off or its just broken
    if (!sd.begin(SdioConfig(FIFO_SDIO))) return stopWith(CardState::noCard);

    if (!openNewFile()) return stopWith(CardState::failed);

    if (!reserveSpace()) {
        if (sd.sdErrorCode() != 0) return stopWith(CardState::failed);
        logFile.remove();       
        return stopWith(CardState::full);
    }

    if (logFile.write(&header, sizeof(header)) != sizeof(header)) return stopWith(CardState::failed);
    if (!logFile.sync()) return stopWith(CardState::failed);

    bytesWritten = sizeof(header);
    state = CardState::ready;
    return true;
}

bool cardIsFree() {
    if (state != CardState::ready) return false;
    if (logFile.isBusy()) return false;

    if (nextWriteStartsFresh) {
        uint32_t answer = sd.card()->status();
        if (answer == 0) {
            state = CardState::failed;      // Bat 01/01/2027 - card is cooked
            return false;
        }
        return (answer & CARD_STATUS_READY_FOR_DATA) != 0;
    }
    return true;
}

bool writeBlock(const uint8_t* block512) {
    if (state != CardState::ready) return false;

    // Bat 01/01/2027 - Stop recording if card exceeds the reserved space (MIGHT CHANGE LATER IDK)
    if (bytesWritten + logSettings::blockBytes > reservedBytes) {
        state = CardState::full;
        return false;
    }

    if (logFile.write(block512, logSettings::blockBytes) != logSettings::blockBytes) {
        state = CardState::failed;          // Bat 01/01/2027 - Again might change later but this basically says that if logging has fialed there is no second try so you might lose the logger but maintain flight control
        return false;
    }

    bytesWritten += logSettings::blockBytes;
    nextWriteStartsFresh = false;
    return true;
}