#ifdef ARDUINO
#include "sd_writer.h"
#include <SdFat.h>
#include <stdio.h>
#include <string.h>
#include "board_clock.h"

constexpr uint64_t smallestFileBytes = 90000000ULL;     // About 1 hour of today's sensor rows
constexpr unsigned lastFileNumber = 9999;

static SdFs sd;                             // Bat 01/01/2027 - The card
static FsFile logFile;                      // Bat 01/01/2027 - The open log file
static CardState state = CardState::notStarted;
static char fileName[16] = "";
static uint64_t reservedBytes = 0;          // Bat 01/01/2027 - Space claimed on the card
static uint64_t bytesWritten = 0;           // Bat 01/01/2027 - Space used so far
static bool nextWriteStartsFresh = true;    

// Bat 01/01/2027 - What happens after a problem is encountered
alignas(4) static uint8_t lastBlock[logSettings::blockBytes];   // Bat 01/01/2027 - The card can lose it after saying yes
static bool mustRestart = false;
static uint32_t triesInARow = 0;
static uint32_t problems = 0;
static uint64_t nextTryUs = 0;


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
    mustRestart = false;
    triesInARow = 0;
    problems = 0;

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

    memcpy(lastBlock, reinterpret_cast<const uint8_t*>(&header) + sizeof(header) - sizeof(lastBlock), sizeof(lastBlock));
    bytesWritten = sizeof(header);
    state = CardState::ready;
    return true;
}

// Bat 01/01/2027 - conditions for retrying / whether the write should give up or nah
static void noteProblem() {
    problems++;
    triesInARow++;
    if (triesInARow > logSettings::mostCardTries) {
        state = CardState::failed;
        return;
    }
    static_cast<SdioCard*>(sd.card())->stopTransmission(false);     // Bat 01/01/2027 - Ends the broken write
    mustRestart = true;
    nextTryUs = currentMicros() + logSettings::timeUsBetweenCardTries;
}

static bool sendBlock(const uint8_t* block512) {
    const uint64_t startUs = currentMicros();
    if (logFile.write(block512, logSettings::blockBytes) == logSettings::blockBytes) return true;

    if (currentMicros() - startUs > logSettings::longestCardWaitUs) {
        problems++;
        state = CardState::failed;
    } else {
        noteProblem();
    }
    return false;
}

static bool cardAnswers() {
    return (sd.card()->status() & CARD_STATUS_READY_FOR_DATA) != 0;     // Bat 01/01/2027 - If there is no card then the status is 0
}

// Bat 01/01/2027 - Contingency plan if a write failed
static void tryRestart() {
    if (currentMicros() < nextTryUs) return;
    if (logFile.isBusy() || !cardAnswers() || !logFile.seekSet(bytesWritten - sizeof(lastBlock))) {
        noteProblem();
        return;
    }
    if (sendBlock(lastBlock)) mustRestart = false;
}

// Bat 01/01/2027 - Safety check if it is safe to send in the next block of data
bool cardIsFree() {
    if (state != CardState::ready) return false;
    if (mustRestart) {
        tryRestart();
        return false;       
    }
    if (logFile.isBusy()) return false;

    if (nextWriteStartsFresh && !cardAnswers()) {
        if (sd.card()->status() == 0) noteProblem();
        return false;
    }
    return true;
}

bool writeBlock(const uint8_t* block512) {
    if (state != CardState::ready || mustRestart) return false;

    // Bat 01/01/2027 - Stop recording if card exceeds the reserved space (MIGHT CHANGE LATER IDK)
    if (bytesWritten + logSettings::blockBytes > reservedBytes) {
        state = CardState::full;
        return false;
    }
    if (!sendBlock(block512)) return false;

    // Bat 01/01/2027 - A second good write in a row proves that the one before it arrived
    if (!nextWriteStartsFresh) triesInARow = 0;
    nextWriteStartsFresh = false;
    memcpy(lastBlock, block512, sizeof(lastBlock));
    bytesWritten += logSettings::blockBytes;
    return true;
}

bool saveProgress() {
    if (state != CardState::ready || mustRestart) return false;

    nextWriteStartsFresh = true;
    if (!logFile.sync()) {
        noteProblem();
        return false;
    }
    return true;
}

void closeCard() {
    if (!logFile.isOpen()) return;

    SdioCard* card = static_cast<SdioCard*>(sd.card());
    if (state == CardState::ready && (mustRestart || !card->syncDevice())) {
        problems++;
        card->stopTransmission(true);
        if (logFile.seekSet(bytesWritten - sizeof(lastBlock))) logFile.write(lastBlock, sizeof(lastBlock));
    }

    bool trimmed = logFile.truncate();      // Bat 01/01/2027 - Cuts the file where the last block ended
    bool saved   = logFile.sync();
    bool closed  = logFile.close();
    fileName[0] = '\0';

    if (!trimmed || !saved || !closed) state = CardState::failed;
    else if (state == CardState::ready) state = CardState::notStarted;     // Bat 01/01/2027 - full and failed stay visible
}

CardState cardState() { return state; }
uint32_t cardProblems() { return problems; }
const char* cardFileName() { return fileName; }
#endif
