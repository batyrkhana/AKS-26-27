// Laptop test for lib/logging/src/log_buffer.cpp and logging.cpp.
// The SD card is fake: it keeps every block in memory, so we can check each byte.
#include "board_clock.h"
#include "log_buffer.h"
#include "logging.h"
#include <cstdio>
#include <cstring>
#include <vector>

static int failedChecks = 0;

static void check(const char* name, bool passed) {
    std::printf("%s  %s\n", passed ? "PASS" : "FAIL", name);
    if (!passed) failedChecks++;
}

// ---------- Simple versions of log_record.cpp, so this test can run before that file exists ----------
#ifdef USE_STAND_INS
uint16_t checksum16(const void* data, size_t bytes, uint16_t start) {
    const uint8_t* next = static_cast<const uint8_t*>(data);
    uint16_t sum = start;
    for (size_t i = 0; i < bytes; i++) {
        sum = static_cast<uint16_t>(sum ^ (next[i] << 8));
        for (int bit = 0; bit < 8; bit++) {
            sum = static_cast<uint16_t>((sum & 0x8000) ? (sum << 1) ^ 0x1021 : sum << 1);
        }
    }
    return sum;
}

void prepareLabel(void* row, size_t bytes, RowType type, uint8_t version, uint16_t recordingId) {
    RowLabel label = { rowMarker, static_cast<uint8_t>(type), version, static_cast<uint16_t>(bytes), 0 };
    std::memcpy(row, &label, sizeof(label));
    label.checksum = checksum16(row, bytes, recordingId);
    std::memcpy(row, &label, sizeof(label));
}

void fillFileHeader(FileHeader& header, uint16_t recordingId) {
    std::memset(&header, 0, sizeof(header));
    std::memcpy(header.magic, "ZENITHLG", 8);
    header.recordingId = recordingId;
}
#endif

// ---------- Fake SD card ----------
struct FakeCard {
    CardState state = CardState::notStarted;
    bool inserted = true;
    bool headerWasGood = false;
    uint16_t recordingId = 0;       // From the file header, like the decoder will read it
    uint64_t busyUntilUs = 0;
    uint32_t writeTakesUs = 10;
    uint32_t saveTakesUs = 2000;
    int failAtWrite = -1;           // This write number fails. -1: never
    bool recovers = false;          // True: only that one write fails, and the card keeps working
    int writes = 0;
    int saves = 0;
    int closes = 0;
    int brokenRules = 0;            // Used while busy, or while not ready
    std::vector<uint8_t> saved;
};
static FakeCard card;

static void passTime(uint64_t us) { setFakeMicros(currentMicros() + us); }

bool startCard(const FileHeader& header) {
    card.headerWasGood = std::memcmp(header.magic, "ZENITHLG", 8) == 0;
    card.recordingId = header.recordingId;
    card.state = card.inserted ? CardState::ready : CardState::noCard;
    return card.inserted;
}

bool cardIsFree() {
    passTime(1);                    // Asking takes time too, so a waiting loop can reach its limit
    return card.state == CardState::ready && currentMicros() >= card.busyUntilUs;
}

bool writeBlock(const uint8_t* block512) {
    if (card.state != CardState::ready || currentMicros() < card.busyUntilUs) card.brokenRules++;
    if (card.writes++ == card.failAtWrite) {
        if (!card.recovers) card.state = CardState::failed;
        return false;
    }
    passTime(card.writeTakesUs);
    card.saved.insert(card.saved.end(), block512, block512 + 512);
    return true;
}

bool saveProgress() {
    if (card.state != CardState::ready || currentMicros() < card.busyUntilUs) card.brokenRules++;
    passTime(card.saveTakesUs);
    card.saves++;
    return true;
}

void closeCard() { card.closes++; }
CardState cardState() { return card.state; }
const char* cardFileName() { return "fake"; }

// ---------- Helpers ----------
static uint32_t loopNumber = 0;

static bool startWith(const FakeCard& newCard) {
    card = newCard;
    loopNumber = 0;
    setFakeMicros(1000000);
    return startLogging();
}

static AcsContext makeData() {
    AcsContext data = {};
    SensorFrame& sensors = data.sensors;
    sensors.timeUs = currentMicros();
    sensors.imus[0] = { true, true, 111, 7, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f };
    sensors.imus[1] = { false, false, 222, 8, 1.5f, 2.5f, 3.5f, 4.5f, 5.5f, 6.5f };  // Old
    sensors.imus[2] = { false, false, 333, 0, 9.0f, 9.0f, 9.0f, 9.0f, 9.0f, 9.0f };  // Never gave a reading
    sensors.barometers[0] = { true, true, 444, 9, 101325.0f, 20.5f };
    sensors.barometers[1] = { false, false, 555, 10, 99000.0f, 21.5f };
    data.tilt.valid = true;
    data.tilt.angleRad = 0.5f;
    data.tilt.gyroErrorRad = 0.25f;
    data.baroHeight = { 101325.0f, 12.5f, true, true };
    data.vertical = { 13.5f, -14.5f, 15.5f, true };
    data.flight.phase = Phase::Coast;
    data.flight.valid = true;
    return data;
}

// One 10 ms loop: save a row, then use the spare time.
// Returns false if one spare-time call did more than one thing.
static bool runOneLoop(bool safeToSave) {
    const uint64_t nextLoopUs = currentMicros() + 10000;
    logLoop(makeData(), { ++loopNumber, 21, 22 });

    bool oneThingPerCall = true;
    for (int call = 0; call < 20; call++) {
        const int before = card.writes + card.saves;
        writeLogInSpareTime(safeToSave);
        if (card.writes + card.saves - before > 1) oneThingPerCall = false;
    }
    if (currentMicros() < nextLoopUs) setFakeMicros(nextLoopUs);
    return oneThingPerCall;
}

static bool runLoops(int count, bool safeToSave) {
    bool good = true;
    for (int i = 0; i < count; i++) good = runOneLoop(safeToSave) && good;
    return good;
}

// Reads the fake card like the decoder will. Stops at the first thing that is not a good row.
static std::vector<SensorRow> readRows() {
    std::vector<SensorRow> rows;
    for (size_t at = 0; at + sizeof(SensorRow) <= card.saved.size(); at += sizeof(SensorRow)) {
        SensorRow row;
        std::memcpy(&row, card.saved.data() + at, sizeof(row));
        const uint16_t savedChecksum = row.label.checksum;
        row.label.checksum = 0;
        if (row.label.marker != rowMarker || row.label.bytes != sizeof(row)) break;
        if (checksum16(&row, sizeof(row), card.recordingId) != savedChecksum) break;
        rows.push_back(row);
    }
    return rows;
}

// ---------- Buffer tests ----------
static void testManyWraparounds() {
    constexpr size_t size = 4 * 512;
    uint8_t memory[size + 32];                  // 16 guard bytes on each side
    std::memset(memory, 0xEE, sizeof(memory));
    LogBuffer buffer(memory + 16, size);

    std::vector<uint8_t> sent, received;
    uint32_t random = 1;
    int refused = 0;
    for (int i = 0; i < 20000; i++) {
        random = random * 1664525u + 1013904223u;
        uint8_t row[701];
        const size_t bytes = 1 + (random >> 8) % sizeof(row);
        for (size_t b = 0; b < bytes; b++) row[b] = static_cast<uint8_t>(random + b * 7);

        if (buffer.add(row, bytes)) sent.insert(sent.end(), row, row + bytes);
        else refused++;

        if ((random >> 28) < 11) {              // Usually take a block, sometimes let it fill up
            const uint8_t* block = buffer.nextBlock();
            if (block != nullptr) {
                received.insert(received.end(), block, block + 512);
                buffer.blockWritten();
            }
        }
    }
    while (const uint8_t* block = buffer.nextBlock()) {
        received.insert(received.end(), block, block + 512);
        buffer.blockWritten();
    }
    uint8_t last[512];
    const size_t lastBytes = buffer.copyLastBytes(last);
    received.insert(received.end(), last, last + lastBytes);

    bool restIsZero = true;
    for (size_t i = lastBytes; i < 512; i++) restIsZero = restIsZero && last[i] == 0;
    bool guardsAreSafe = true;
    for (size_t i = 0; i < 16; i++) {
        guardsAreSafe = guardsAreSafe && memory[i] == 0xEE && memory[size + 16 + i] == 0xEE;
    }

    std::printf("      %zu bytes sent, %zu times around, %d rows refused\n", sent.size(), sent.size() / size, refused);
    check("wrapped more than 1000 times and refused some rows", sent.size() / size > 1000 && refused > 0);
    check("the same bytes came back", sent == received);
    check("the last block is filled with zeros", restIsZero);
    check("nothing was written outside the memory", guardsAreSafe);
    check("empty at the end", buffer.bytesUsed() == 0 && buffer.nextBlock() == nullptr);

    const uint8_t again[3] = { 1, 2, 3 };
    check("still works after the last block",
        buffer.add(again, 3) && buffer.copyLastBytes(last) == 3 && std::memcmp(last, again, 3) == 0);
}

static void testRefusedWhole() {
    uint8_t memory[1024];
    LogBuffer buffer(memory, sizeof(memory));
    uint8_t row[1025];
    std::memset(row, 0xAA, sizeof(row));
    check("a row bigger than the buffer is refused", !buffer.add(row, 1025));
    buffer.add(row, 1000);

    uint8_t before[1024];
    std::memcpy(before, memory, sizeof(memory));
    std::memset(row, 0xBB, sizeof(row));
    check("25 bytes do not fit in 24", !buffer.add(row, 25));
    check("a refused row changes nothing",
        buffer.bytesUsed() == 1000 && std::memcmp(before, memory, sizeof(memory)) == 0);
    check("24 bytes fit exactly", buffer.add(row, 24) && buffer.bytesUsed() == 1024);
}

// ---------- Logger tests ----------
static void testNormalRun() {
    check("starts", startWith(FakeCard()) && card.headerWasGood);
    check("one block per call", runLoops(1000, false));
    stopLogging();

    const std::vector<SensorRow> rows = readRows();
    bool inOrder = rows.size() == 1000;
    for (size_t i = 0; i < rows.size(); i++) inOrder = inOrder && rows[i].loop == i + 1;
    check("all 1000 rows are on the card, in order", inOrder);
    check("counts are right", logHealth().rowsSaved == 1000 && logHealth().rowsLost == 0
        && logHealth().blocksWritten * 512 == card.saved.size() && logHealth().bufferUsedBytes == 0);
    check("closed once, no rules broken", card.closes == 1 && card.brokenRules == 0);

    const SensorRow row = rows.empty() ? SensorRow{} : rows[0];
    check("loop columns", row.timeUs == 1000000 && row.loopLateCount == 21 && row.loopSkippedCount == 22);
    check("ok IMU", row.imus[0].status == 1 && row.imus[0].isNew == 1 && row.imus[0].timeUs == 111
        && row.imus[0].newCount == 7 && row.imus[0].rawAccelX == 1.0f && row.imus[0].rawGyroZ == 6.0f);
    check("old IMU keeps its last numbers", row.imus[1].status == 2 && row.imus[1].rawAccelZ == 3.5f);
    check("missing IMU is all 0", row.imus[2].status == 0 && row.imus[2].timeUs == 0 && row.imus[2].rawAccelX == 0.0f);
    check("ok barometer", row.barometers[0].status == 1 && row.barometers[0].rawPressurePa == 101325.0f
        && row.barometers[0].rawTempC == 20.5f);
    check("old and missing barometers", row.barometers[1].status == 2 && row.barometers[2].status == 0);

    const size_t bytesBefore = card.saved.size();
    runLoops(10, true);
    stopLogging();
    check("does nothing after stopping", card.saved.size() == bytesBefore && card.closes == 1);
}

// After a power cut, rows from an older log can follow the new ones on the card
static void testOldRowsAreRefused() {
    startWith(FakeCard());
    runLoops(100, false);
    stopLogging();
    const FakeCard oldCard = card;

    startWith(FakeCard());
    runLoops(100, false);
    stopLogging();
    check("each recording gets its own number", card.recordingId != oldCard.recordingId);

    card.saved.resize(100 * sizeof(SensorRow));     // Cut off the zeros, so the old rows follow directly
    card.saved.insert(card.saved.end(), oldCard.saved.begin(), oldCard.saved.end());
    check("rows from an older log are refused", readRows().size() == 100);
}

static void testCardPauses() {
    startWith(FakeCard());
    runLoops(100, false);
    card.busyUntilUs = currentMicros() + 2000000;
    runLoops(400, false);
    check("a 2 s card pause loses nothing", logHealth().rowsLost == 0 && logHealth().fullestBufferBytes > 40000);

    card.busyUntilUs = currentMicros() + 15000000;
    runLoops(1510, false);      // 0.1 s longer than the pause, so the buffer has room again
    const uint32_t lost = logHealth().rowsLost;
    check("a 15 s card pause loses rows and counts them", lost > 0 && logHealth().rowsSaved + lost == 2010);
    check("the fullest buffer is remembered", logHealth().fullestBufferBytes > logSettings::bufferBytes - sizeof(SensorRow));

    runLoops(100, false);
    stopLogging();
    const std::vector<SensorRow> rows = readRows();
    check("every saved row is good", rows.size() == logHealth().rowsSaved && card.brokenRules == 0);
    check("later rows say how many were lost", !rows.empty() && rows.back().logRowsLost == lost && rows.back().loop == 2110);
}

static void testNoCard() {
    FakeCard noCard;
    noCard.inserted = false;
    check("start says there is no card", !startWith(noCard));
    runLoops(1000, true);
    stopLogging();
    check("the card is never touched", card.writes == 0 && card.saves == 0 && card.closes == 0);
    check("health says no card", logHealth().card == CardState::noCard && logHealth().rowsSaved == 0);
}

static void testCardFails() {
    FakeCard failing;
    failing.failAtWrite = 20;
    startWith(failing);
    runLoops(1000, true);
    check("no more writes after a failure", card.writes == 21 && card.saves == 0 && card.brokenRules == 0);
    check("the refused block is still in the buffer, and later rows count as lost",
        logHealth().bufferUsedBytes >= 512 && logHealth().rowsSaved + logHealth().rowsLost == 1000 && logHealth().rowsLost > 0);
    check("health says failed", logHealth().card == CardState::failed && logHealth().blocksWritten == 20);
    stopLogging();
    check("stopping closes the file without writing", card.closes == 1 && card.writes == 21);
}

static void testSaves() {
    startWith(FakeCard());
    runLoops(6000, false);
    check("60 s in flight: never saves", card.saves == 0);

    startWith(FakeCard());
    check("never a save and a block in one call", runLoops(6000, true));
    check("60 s on the pad: saves about every 5 s", card.saves >= 11 && card.saves <= 12);
    check("the longest pause is the save", logHealth().longestPauseUs == card.saveTakesUs);

    FakeCard slowWrites;
    slowWrites.writeTakesUs = 1234;
    startWith(slowWrites);
    runLoops(10, false);
    check("block writes are timed too", logHealth().longestPauseUs == 1234);
}

static void testStopWithStuckCard() {
    startWith(FakeCard());
    runLoops(10, false);
    card.busyUntilUs = UINT64_MAX;
    runLoops(10, false);
    const uint64_t startUs = currentMicros();
    stopLogging();
    check("stopping gives up on a stuck card", currentMicros() - startUs < 6000000 && card.closes == 1);
    check("health shows what was left behind", logHealth().bufferUsedBytes > 0 && card.brokenRules == 0);
}

// One failed write while stopping must not lose the rows that are still in memory
static void testStopAfterFailedWrite() {
    bool allSaved = true;
    for (int failAt = 0; failAt < 6; failAt++) {
        FakeCard shaky;
        shaky.failAtWrite = failAt;
        shaky.recovers = true;
        startWith(shaky);
        for (int i = 0; i < 10; i++) logLoop(makeData(), { loopNumber++, 0, 0 });
        stopLogging();      // 10 rows = 2640 bytes = 5 full blocks and a last piece
        if (card.saved.size() != 6 * 512 || logHealth().bufferUsedBytes != 0) allSaved = false;
    }
    check("one failed write while stopping loses nothing", allSaved);
}

// Small cases the random test does not reach
static void testBlockEdges() {
    uint8_t memory[1024], row[600] = {}, last[512];
    LogBuffer buffer(memory, sizeof(memory));
    buffer.add(row, 511);
    buffer.blockWritten();
    check("511 bytes is not a block yet", buffer.nextBlock() == nullptr && buffer.bytesUsed() == 511);
    buffer.add(row, 1);
    check("exactly 512 bytes is a block", buffer.nextBlock() != nullptr);
    check("a full block is not a last piece", buffer.copyLastBytes(last) == 0 && buffer.bytesUsed() == 512);
}

static void testEveryColumn() {
    startWith(FakeCard());
    runLoops(100, true);
    card.busyUntilUs = currentMicros() + 1000000;
    runLoops(200, false);
    stopLogging();
    const std::vector<SensorRow> rows = readRows();
    const SensorRow row = rows.empty() ? SensorRow{} : rows.back();
    const ImuColumns& imu = row.imus[0];
    check("IMU axes are in the right columns", imu.rawAccelX == 1 && imu.rawAccelY == 2 && imu.rawAccelZ == 3
        && imu.rawGyroX == 4 && imu.rawGyroY == 5 && imu.rawGyroZ == 6);
    const BarometerColumns& barometer = row.barometers[0];
    check("barometer time, count and new flag", barometer.timeUs == 444 && barometer.newCount == 9 && barometer.isNew == 1);
    check("logger health is in the row", row.logLongestPauseUs == logHealth().longestPauseUs && row.logLongestPauseUs > 0);
    bool sawWaitingBytes = false;
    for (const SensorRow& each : rows) sawWaitingBytes = sawWaitingBytes || each.logBufferUsedBytes > 10000;
    check("the row shows how full the buffer was", sawWaitingBytes);
}

static bool isNear(float a, float b) { return a - b < 0.001f && b - a < 0.001f; }

static void testEstimates() {
    startWith(FakeCard());
    AcsContext data = makeData();
    logLoop(data, { 1, 0, 0 });
    for (int phase = 0; phase < 5; phase++) {       // Loops 2 to 6
        data.flight.phase = static_cast<Phase>(phase);
        logLoop(data, { static_cast<uint32_t>(phase + 2), 0, 0 });
    }
    // The numbers stay filled in, but nothing is ready, so none of them may be saved
    data.tilt.valid = data.baroHeight.valid = data.vertical.valid = data.flight.valid = false;
    logLoop(data, { 7, 0, 0 });
    logLoop(AcsContext{}, { 8, 0, 0 });
    stopLogging();

    const std::vector<SensorRow> rows = readRows();
    check("all 8 estimate rows were saved", rows.size() == 8);
    if (rows.size() != 8) return;
    const EstimateColumns& e = rows[0].estimates;
    check("tilt is saved in degrees", e.tiltReady == 1 && isNear(e.tiltDeg, 28.6479f) && isNear(e.tiltGyroErrorDeg, 14.3239f));
    check("barometer height", e.padReady == 1 && e.padIsNew == 1 && e.padHeightM == 12.5f);
    check("filter height, speed and acceleration", e.filterReady == 1 && e.filterHeightM == 13.5f
        && e.filterSpeedMps == -14.5f && e.filterAccelMps2 == 15.5f);
    check("flight state", e.flightState == 2);
    bool everyState = true;
    for (int phase = 0; phase < 5; phase++) everyState = everyState && rows[phase + 1].estimates.flightState == phase;
    check("all 5 flight states", everyState);

    EstimateColumns nothing = {};
    nothing.flightState = noFlightState;
    check("not ready saves no numbers", std::memcmp(&rows[6].estimates, &nothing, sizeof(nothing)) == 0);
    check("before anything runs, nothing is ready", std::memcmp(&rows[7].estimates, &nothing, sizeof(nothing)) == 0);
    check("raw sensor data is still saved", rows[6].imus[0].rawAccelX == 1.0f && rows[6].barometers[0].rawPressurePa == 101325.0f);
}

static void testRestartIsClean() {
    startWith(FakeCard());
    card.busyUntilUs = UINT64_MAX;
    runLoops(50, false);
    startWith(FakeCard());
    check("a new log starts with an empty buffer", logHealth().bufferUsedBytes == 0);
}

int main() {
    testBlockEdges();
    testEveryColumn();
    testEstimates();
    testRestartIsClean();
    testManyWraparounds();
    testRefusedWhole();
    testNormalRun();
    testOldRowsAreRefused();
    testCardPauses();
    testNoCard();
    testCardFails();
    testSaves();
    testStopWithStuckCard();
    testStopAfterFailedWrite();

    std::printf("\n%d checks failed\n", failedChecks);
    return failedChecks == 0 ? 0 : 1;
}
