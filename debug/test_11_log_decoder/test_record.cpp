#define _CRT_SECURE_NO_WARNINGS
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>
#include "log_record.h"

static int failedChecks = 0;
constexpr uint16_t testRecordingId = 0x4B1D;

static void check(const char* name, bool passed) {
    std::printf("%s  %s\n", passed ? "PASS" : "FAIL", name);
    if (!passed) {
        failedChecks++;
    }
}

struct Column { int rowType; std::string name; std::string numberType; size_t offset; };

static std::vector<Column> readColumns(const char* text) {
    std::vector<Column> columns;
    while (*text != '\0') {
        int rowType = 0, length = 0;
        char name[64] = "", numberType[8] = "";
        unsigned offset = 0;
        if (std::sscanf(text, "%d,%63[^,],%7[^,],%u%n", &rowType, name, numberType, &offset, &length) != 4
            || text[length] != '\n') {
            check("every line is row_type,name,number_type,offset", false);
            return columns;
        }
        columns.push_back({rowType, name, numberType, offset});
        text += length + 1;
    }
    return columns;
}

static size_t numberBytes(const std::string& type) {
    if (type == "u8")  return 1;
    if (type == "u16") return 2;
    if (type == "u32" || type == "f32") return 4;
    if (type == "u64") return 8;
    return 0;
}

static double readNumber(const SensorRow& row, const Column& column) {
    const char* place = reinterpret_cast<const char*>(&row) + column.offset;
    if (column.numberType == "f32") { float value;    std::memcpy(&value, place, 4); return value; }
    if (column.numberType == "u64") { uint64_t value; std::memcpy(&value, place, 8); return static_cast<double>(value); }
    if (column.numberType == "u32") { uint32_t value; std::memcpy(&value, place, 4); return value; }
    if (column.numberType == "u8")  { uint8_t value;  std::memcpy(&value, place, 1); return value; }
    return -1.0;
}

struct Expected { std::string name; double value; };

static std::vector<Expected> fillRow(SensorRow& row) {
    std::vector<Expected> expected;
    int next = 1;
    auto put = [&](const std::string& name, auto& field) {
        field = static_cast<std::remove_reference_t<decltype(field)>>(next);
        expected.push_back({name, static_cast<double>(next)});
        next++;
    };

    put("loop", row.loop);
    put("time_us", row.timeUs);
    for (int i = 0; i < imuCount; i++) {
        const std::string imu = "imu" + std::to_string(i);
        ImuColumns& data = row.imus[i];
        put(imu + "_status", data.status);
        put(imu + "_is_new", data.isNew);
        put(imu + "_time_us", data.timeUs);
        put(imu + "_new_count", data.newCount);
        put(imu + "_raw_accel_x", data.rawAccelX);
        put(imu + "_raw_accel_y", data.rawAccelY);
        put(imu + "_raw_accel_z", data.rawAccelZ);
        put(imu + "_raw_gyro_x", data.rawGyroX);
        put(imu + "_raw_gyro_y", data.rawGyroY);
        put(imu + "_raw_gyro_z", data.rawGyroZ);
    }
    for (int i = 0; i < barometerCount; i++) {
        const std::string baro = "baro" + std::to_string(i);
        BarometerColumns& data = row.barometers[i];
        put(baro + "_status", data.status);
        put(baro + "_is_new", data.isNew);
        put(baro + "_time_us", data.timeUs);
        put(baro + "_new_count", data.newCount);
        put(baro + "_raw_pressure_pa", data.rawPressurePa);
        put(baro + "_raw_temp_c", data.rawTempC);
    }
    EstimateColumns& estimates = row.estimates;
    put("tilt_status", estimates.tiltReady);
    put("tilt_deg", estimates.tiltDeg);
    put("tilt_gyro_error_deg", estimates.tiltGyroErrorDeg);
    put("pad_status", estimates.padReady);
    put("pad_is_new", estimates.padIsNew);
    put("pad_height_m", estimates.padHeightM);
    put("filter_status", estimates.filterReady);
    put("filter_height_m", estimates.filterHeightM);
    put("filter_speed_mps", estimates.filterSpeedMps);
    put("filter_accel_mps2", estimates.filterAccelMps2);
    put("flight_state", estimates.flightState);
    put("loop_late_count", row.loopLateCount);
    put("loop_skipped_count", row.loopSkippedCount);
    put("log_rows_lost", row.logRowsLost);
    put("log_buffer_used_bytes", row.logBufferUsedBytes);
    put("log_longest_pause_us", row.logLongestPauseUs);
    return expected;
}

static_assert(static_cast<int>(SensorStatus::missing) == 0 && static_cast<int>(SensorStatus::ok) == 1
    && static_cast<int>(SensorStatus::old) == 2);
static_assert(offsetof(ImuColumns, unused) == 14 && offsetof(BarometerColumns, unused) == 14);
static_assert(sensorRowVersion == 2);

static void testChecksumAndLabel() {
    check("checksum of 123456789 is 0x29B1", checksum16("123456789", 9) == 0x29B1);
    check("checksum of nothing is 0xFFFF", checksum16("", 0) == 0xFFFF);

    SensorRow row = {};
    fillRow(row);
    row.label.checksum = 0x1234;
    prepareLabel(&row, sizeof(row), RowType::sensors, sensorRowVersion, testRecordingId);
    check("label marker", row.label.marker == 0xAC5A);
    check("label type", row.label.type == 1);
    check("label version", row.label.version == sensorRowVersion);
    check("label size", row.label.bytes == 264);

    const uint16_t saved = row.label.checksum;
    row.label.checksum = 0;
    check("label checksum matches the row", checksum16(&row, sizeof(row), testRecordingId) == saved);
    int otherIdsAccepted = 0;
    for (int id = 0; id <= 0xFFFF; id++) {
        if (id != testRecordingId && checksum16(&row, sizeof(row), static_cast<uint16_t>(id)) == saved) {
            otherIdsAccepted++;
        }
    }
    check("the row fails under every other recordingId", otherIdsAccepted == 0);
    reinterpret_cast<uint8_t*>(&row)[100] ^= 1;
    check("one damaged bit changes the checksum", checksum16(&row, sizeof(row), testRecordingId) != saved);
}

static void testHeader(const FileHeader& header) {
    check("unused header bytes are zero", header.board[31] == 0 && header.codeVersion[47] == 0
        && header.sensorModels[95] == 0 && header.columnList[sizeof(header.columnList) - 1] == 0);
    check("header is 4096 bytes", sizeof(FileHeader) == 4096 && header.headerBytes == 4096);
    check("magic is ZENITHLG", std::memcmp(header.magic, "ZENITHLG", 8) == 0);
    check("format version", header.formatVersion == 1);
    check("sensor row is 264 bytes", header.sensorRowBytes == 264);
    check("100 loops per second", header.loopsPerSecond == 100);
    check("code version comes from the build", std::strcmp(header.codeVersion, "laptop-test") == 0);
    #ifdef BREADBOARD
    check("board", std::strcmp(header.board, "2027/breadboard") == 0);
    check("sensor models", std::strcmp(header.sensorModels,
        "imu0=BNO085,imu1=LSM6DSV80X,imu2=BNO085,baro0=BMP390,baro1=BMP390,baro2=BMP390") == 0);
    #else
    check("board", std::strcmp(header.board, "2027/fullscale") == 0);
    check("sensor models", std::strcmp(header.sensorModels,
        "imu0=LSM6DSV80X,imu1=LSM6DSV80X,imu2=LSM6DSV80X,baro0=BMP581,baro1=BMP581,baro2=BMP581") == 0);
    #endif
    check("recordingId is stored at byte 4092", header.recordingId == testRecordingId
        && offsetof(FileHeader, recordingId) == 4092);
    check("header checksum covers the first 4094 bytes", checksum16(&header, 4094) == header.checksum);
}

static void testColumns(const FileHeader& header) {
    const size_t textBytes = strnlen(header.columnList, sizeof(header.columnList));
    std::printf("      column list uses %zu of %zu bytes\n", textBytes, sizeof(header.columnList));
    check("column list ends with a zero", textBytes < sizeof(header.columnList));

    SensorRow row = {};
    const std::vector<Expected> expected = fillRow(row);
    const std::vector<Column> columns = readColumns(header.columnList);
    check("66 columns", columns.size() == 66 && expected.size() == 66);
    if (columns.size() != expected.size()) {
        return;
    }

    std::vector<bool> byteUsed(sizeof(SensorRow), false);
    for (size_t i = 0; i < columns.size(); i++) {
        const Column& column = columns[i];
        const size_t bytes = numberBytes(column.numberType);
        bool good = column.rowType == 1 && column.name == expected[i].name
            && bytes > 0 && column.offset + bytes <= sizeof(SensorRow);
        for (size_t b = 0; good && b < bytes; b++) {
            good = !byteUsed[column.offset + b];
            byteUsed[column.offset + b] = true;
        }
        good = good && readNumber(row, column) == expected[i].value;
        check(expected[i].name.c_str(), good);
    }

    size_t bytesListed = 0;
    for (bool used : byteUsed) {
        bytesListed += used ? 1 : 0;
    }
    check("no field was forgotten", bytesListed == sizeof(SensorRow) - sizeof(RowLabel) - 6 * 2 - 3);
}

int main() {
    static FileHeader header;
    std::memset(&header, 0xFF, sizeof(header));
    fillFileHeader(header, testRecordingId);

    testChecksumAndLabel();
    testHeader(header);
    testColumns(header);

    std::printf("\n%s: %d failed\n", failedChecks == 0 ? "ALL PASSED" : "FAILED", failedChecks);
    return failedChecks == 0 ? 0 : 1;
}
