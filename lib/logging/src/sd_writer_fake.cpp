#ifndef ARDUINO
#include "sd_writer.h"
#include "sd_writer_fake.h"
#include <fstream>
#include <stdio.h>

static std::ofstream logFile;
static CardState state = CardState::notStarted;
static char fileName[16] = "";
static uint64_t bytesWritten = 0;
static bool mustRestart = false;
static uint32_t triesInARow = 0;
static uint32_t problems = 0;

static bool fakeMissing = false;
static bool fakeBusy = false;
static bool fakeBroken = false;
static uint64_t fakeSpace = logSettings::fileBytes;

void setFakeCardMissing(bool missing) { fakeMissing = missing; }
void setFakeCardBusy(bool busy) { fakeBusy = busy; }
void setFakeCardBroken(bool broken) { fakeBroken = broken; }
void setFakeCardSpace(uint64_t bytes) { fakeSpace = bytes; }

static bool stopWith(CardState problem) {
    logFile.close();
    fileName[0] = '\0';
    state = problem;
    return false;
}

static bool openNewFile() {
    for (unsigned number = 1; number <= 9999; number++) {
        snprintf(fileName, sizeof(fileName), "LOG%04u.BIN", number);
        if (std::ifstream(fileName).is_open()) continue;    
        logFile.clear();
        logFile.open(fileName, std::ios::binary);
        return logFile.is_open();
    }
    return false;
}

// Bat 01/01/2027 - Give up if too many problems in a row
static void noteProblem() {
    problems++;
    triesInARow++;
    mustRestart = true;
    if (triesInARow > logSettings::mostCardTries) state = CardState::failed;
}

bool startCard(const FileHeader& header) {
    state = CardState::notStarted;
    fileName[0] = '\0';
    bytesWritten = 0;
    mustRestart = false;
    triesInARow = 0;
    problems = 0;

    if (fakeMissing) return stopWith(CardState::noCard);
    if (fakeBroken) return stopWith(CardState::failed);
    if (fakeSpace < sizeof(header)) return stopWith(CardState::full);
    if (!openNewFile()) return stopWith(CardState::failed);

    logFile.write(reinterpret_cast<const char*>(&header), sizeof(header));
    logFile.flush();
    if (!logFile.good()) return stopWith(CardState::failed);

    bytesWritten = sizeof(header);
    state = CardState::ready;
    return true;
}

bool cardIsFree() {
    if (state != CardState::ready) return false;
    if (mustRestart) {
        if (fakeBroken) noteProblem();
        else mustRestart = false;
        return false;
    }
    return !fakeBusy;
}

bool writeBlock(const uint8_t* block512) {
    if (state != CardState::ready || mustRestart) return false;

    if (bytesWritten + logSettings::blockBytes > fakeSpace) {
        state = CardState::full;
        return false;
    }

    if (!fakeBroken) logFile.write(reinterpret_cast<const char*>(block512), logSettings::blockBytes);
    if (fakeBroken || !logFile.good()) {
        noteProblem();
        return false;
    }

    triesInARow = 0;
    bytesWritten += logSettings::blockBytes;
    return true;
}

bool saveProgress() {
    if (state != CardState::ready || mustRestart) return false;
    if (!fakeBroken) logFile.flush();
    if (fakeBroken || !logFile.good()) {
        noteProblem();
        return false;
    }
    return true;
}

void closeCard() {
    if (!logFile.is_open()) return;
    logFile.close();           
    fileName[0] = '\0';
    if (state == CardState::ready) state = CardState::notStarted;
}

CardState cardState() { return state; }
uint32_t cardProblems() { return problems; }
const char* cardFileName() { return fileName; }
#endif
