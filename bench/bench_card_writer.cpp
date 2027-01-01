// Board test for the card writer, sd_writer.cpp. It needs only the Teensy and an SD card.
// Type one letter in the serial monitor (115200) and press Enter:
//   s = start the card   w = write for 60 s   v = save   c = close   x = stop writing
// It never deletes anything. Every start makes a new LOG file.
#include <Arduino.h>
#include "sd_writer.h"

constexpr uint32_t bytesPerSecond = 120000;     // About what the finished logger will write
constexpr uint32_t testUs         = 60000000;   // 60 s
constexpr uint32_t loopUs         = 10000;      // 100 loops per second, like the flight code

// In RAM2, like the real logger's memory. The header is too big for the stack
DMAMEM alignas(4) static uint8_t block[logSettings::blockBytes];
DMAMEM static FileHeader header;

struct WriteResult {
    uint32_t loops;
    uint32_t lateLoops;             // Bat 01/01/2027 - Started more than one whole loop late
    uint32_t longestWriteUs;        // Bat 01/01/2027 - Longest single writeBlock()
    uint32_t longestCheckUs;        // Bat 01/01/2027 - Longest single cardIsFree()
    uint32_t longestBusyUs;         // Bat 01/01/2027 - Longest time card is busy
    uint32_t mostBytesWaiting;      // Bat 01/01/2027 - How full the logger's memory would have been
};

static uint32_t blocksInFile = 0;

static const char* stateName(CardState state) {
    switch (state) {
        case CardState::notStarted: return "not started";
        case CardState::ready:      return "ready";
        case CardState::noCard:     return "NO CARD";
        case CardState::full:       return "FULL";
        case CardState::failed:     return "FAILED";
    }
    return "unknown";
}

static void fillBlock(uint32_t number) {
    memcpy(block, &number, sizeof(number));
    for (size_t i = sizeof(number); i < sizeof(block); i++) block[i] = (uint8_t)(number + i);
}

static void keepLongest(uint32_t& longest, uint32_t value) {
    if (value > longest) longest = value;
}

// ---------- s, v and c ----------
static void startTest() {
    closeCard();                    
    blocksInFile = 0;
    fillFileHeader(header, (uint16_t)micros());
    const uint32_t begin = micros();
    startCard(header);
    const uint32_t took = micros() - begin;
    Serial.printf("Start: %s, file '%s', took %.1f ms\n", stateName(cardState()), cardFileName(), took / 1000.0f);
}

static void saveTest() {
    const uint32_t begin = micros();
    const bool saved = saveProgress();
    Serial.printf("Save: %s, took %.1f ms\n", saved ? "OK" : stateName(cardState()), (micros() - begin) / 1000.0f);
}

static void closeTest() {
    if (cardFileName()[0] == '\0') {
        Serial.println("Close: no file is open");
        return;
    }
    const uint32_t begin = micros();
    closeCard();
    Serial.printf("Close: %s, took %.1f ms. The file should be %lu bytes (%lu blocks)\n", stateName(cardState()),
                  (micros() - begin) / 1000.0f, (unsigned long)(sizeof(header) + blocksInFile * sizeof(block)),
                  (unsigned long)blocksInFile);
}

// ---------- w ----------
static void printResult(const WriteResult& r, bool finished) {
    Serial.printf("\nCard: %s. Loops: %lu, late: %lu. Blocks in file: %lu\n", stateName(cardState()),
                  (unsigned long)r.loops, (unsigned long)r.lateLoops, (unsigned long)blocksInFile);
    Serial.printf("Longest: write %lu us, check %lu us, busy %lu us\n", (unsigned long)r.longestWriteUs,
                  (unsigned long)r.longestCheckUs, (unsigned long)r.longestBusyUs);
    Serial.printf("Most bytes waiting: %lu of %lu. Card problems: %lu\n", (unsigned long)r.mostBytesWaiting,
                  (unsigned long)logSettings::bufferBytes, (unsigned long)cardProblems());

    const bool passed = finished && cardState() == CardState::ready && r.lateLoops == 0
                        && r.mostBytesWaiting < logSettings::bufferBytes && cardProblems() == 0;
    Serial.println(passed ? "WRITE TEST: PASS" : "WRITE TEST: FAIL (expected if you pulled the card or stopped it)");
}

static void writeTest() {
    if (cardState() != CardState::ready) {
        Serial.println("Type s first.");
        return;
    }
    Serial.println("Writing for 60 s. For the pull test, take the card out now. x stops it.");

    WriteResult r = {};
    const uint32_t firstBlock = blocksInFile;
    const uint32_t begin = micros();
    uint32_t nextLoopUs = loopUs;           
    uint32_t busySince = 0;
    bool wasBusy = false;
    bool finished = true;

    while (true) {
        const uint32_t now = micros() - begin;
        if (now >= testUs) break;

        // The pretend flight loop, 100 times per second
        if (now >= nextLoopUs) {
            r.loops++;
            if (now - nextLoopUs > loopUs) {
                r.lateLoops++;
                nextLoopUs = now;         
            }
            nextLoopUs += loopUs;
            if (r.loops % 100 == 0) {
                Serial.printf("%lu s: %s, %lu blocks\n", (unsigned long)(r.loops / 100), stateName(cardState()),
                              (unsigned long)blocksInFile);
            }
            if (Serial.available() && Serial.read() == 'x') {
                finished = false;
                break;
            }
        }
        if (cardState() != CardState::ready) continue;      

        // Bat 01/01/2027 - Calculate simulated backlog of information
        const uint32_t blocksDue = (uint32_t)((uint64_t)now * bytesPerSecond / 1000000 / sizeof(block));
        const uint32_t blocksWaiting = blocksDue - (blocksInFile - firstBlock);
        keepLongest(r.mostBytesWaiting, blocksWaiting * sizeof(block));
        if (blocksWaiting == 0) continue;

        // Bat 01/01/2027 - check if card i sready
        const uint32_t beforeCheck = micros();
        const bool isFree = cardIsFree();
        keepLongest(r.longestCheckUs, micros() - beforeCheck);
        if (!isFree) {
            if (!wasBusy) busySince = beforeCheck;
            wasBusy = true;
            keepLongest(r.longestBusyUs, micros() - busySince);
            continue;
        }
        wasBusy = false;

        fillBlock(blocksInFile);
        const uint32_t beforeWrite = micros();
        if (writeBlock(block)) blocksInFile++;
        keepLongest(r.longestWriteUs, micros() - beforeWrite);
    }
    printResult(r, finished);
}

static void printMenu() {
    Serial.println("\ns = start   w = write 60 s   v = save   c = close   x = stop writing");
}

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 5000) {}
    printMenu();
}

void loop() {
    if (!Serial.available()) return;
    const char key = Serial.read();
    if (key == 's') startTest();
    else if (key == 'w') writeTest();
    else if (key == 'v') saveTest();
    else if (key == 'c') closeTest();
    else return;                           
    printMenu();
}
