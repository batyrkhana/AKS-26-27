#pragma once
#include <stddef.h>
#include <stdint.h>
#include "settings/sensors.h"
#include "settings/logging.h"

constexpr uint16_t rowMarker = 0xAC5A;          // Bat 12/31/2026 - Indicator to help find the next good data row after corrupted data

enum class RowType : uint8_t { sensors = 1 };   

struct RowLabel {
    uint16_t marker;
    uint8_t  type;          // Bat 12/31/2026 - RowType
    uint8_t  version;       // Bat 12/31/2026 - Goes up when this row's layout changes
    uint16_t bytes;         // Bat 12/31/2026 - Whole ro  including this label
    uint16_t checksum;      // Bat 12/31/2026 - Shows if the row was damaged
};
static_assert(sizeof(RowLabel) == 8);

enum class SensorStatus : uint8_t {
    missing = 0,    // Bat 12/31/2026 - Never gave a reading
    ok      = 1,
    old     = 2     // Bat 12/31/2026 - No good reading for too long
};

struct ImuColumns {
    uint64_t timeUs;
    uint32_t newCount;
    uint8_t  status;
    uint8_t  isNew;
    uint16_t unused;        // Bat 12/31/2026 - Keeps the numbers after it lined up in memory
    float rawAccelX, rawAccelY, rawAccelZ;      // Bat 12/31/2026 - m/s^2, before calibration
    float rawGyroX,  rawGyroY,  rawGyroZ;       // Bat 12/31/2026 - rad/s, before calibration
};
static_assert(sizeof(ImuColumns) == 40);

struct BarometerColumns {
    uint64_t timeUs;
    uint32_t newCount;
    uint8_t  status;
    uint8_t  isNew;
    uint16_t unused;
    float rawPressurePa;
    float rawTempC;
};
static_assert(sizeof(BarometerColumns) == 24);

constexpr uint8_t noFlightState = 255;     // Logged until the flight state code runs

struct EstimateColumns {
    uint8_t tiltReady;
    uint8_t padReady;
    uint8_t padIsNew;           // Bat 01/02/2027 - 1 only in a loop with a new barometer reading
    uint8_t filterReady;
    uint8_t flightState;        
    uint8_t unused[3];        
    float tiltDeg;              // Bat 01/02/2027 - From vertical
    float tiltGyroErrorDeg;     // Bat 01/02/2027 - How far off the gyro was at the last pad correction
    float padHeightM;           // Bat 01/02/2027 - From the barometer only
    float filterHeightM;        // Bat 01/02/2027 - From the Kalman filter
    float filterSpeedMps;
    float filterAccelMps2;
};
static_assert(sizeof(EstimateColumns) == 32);

struct SensorRow {
    RowLabel label;
    uint64_t timeUs;
    uint32_t loop;
    uint32_t loopLateCount;
    uint32_t loopSkippedCount;
    uint32_t logRowsLost;
    uint32_t logBufferUsedBytes;
    uint32_t logLongestPauseUs;
    ImuColumns       imus[imuCount];
    BarometerColumns barometers[barometerCount];
    EstimateColumns  estimates;
};

static_assert(sizeof(SensorRow) == 264);
constexpr uint8_t sensorRowVersion = 2;     // Bat 01/02/2027 - New version has the estimates

// Bat 12/31/2026 - File header: the first 4096 bytes of every file 
constexpr size_t   fileHeaderBytes   = 4096;
constexpr uint16_t fileFormatVersion = 1;

struct FileHeader {
    char     magic[8];              
    uint16_t formatVersion;
    uint16_t headerBytes;           
    uint16_t sensorRowBytes;
    uint16_t loopsPerSecond;
    char     board[32];            
    char     codeVersion[48];       
    char     sensorModels[96];     
    char     columnList[fileHeaderBytes - 196];
    uint16_t recordingId;
    uint16_t checksum;            
};
static_assert(sizeof(FileHeader) == fileHeaderBytes);

static_assert(offsetof(RowLabel, type) == 2 && offsetof(RowLabel, version) == 3);
static_assert(offsetof(RowLabel, bytes) == 4 && offsetof(RowLabel, checksum) == 6);
static_assert(offsetof(FileHeader, sensorRowBytes) == 12 && offsetof(FileHeader, board) == 16);
static_assert(offsetof(FileHeader, codeVersion) == 48 && offsetof(FileHeader, sensorModels) == 96);
static_assert(offsetof(FileHeader, columnList) == 192);
static_assert(offsetof(FileHeader, recordingId) == 4092 && offsetof(FileHeader, checksum) == 4094);

uint16_t checksum16(const void* data, size_t bytes, uint16_t start = 0xFFFF);

void prepareLabel(void* row, size_t bytes, RowType type, uint8_t version, uint16_t recordingId);
void fillFileHeader(FileHeader& header, uint16_t recordingId);