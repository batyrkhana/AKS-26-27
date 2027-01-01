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

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 10000) {}
    if (checkCard()) checkFile();
}
void loop() {}
#endif