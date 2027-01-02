#ifdef ARDUINO
#include <Arduino.h>
#include <Entropy.h>        // Bat 01/01/2027 - The Teensy's random number generator
#else
#define DMAMEM              // Bat 01/01/2027 - Laptop memory type
#endif
#include "logging.h"
#include "board_clock.h"
#include "log_buffer.h"
#include "log_record.h"
#include "settings/logging.h"
#include "constants/units.h"

// Bat 01/01/2027 - DMAMEM puts this in RAM2, which leaves the faster RAM1 for the flight code
DMAMEM alignas(4) static uint8_t bufferMemory[logSettings::bufferBytes];
static LogBuffer buffer(bufferMemory, sizeof(bufferMemory));

static LogHealth health = {};
static bool running = false;        // Bat 01/01/2027 - True from a good start until stopLogging()
static uint64_t lastSaveUs = 0;
static uint16_t recordingId = 0;    // Bat 01/01/2027 - Start for each row's checksum 

static bool canLog() { return running && cardState() == CardState::ready; }

#ifdef ARDUINO
static uint16_t newRecordingId() {
    constexpr uint32_t longestWaitMs = 500;
    const uint32_t startMs = millis();
    Entropy.Initialize();

    while (Entropy.available() == 0 && millis() - startMs < longestWaitMs) {}
    const uint32_t randomNumber = Entropy.available() > 0 ? Entropy.random() : 0;

    const uint32_t mixed = randomNumber ^ ARM_DWT_CYCCNT;   // Bat 01/01/2027 - Cycle counter as a backup
    return static_cast<uint16_t>(mixed ^ (mixed >> 16));
}
#else
static uint16_t newRecordingId() {
    static uint16_t lastId = 0;
    lastId = static_cast<uint16_t>(lastId + 12345);
    return lastId;
}
#endif

bool startLogging() {
    health = {};
    buffer = LogBuffer(bufferMemory, sizeof(bufferMemory));

    recordingId = newRecordingId();
    static FileHeader header;       
    fillFileHeader(header, recordingId);
    running = startCard(header);
    lastSaveUs = currentMicros();
    return running;
}

static SensorStatus statusOf(uint32_t newCount, bool worked) {
    if (newCount == 0) return SensorStatus::missing;    // Never gave a reading
    return worked ? SensorStatus::ok : SensorStatus::old;
}

// Bat 01/01/2027 - What is logged for imu
static void fillImu(ImuColumns& columns, const ImuReading& imu) {
    const SensorStatus status = statusOf(imu.newCount, imu.worked);
    columns.status = static_cast<uint8_t>(status);
    if (status == SensorStatus::missing) return;    // Its numbers stay 0

    columns.timeUs    = imu.timeUs;
    columns.newCount  = imu.newCount;
    columns.isNew     = imu.isNew;
    columns.rawAccelX = imu.accelX;
    columns.rawAccelY = imu.accelY;
    columns.rawAccelZ = imu.accelZ;
    columns.rawGyroX  = imu.turnX;
    columns.rawGyroY  = imu.turnY;
    columns.rawGyroZ  = imu.turnZ;
}

// Bat 01/01/2027 - What is logged for barometer
static void fillBarometer(BarometerColumns& columns, const BarometerReading& barometer) {
    const SensorStatus status = statusOf(barometer.newCount, barometer.worked);
    columns.status = static_cast<uint8_t>(status);
    if (status == SensorStatus::missing) return;

    columns.timeUs        = barometer.timeUs;
    columns.newCount      = barometer.newCount;
    columns.isNew         = barometer.isNew;
    columns.rawPressurePa = barometer.pressurePa;
    columns.rawTempC      = barometer.temperatureC;
}

// Numbers stay 0 until they are ready, and the decoder leaves those cells blank
static void fillEstimates(EstimateColumns& columns, const AcsContext& data) {
    columns.tiltReady = data.tilt.valid;
    if (data.tilt.valid) {
        columns.tiltDeg          = data.tilt.angleRad * degreesInOneRadian;
        columns.tiltGyroErrorDeg = data.tilt.gyroErrorRad * degreesInOneRadian;
    }

    columns.padReady = data.baroHeight.valid;
    if (data.baroHeight.valid) {
        columns.padIsNew   = data.baroHeight.isNew;
        columns.padHeightM = data.baroHeight.heightM;
    }

    columns.filterReady = data.vertical.valid;
    if (data.vertical.valid) {
        columns.filterHeightM   = data.vertical.heightM;
        columns.filterSpeedMps  = data.vertical.speedMps;
        columns.filterAccelMps2 = data.vertical.accelMps2;
    }

    columns.flightState = data.flight.valid ? static_cast<uint8_t>(data.flight.phase) : noFlightState;
}

// Bat 01/01/2027 - 0s are filled in for later measurements if a sensor is dead
void logLoop(const AcsContext& data, const LoopCounts& loop) {
    const SensorFrame& sensors = data.sensors;
        if (!canLog()) {
        if (running) health.rowsLost++;     
        return;
    }

    SensorRow row = {};
    row.timeUs           = sensors.timeUs;
    row.loop             = loop.loop;
    row.loopLateCount    = loop.late;
    row.loopSkippedCount = loop.skipped;

    // Bat 01/01/2027 - Logger health before this row created
    row.logRowsLost        = health.rowsLost;
    row.logBufferUsedBytes = static_cast<uint32_t>(buffer.bytesUsed());
    row.logLongestPauseUs  = health.longestPauseUs;

    for (int i = 0; i < imuCount; i++) fillImu(row.imus[i], sensors.imus[i]);
    for (int i = 0; i < barometerCount; i++) fillBarometer(row.barometers[i], sensors.barometers[i]);
    
    fillEstimates(row.estimates, data);

    prepareLabel(&row, sizeof(row), RowType::sensors, sensorRowVersion, recordingId);

    if (!buffer.add(&row, sizeof(row))) {
        health.rowsLost++;
        return;
    }
    health.rowsSaved++;
    const uint32_t usedBytes = static_cast<uint32_t>(buffer.bytesUsed());
    if (usedBytes > health.fullestBufferBytes) health.fullestBufferBytes = usedBytes;
}

static void notePause(uint64_t startUs) {
    const uint32_t pauseUs = static_cast<uint32_t>(currentMicros() - startUs);
    if (pauseUs > health.longestPauseUs) health.longestPauseUs = pauseUs;
}

// Bat 01/01/2027 - How long the write takes
static bool writeAndTime(const uint8_t* block) {
    const uint64_t startUs = currentMicros();
    const bool worked = writeBlock(block);
    notePause(startUs);
    if (worked) health.blocksWritten++;
    return worked;
}

// Bat 01/01/2027 - SUPER DUPER IMPORTANT - this is THE function that moves rows from memory to SD card during flight
void writeLogInSpareTime(bool safeToSave) {
    if (!canLog() || !cardIsFree()) return;

    // Rows come first: a save can wait, but a full buffer loses data
    const uint8_t* block = buffer.nextBlock();
    if (block != nullptr) {
        if (writeAndTime(block)) buffer.blockWritten();     // Bat 01/01/2027 - If the write failed, last block is kept in memory
        return;
    }

    const uint64_t nowUs = currentMicros();
    if (safeToSave && nowUs - lastSaveUs >= logSettings::timeUsBetweenSaves) {
        lastSaveUs = nowUs;         // Bat 01/01/2027 - Delay before trying if save fails
        saveProgress();
        notePause(nowUs);
    }
}

constexpr uint64_t longestStopWaitUs = 5000000;     

// Bat 01/01/2027 - After landing, DUMP everything from the RAM bffer onto SD Card
static bool waitForCard(uint64_t giveUpUs) {
    while (!cardIsFree()) {
        if (cardState() != CardState::ready || currentMicros() >= giveUpUs) return false;
    }
    return true;
}

static void writeEverythingLeft() {
    const uint64_t giveUpUs = currentMicros() + longestStopWaitUs;

    while (const uint8_t* block = buffer.nextBlock()) {
        if (!waitForCard(giveUpUs)) return;
        if (writeAndTime(block)) buffer.blockWritten();
    }

    if (buffer.bytesUsed() == 0 || !waitForCard(giveUpUs)) return;
    static uint8_t lastBlock[logSettings::blockBytes];
    buffer.copyLastBytes(lastBlock);
    while (!writeAndTime(lastBlock)) {
        if (!waitForCard(giveUpUs)) return;
    }
}

void stopLogging() {
    if (!running) return;
    if (canLog()) writeEverythingLeft();
    running = false;
    closeCard();                    
}

// Bat 01/01/2027 - This is all of the information about the card logger being returned
const LogHealth& logHealth() {
    health.card = cardState();
    health.bufferUsedBytes = static_cast<uint32_t>(buffer.bytesUsed());
    return health;
}