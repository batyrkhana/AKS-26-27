// Bat 12/31/2026 - SD card bench test for the Teensy 4.1's built-in card slot.
// Bat 12/31/2026 - It answers one question: is this card good enough for the flight logger?
// Bat 12/31/2026 - It runs once after power-on and takes about 35 seconds. Read the results in the serial monitor (115200).
// Bat 12/31/2026 - It never deletes or overwrites anything: every run makes new files, named SDTEST00.TXT, SDSPD00.BIN and so on.

#ifdef ARDUINO
#include <Arduino.h>
#include <SdFat.h>
#include <string.h>

// Bat 12/31/2026 - Test before logger exists
constexpr size_t   blockBytes        = 512;             // Bat 12/31/2026 - SD cards are written in 512-byte blocks
constexpr uint32_t loggerBufferBytes = 512 * blockBytes; // Bat 12/31/2026 - 256 KB: what the logger can hold while the card is busy
constexpr uint32_t bytesPerSecond    = 120000;          // Bat 12/31/2026 - About what the finished logger will write
constexpr uint64_t reservedBytes     = 1500000000ULL;   // Bat 12/31/2026 - 1.5 GB, the same as a real flight file
constexpr uint32_t speedTestUs       = 30000000;        // Bat 12/31/2026 - 30 s
constexpr uint32_t catchUpUs         = 10000000;        // Bat 12/31/2026 - Up to 10 s more to write everything still waiting

// Bat 12/31/2026 - The longest pause the logger's memory can cover: 262,144 bytes / 120,000 bytes per second = 2.18 s
constexpr uint32_t longestAllowedPauseUs = (uint64_t)loggerBufferBytes * 1000000 / bytesPerSecond;
constexpr uint32_t plannedPauseUs        = 500000;      // Bat 12/31/2026 - The logger's design expects pauses under 0.5 s

struct SpeedResult {
    uint32_t blocksWritten;
    uint32_t testUs;
    uint32_t longestWriteUs;        // Bat 12/31/2026 - Longest single write
    uint32_t longestBusyUs;         // Bat 12/31/2026 - Longest time the card said "busy"
    uint32_t mostBytesWaiting;      // Bat 12/31/2026 - How full the logger's memory would have been
    bool     writeFailed;
    bool     neverCaughtUp;         // Bat 12/31/2026 - Data was still waiting 10 s after the test should have ended
};

SdFs card;
bool cardPassed  = false;
bool filePassed  = false;
bool speedPassed = false;
uint32_t timeLastSummaryMs = 0;

// Bat 12/31/2026 - STEP 1: Check if there is a card
bool checkCard() {
    Serial.println("\n1. CARD");
    if (!card.cardBegin(SdioConfig(FIFO_SDIO))) {
        Serial.println("   No card found. Push it all the way in, then unplug and replug the USB cable.");
        return false;
    }
    const double sizeGB = card.card()->sectorCount() * 512.0 / 1e9;
    Serial.printf("   Card found: %.1f GB\n", sizeGB);

    if (!card.volumeBegin()) {
        Serial.println("   The card works, but its format cannot be read. Format it as FAT32 on a laptop.");
        return false;
    }
    if (card.fatType() == FAT_TYPE_EXFAT) {
        Serial.println("   Format: exFAT. This test works, but FAT32 is safer if power is lost (see the guide).");
    } else {
        Serial.printf("   Format: FAT%d\n", card.fatType());
    }
    return true;
}

// Bat 12/31/2026 - Tries number 00, 01, 02... until a name is free. This basicaly prevents an old file form being overwritten
// Bat 12/31/2026 - O_EXCL prevents an already created file from being opened
bool openNewFile(FsFile& file, char* name, size_t nameBytes, const char* pattern) {
    for (int number = 0; number < 100; number++) {
        snprintf(name, nameBytes, pattern, number);
        if (card.exists(name)) continue;
        return file.open(name, O_RDWR | O_CREAT | O_EXCL);
    }
    Serial.println("   All 100 test names are used. Move the old SDTEST and SDSPD files off the card.");
    return false;
}

// Bat 12/31/2026 - STEP 2: Check if the data exists after it was written
bool writeTextFile(char* name, size_t nameBytes, const char* text, size_t textBytes) {
    FsFile file;
    if (!openNewFile(file, name, nameBytes, "SDTEST%02d.TXT")) return false;
    const bool written = file.write(text, textBytes) == textBytes;
    const bool closed  = file.close();
    return written && closed;
}

bool textFileMatches(const char* name, const char* text, size_t textBytes) {
    FsFile file;
    if (!file.open(name, O_RDONLY)) return false;

    bool same = file.fileSize() == textBytes;
    for (size_t i = 0; i < textBytes && same; i++) {
        const int byteRead = file.read();       // -1 if there is nothing left to read
        same = byteRead == (uint8_t)text[i];
        if (!same) Serial.printf("   Byte %u is wrong\n", (unsigned)i);
    }
    file.close();
    return same;
}

bool checkFile() {
    Serial.println("\n2. WRITE AND READ BACK");
    static char text[1200];
    size_t textBytes = 0;
    for (int line = 1; line <= 20; line++) {
        textBytes += snprintf(text + textBytes, sizeof(text) - textBytes,
            "Line %02d of the ZENITH SD card test\r\n", line);
    }

    char name[16] = "";
    if (!writeTextFile(name, sizeof(name), text, textBytes)) {
        Serial.println("   FAIL: the file could not be written");
        return false;
    }
    // Bat 12/31/2026 - Clear the last block that was written by the card
    if (!card.begin(SdioConfig(FIFO_SDIO)) || !textFileMatches(name, text, textBytes)) {
        Serial.printf("   FAIL: %s did not read back the same\n", name);
        return false;
    }
    Serial.printf("   PASS: %s, all %u bytes match\n", name, (unsigned)textBytes);
    return true;
}

// Bat 12/31/2026 - STEP 3: Determine if the card can keep up with the information coming in 
// Bat 12/31/2026 - This part simulates logger behavior
SpeedResult writeForThirtySeconds(FsFile& file) {
    SpeedResult result = {};
    alignas(4) static uint8_t block[blockBytes];
    memset(block, 0xA5, sizeof(block));

    bool wasBusy = false;
    uint32_t busyStartUs = 0;
    const uint32_t startUs = micros();

    while (true) {
        const uint32_t nowUs = micros();
        const uint64_t bytesMade = (uint64_t)(nowUs - startUs) * bytesPerSecond / 1000000;
        const uint32_t bytesWaiting = bytesMade - (uint64_t)result.blocksWritten * blockBytes;
        result.mostBytesWaiting = max(result.mostBytesWaiting, bytesWaiting);

        // After 30 s, stop only when the card has caught up. This also catches a long pause at the very end.
        const uint32_t elapsedUs = nowUs - startUs;
        if (elapsedUs >= speedTestUs && bytesWaiting < blockBytes) break;
        if (elapsedUs >= speedTestUs + catchUpUs) {
            result.neverCaughtUp = true;
            break;
        }

        if (file.isBusy()) {
            if (!wasBusy) busyStartUs = nowUs;
            wasBusy = true;
            result.longestBusyUs = max(result.longestBusyUs, (uint32_t)(micros() - busyStartUs));
            continue;
        }
                wasBusy = false;
        if (bytesWaiting < blockBytes) continue;

        memcpy(block, &result.blocksWritten, sizeof(result.blocksWritten));     // Makes every block different
        const uint32_t writeStartUs = micros();
        const bool written = file.write(block, blockBytes) == blockBytes;
        result.longestWriteUs = max(result.longestWriteUs, (uint32_t)(micros() - writeStartUs));
        if (!written) {
            result.writeFailed = true;
            break;
        }
        result.blocksWritten++;
    }
    result.testUs = micros() - startUs;
    return result;
}
bool judgeSpeed(const SpeedResult& result) {
    const uint32_t longestPauseUs = max(result.longestWriteUs, result.longestBusyUs);
    const double averageKBs = result.blocksWritten * (double)blockBytes / 1000.0 / (result.testUs / 1e6);

    Serial.printf("   Average speed:        %.1f KB/s (wanted about %.0f)\n", averageKBs, bytesPerSecond / 1000.0);
    Serial.printf("   Longest single write: %.3f ms\n", result.longestWriteUs / 1000.0);
    Serial.printf("   Longest busy period:  %.3f ms\n", result.longestBusyUs / 1000.0);
    Serial.printf("   Longest allowed:      %.0f ms\n", longestAllowedPauseUs / 1000.0);
    Serial.printf("   Most data waiting:    %.1f%% of the 256 KB buffer\n",
        result.mostBytesWaiting * 100.0 / loggerBufferBytes);

    if (result.writeFailed) {
        Serial.println("   FAIL: the card refused a write");
        return false;
    }
    
    // Bat 12/31/2026 - Consider what could fill up the data buffer
    if (longestPauseUs >= longestAllowedPauseUs || result.mostBytesWaiting >= loggerBufferBytes) {
        Serial.println("   FAIL: the logger would have lost data with this card");
        return false;
    }
    if (result.neverCaughtUp) {
        Serial.println("   FAIL: the card is too slow. It never caught up with the data");
        return false;
    }
    if (longestPauseUs >= plannedPauseUs) {
        Serial.println("   WARNING: a pause was over 500 ms, more than the logger was planned for. Try a better card.");
    }
    Serial.println("   PASS: the buffer can cover every pause");
    return true;
}

bool checkSpeed() {
    Serial.println("\n3. SPEED (30 seconds, please wait)");
    FsFile file;
    char name[16] = "";
    if (!openNewFile(file, name, sizeof(name), "SDSPD%02d.BIN")) {
        Serial.println("   FAIL: could not create the speed test file");
        return false;
    }
    const uint32_t reserveStartMs = millis();
    if (!file.preAllocate(reservedBytes)) {
        Serial.println("   FAIL: could not reserve 1.5 GB in one piece. The card is too full or needs formatting.");
        file.close();
        return false;
    }
    Serial.printf("   Reserved 1.5 GB for %s in %lu ms\n", name, (unsigned long)(millis() - reserveStartMs));

    const SpeedResult result = writeForThirtySeconds(file);
    const bool speedGood = judgeSpeed(result);

    // Bat 12/31/2026 - return the remaining file side and retainn a file
    const bool trimmed = file.truncate();
    const bool closed  = file.close();
    if (!trimmed || !closed) Serial.println("   FAIL: the file could not be trimmed and closed");
    return speedGood && trimmed && closed;
}

// Bat 12/31/2026 - STEP 4: Show the statuses in the terminal
void printSummary() {
    Serial.println("\n===== SUMMARY =====");
    Serial.printf("Card:      %s\n", cardPassed  ? "PASS" : "FAIL");
    Serial.printf("Read back: %s\n", filePassed  ? "PASS" : cardPassed ? "FAIL" : "NOT RUN");
    Serial.printf("Speed:     %s\n", speedPassed ? "PASS" : filePassed ? "FAIL" : "NOT RUN");
    Serial.printf("RESULT:    %s\n", speedPassed ? "PASS" : "FAIL");
    timeLastSummaryMs = millis();
}
void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 10000) {}      // Up to 10 s to open the serial monitor

    Serial.println("ZENITH SD card test");
    cardPassed = checkCard();
    if (cardPassed) filePassed  = checkFile();
    if (filePassed) speedPassed = checkSpeed();
    printSummary();
}

// Nothing is written here. The summary repeats in case you opened the serial monitor late.
void loop() {
    if (millis() - timeLastSummaryMs >= 10000) printSummary();
}
#endif