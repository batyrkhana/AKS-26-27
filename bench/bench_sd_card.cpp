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

// Bat 12/31/2026 - Check if there is a card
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

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 10000) {}
    checkCard();
}
void loop() {}
#endif