#include "log_record.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "settings/loop.h"
#include "sensor_name.h"
#include "board_names.h"

#ifndef CODE_VERSION
#define CODE_VERSION "unknown"
#define CODE_VERSION_UNKNOWN
#endif

#if defined(FLIGHT_BUILD) && defined(CODE_VERSION_UNKNOWN)
#error "A flight build must know its git commit (Decision Record 0011)"
#endif

static_assert(sizeof(imuNames) / sizeof(imuNames[0]) == imuCount);
static_assert(sizeof(barometerNames) / sizeof(barometerNames[0]) == barometerCount);
static_assert(sizeof(boardName) <= sizeof(FileHeader::board));
static_assert(sizeof(CODE_VERSION) <= sizeof(FileHeader::codeVersion));

uint16_t checksum16(const void* data, size_t bytes, uint16_t start) {
    const uint8_t* next = static_cast<const uint8_t*>(data);
    uint16_t sum = start;
    for (size_t i = 0; i < bytes; i++) {
        sum = static_cast<uint16_t>(sum ^ (next[i] << 8));
        for (int bit = 0; bit < 8; bit++) {
            const bool topBitSet = (sum & 0x8000) != 0;
            sum = static_cast<uint16_t>(sum << 1);
            if (topBitSet) {
                sum ^= 0x1021;
            }
        }
    }
    return sum;
}

void prepareLabel(void* row, size_t bytes, RowType type, uint8_t version, uint16_t recordingId) {
    RowLabel label = {};
    label.marker  = rowMarker;
    label.type    = static_cast<uint8_t>(type);
    label.version = version;
    label.bytes   = static_cast<uint16_t>(bytes);
    memcpy(row, &label, sizeof(label));

    label.checksum = checksum16(row, bytes, recordingId);
    memcpy(row, &label, sizeof(label));
}

struct TextSpace {
    char*  text;
    size_t size;
    size_t used;
    bool   fits;
};

static void addText(TextSpace& space, const char* piece) {
    const size_t length = strlen(piece);
    if (!space.fits || space.used + length + 1 > space.size) {
        space.fits = false;
        return;
    }
    memcpy(space.text + space.used, piece, length + 1);
    space.used += length;
}

static void addColumn(TextSpace& list, const char* name, const char* numberType, size_t offset) {
    char line[64];
    const int length = snprintf(line, sizeof(line), "%u,%s,%s,%u\n",
        static_cast<unsigned>(RowType::sensors), name, numberType, static_cast<unsigned>(offset));
    if (length < 0 || length >= static_cast<int>(sizeof(line))) {
        list.fits = false;
        return;
    }
    addText(list, line);
}

static void addSensorColumn(TextSpace& list, const char* sensor, int number, const char* name,
                            const char* numberType, size_t offset) {
    char fullName[40];
    const int length = snprintf(fullName, sizeof(fullName), "%s%d_%s", sensor, number, name);
    if (length < 0 || length >= static_cast<int>(sizeof(fullName))) {
        list.fits = false;
        return;
    }
    addColumn(list, fullName, numberType, offset);
}

static void addImuColumns(TextSpace& list, int i) {
    const size_t start = offsetof(SensorRow, imus) + i * sizeof(ImuColumns);
    addSensorColumn(list, "imu", i, "status",      "u8",  start + offsetof(ImuColumns, status));
    addSensorColumn(list, "imu", i, "is_new",      "u8",  start + offsetof(ImuColumns, isNew));
    addSensorColumn(list, "imu", i, "time_us",     "u64", start + offsetof(ImuColumns, timeUs));
    addSensorColumn(list, "imu", i, "new_count",   "u32", start + offsetof(ImuColumns, newCount));
    addSensorColumn(list, "imu", i, "raw_accel_x", "f32", start + offsetof(ImuColumns, rawAccelX));
    addSensorColumn(list, "imu", i, "raw_accel_y", "f32", start + offsetof(ImuColumns, rawAccelY));
    addSensorColumn(list, "imu", i, "raw_accel_z", "f32", start + offsetof(ImuColumns, rawAccelZ));
    addSensorColumn(list, "imu", i, "raw_gyro_x",  "f32", start + offsetof(ImuColumns, rawGyroX));
    addSensorColumn(list, "imu", i, "raw_gyro_y",  "f32", start + offsetof(ImuColumns, rawGyroY));
    addSensorColumn(list, "imu", i, "raw_gyro_z",  "f32", start + offsetof(ImuColumns, rawGyroZ));
}

static void addBarometerColumns(TextSpace& list, int i) {
    const size_t start = offsetof(SensorRow, barometers) + i * sizeof(BarometerColumns);
    addSensorColumn(list, "baro", i, "status",          "u8",  start + offsetof(BarometerColumns, status));
    addSensorColumn(list, "baro", i, "is_new",          "u8",  start + offsetof(BarometerColumns, isNew));
    addSensorColumn(list, "baro", i, "time_us",         "u64", start + offsetof(BarometerColumns, timeUs));
    addSensorColumn(list, "baro", i, "new_count",       "u32", start + offsetof(BarometerColumns, newCount));
    addSensorColumn(list, "baro", i, "raw_pressure_pa", "f32", start + offsetof(BarometerColumns, rawPressurePa));
    addSensorColumn(list, "baro", i, "raw_temp_c",      "f32", start + offsetof(BarometerColumns, rawTempC));
}

static void addEstimateColumns(TextSpace& list) {
    const size_t start = offsetof(SensorRow, estimates);
    addColumn(list, "tilt_status",         "u8",  start + offsetof(EstimateColumns, tiltReady));
    addColumn(list, "tilt_deg",            "f32", start + offsetof(EstimateColumns, tiltDeg));
    addColumn(list, "tilt_gyro_error_deg", "f32", start + offsetof(EstimateColumns, tiltGyroErrorDeg));
    addColumn(list, "pad_status",          "u8",  start + offsetof(EstimateColumns, padReady));
    addColumn(list, "pad_is_new",          "u8",  start + offsetof(EstimateColumns, padIsNew));
    addColumn(list, "pad_height_m",        "f32", start + offsetof(EstimateColumns, padHeightM));
    addColumn(list, "filter_status",       "u8",  start + offsetof(EstimateColumns, filterReady));
    addColumn(list, "filter_height_m",     "f32", start + offsetof(EstimateColumns, filterHeightM));
    addColumn(list, "filter_speed_mps",    "f32", start + offsetof(EstimateColumns, filterSpeedMps));
    addColumn(list, "filter_accel_mps2",   "f32", start + offsetof(EstimateColumns, filterAccelMps2));
    addColumn(list, "flight_state",        "u8",  start + offsetof(EstimateColumns, flightState));
}

static void addAllColumns(TextSpace& list) {
    addColumn(list, "loop",    "u32", offsetof(SensorRow, loop));
    addColumn(list, "time_us", "u64", offsetof(SensorRow, timeUs));
    for (int i = 0; i < imuCount; i++) {
        addImuColumns(list, i);
    }
    for (int i = 0; i < barometerCount; i++) {
        addBarometerColumns(list, i);
    }
    addEstimateColumns(list);
    addColumn(list, "loop_late_count",       "u32", offsetof(SensorRow, loopLateCount));
    addColumn(list, "loop_skipped_count",    "u32", offsetof(SensorRow, loopSkippedCount));
    addColumn(list, "log_rows_lost",         "u32", offsetof(SensorRow, logRowsLost));
    addColumn(list, "log_buffer_used_bytes", "u32", offsetof(SensorRow, logBufferUsedBytes));
    addColumn(list, "log_longest_pause_us",  "u32", offsetof(SensorRow, logLongestPauseUs));
}

static void addModel(TextSpace& models, const char* sensor, int number, const char* model) {
    char piece[48];
    const int length = snprintf(piece, sizeof(piece), "%s%s%d=%s",
        models.used > 0 ? "," : "", sensor, number, model);
    if (length < 0 || length >= static_cast<int>(sizeof(piece))) {
        models.fits = false;
        return;
    }
    addText(models, piece);
}

static void addAllModels(TextSpace& models) {
    for (int i = 0; i < imuCount; i++) {
        addModel(models, "imu", i, imuNames[i].model);
    }
    for (int i = 0; i < barometerCount; i++) {
        addModel(models, "baro", i, barometerNames[i].model);
    }
}

void fillFileHeader(FileHeader& header, uint16_t recordingId) {
    memset(&header, 0, sizeof(header));
    memcpy(header.magic, "ZENITHLG", sizeof(header.magic));
    header.formatVersion  = fileFormatVersion;
    header.headerBytes    = static_cast<uint16_t>(fileHeaderBytes);
    header.sensorRowBytes = static_cast<uint16_t>(sizeof(SensorRow));
    header.loopsPerSecond = static_cast<uint16_t>(syncRates::loopsPerSecond);
    header.recordingId    = recordingId;
    memcpy(header.board, boardName, sizeof(boardName));
    memcpy(header.codeVersion, CODE_VERSION, sizeof(CODE_VERSION));

    TextSpace models = {header.sensorModels, sizeof(header.sensorModels), 0, true};
    addAllModels(models);

    TextSpace columns = {header.columnList, sizeof(header.columnList), 0, true};
    addAllColumns(columns);

    #ifndef ARDUINO
    assert(models.fits && "sensorModels is too small");
    assert(columns.fits && "columnList is too small");
    #endif

    header.checksum = checksum16(&header, offsetof(FileHeader, checksum));
}
