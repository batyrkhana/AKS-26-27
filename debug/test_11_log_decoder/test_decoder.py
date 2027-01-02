# Tests the laptop decoder with made-up logs. Run it with: python test_decoder.py
# The logs are built here byte by byte from log_record.h, without using any of the decoder's own code.
# If both sides shared code, a mistake in it would cancel out and the test would still pass.
import contextlib
import csv
import io
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "logging"))
import decode_log

headerBytes = 4096
rowBytes = 232
recordingId = 0x3A7C
missing, ok, old = 0, 1, 2


# ---------- Building a log ----------
# The same bit-by-bit checksum as checksum16() in log_record.cpp
def checksum16(data, start):
    total = start
    for byte in data:
        total ^= byte << 8
        for bit in range(8):
            total = ((total << 1) ^ 0x1021 if total & 0x8000 else total << 1) & 0xFFFF
    return total


def finish_row(row_type, body, recording_id, checksum=checksum16):
    size = 8 + len(body)
    start = struct.pack("<HBBH", 0xAC5A, row_type, 1, size)
    return start + struct.pack("<H", checksum(start + b"\0\0" + body, recording_id)) + body


# Numbers that are different in every row and every sensor, so a mix-up is always noticed.
# They are whole numbers and quarters, which a 32-bit number stores exactly
def imu_numbers(loop, i):
    return [loop % 1000 + i + 0.25 * axis for axis in range(6)]


def barometer_numbers(loop, i):
    return [98000.5 + loop % 1000 + i, 20.25 + i]


def sensor_row(loop, recording_id=recordingId, start_us=3000000, imu_status=(ok, ok, ok), lost=0, late=0, skipped=0,
               checksum=checksum16):
    time_us = start_us + loop * 10000
    body = struct.pack("<QIIIIII", time_us, loop, late, skipped, lost, 464, 1500)
    for i, status in enumerate(imu_status):
        if status == missing:
            body += struct.pack("<QIBBH6f", 0, 0, missing, 0, 0, *[0] * 6)
        else:
            body += struct.pack("<QIBBH6f", time_us - 100 - i, loop * 2, status, 1, 0, *imu_numbers(loop, i))
    for i in range(3):
        body += struct.pack("<QIBBH2f", time_us - 200 - i, loop, ok, 0, 0, *barometer_numbers(loop, i))
    row = finish_row(1, body, recording_id, checksum)
    assert len(row) == rowBytes
    return row


# The offsets are written out by hand from the structs in log_record.h
def column_list():
    lines = ["1,loop,u32,16", "1,time_us,u64,8"]
    for i in range(3):
        start = 40 + 40 * i
        lines += [f"1,imu{i}_status,u8,{start + 12}", f"1,imu{i}_is_new,u8,{start + 13}",
                  f"1,imu{i}_time_us,u64,{start}", f"1,imu{i}_new_count,u32,{start + 8}"]
        names = ("accel_x", "accel_y", "accel_z", "gyro_x", "gyro_y", "gyro_z")
        lines += [f"1,imu{i}_raw_{name},f32,{start + 16 + 4 * n}" for n, name in enumerate(names)]
    for i in range(3):
        start = 160 + 24 * i
        lines += [f"1,baro{i}_status,u8,{start + 12}", f"1,baro{i}_is_new,u8,{start + 13}",
                  f"1,baro{i}_time_us,u64,{start}", f"1,baro{i}_new_count,u32,{start + 8}",
                  f"1,baro{i}_raw_pressure_pa,f32,{start + 16}", f"1,baro{i}_raw_temp_c,f32,{start + 20}"]
    lines += ["1,loop_late_count,u32,20", "1,loop_skipped_count,u32,24", "1,log_rows_lost,u32,28",
              "1,log_buffer_used_bytes,u32,32", "1,log_longest_pause_us,u32,36"]
    return "\n".join(lines) + "\n"


def file_header(recording_id=recordingId, columns=None, version=1):
    header = b"ZENITHLG" + struct.pack("<HHHH", version, headerBytes, rowBytes, 100)
    header += b"2027/breadboard".ljust(32, b"\0") + b"abc1234-dirty".ljust(48, b"\0")
    header += b"imu0=BNO085,imu1=LSM6DSV80X,imu2=BNO085,baro0=BMP390,baro1=BMP390,baro2=BMP581".ljust(96, b"\0")
    header += (columns or column_list()).encode().ljust(3900, b"\0") + struct.pack("<H", recording_id)
    assert len(header) == headerBytes - 2
    return header + struct.pack("<H", checksum16(header, 0xFFFF))


def rows_from(first, last, **options):
    return b"".join(sensor_row(loop, **options) for loop in range(first, last + 1))


def flip_byte(data, at):
    return data[:at] + bytes([data[at] ^ 0xFF]) + data[at + 1:]


# ---------- The tests ----------
class DecoderTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)
        self.log = self.folder / "LOG0001.BIN"

    # Decodes the bytes and returns (rows of the table, report). Also checks that the log was not changed
    def decode(self, data, **options):
        self.log.write_bytes(data)
        folder, report = decode_log.decode(self.log, **options)
        self.assertEqual(self.log.read_bytes(), data)
        with open(folder / "sensors.csv", newline="") as file:
            return list(csv.DictReader(file)), report

    def check_loops(self, table, expected):
        self.assertEqual([int(row["loop"]) for row in table], list(expected))

    def test_exact_values(self):
        table, report = self.decode(file_header() + rows_from(1, 100, late=2, skipped=3, lost=4))
        self.check_loops(table, range(1, 101))
        self.assertEqual(list(table[0])[:2], ["loop", "time_us"])
        for row in table:
            loop, time_us = int(row["loop"]), 3000000 + int(row["loop"]) * 10000
            self.assertEqual(int(row["time_us"]), time_us)
            for i in range(3):
                self.assertEqual(row[f"imu{i}_status"], "OK")
                self.assertEqual(row[f"imu{i}_is_new"], "1")
                self.assertEqual(int(row[f"imu{i}_time_us"]), time_us - 100 - i)
                self.assertEqual(int(row[f"imu{i}_new_count"]), loop * 2)
                names = ("accel_x", "accel_y", "accel_z", "gyro_x", "gyro_y", "gyro_z")
                self.assertEqual([float(row[f"imu{i}_raw_{name}"]) for name in names], imu_numbers(loop, i))
                self.assertEqual(row[f"baro{i}_is_new"], "0")
                self.assertEqual(int(row[f"baro{i}_time_us"]), time_us - 200 - i)
                self.assertEqual(int(row[f"baro{i}_new_count"]), loop)
                numbers = [float(row[f"baro{i}_raw_pressure_pa"]), float(row[f"baro{i}_raw_temp_c"])]
                self.assertEqual(numbers, barometer_numbers(loop, i))
            self.assertEqual([row[name] for name in ("loop_late_count", "loop_skipped_count", "log_rows_lost",
                                                     "log_buffer_used_bytes", "log_longest_pause_us")],
                             ["2", "3", "4", "464", "1500"])
        self.assertIn("Average rate:             100.00", report)
        self.assertIn("Longest gap:              10.00 ms", report)
        self.assertIn("Rows lost by the logger:  4", report)
        self.assertIn("After that:               the end of the file", report)

    def test_any_32_bit_number_comes_back_exactly(self):
        row = bytearray(sensor_row(1))
        for number in (0.1, 9.80665, -1e-30, 3.4e38):
            stored = struct.pack("<f", number)
            body = bytes(row[8:56]) + stored + bytes(row[60:])      # imu0_raw_accel_x is at 56
            table, _ = self.decode(file_header() + finish_row(1, body, recordingId), overwrite=True)
            self.assertEqual(struct.pack("<f", float(table[0]["imu0_raw_accel_x"])), stored)

    def test_missing_sensor_is_blank(self):
        data = file_header() + rows_from(1, 10, imu_status=(ok, missing, old))
        table, report = self.decode(data)
        for row in table:
            self.assertEqual(row["imu1_status"], "MISSING")
            blank = [name for name in row if name.startswith("imu1_") and row[name] == ""]
            self.assertEqual(len(blank), 8)         # Time, count and 6 raw values
            self.assertEqual(row["imu2_status"], "OLD")
            self.assertNotEqual(row["imu2_raw_accel_x"], "")
        self.assertRegex(report, r"imu1 .*OK 0\.0% .*MISSING 100\.0%")
        self.assertRegex(report, r"imu2 .*OLD 100\.0%")

    # Every place inside a row is tried once, including the marker, the length and the checksum
    def test_one_changed_byte_loses_one_row(self):
        data = file_header() + rows_from(1, 5)
        for place in range(rowBytes):
            table, report = self.decode(flip_byte(data, headerBytes + 2 * rowBytes + place), overwrite=True)
            self.check_loops(table, (1, 2, 4, 5))
            self.assertIn("Damaged bytes skipped:    232 in 1 place(s)", report)
            self.assertIn("Rows missing in total:    1", report)

    def test_piece_missing_in_the_middle(self):
        data = file_header() + rows_from(1, 100)
        cut = headerBytes + 20 * rowBytes + 100             # In the middle of row 21
        table, report = self.decode(data[:cut] + data[cut + 5 * 512:])
        # 2560 bytes are gone. Row 33 is the first complete row after the cut
        self.check_loops(table, [*range(1, 21), *range(33, 101)])
        self.assertIn("in 1 place(s)", report)
        self.assertIn("Rows missing in total:    12", report)

    def test_rows_the_logger_lost_are_not_damage(self):
        table, report = self.decode(file_header() + rows_from(1, 10) + rows_from(500, 510, lost=489))
        self.check_loops(table, [*range(1, 11), *range(500, 511)])
        self.assertIn("Damaged bytes skipped:    0", report)
        self.assertIn("Rows lost by the logger:  489", report)
        self.assertIn("Longest gap:              4900.00 ms, 0.09 s", report)

    def test_cut_off_file(self):
        table, report = self.decode((file_header() + rows_from(1, 10))[:-100])
        self.check_loops(table, range(1, 10))
        self.assertIn("Damaged bytes skipped:    0", report)

    def test_only_a_header(self):
        table, report = self.decode(file_header())
        self.assertEqual(table, [])
        self.assertIn("No good rows were found.", report)

    def test_zeros_at_the_end(self):
        table, report = self.decode(file_header() + rows_from(1, 50) + bytes(1000000))
        self.check_loops(table, range(1, 51))
        self.assertIn("only zeros in the next 1000000 bytes", report)

    # A power cut left a new file on top of an older one. The old rows are at the same places in the file, so
    # their loop and time simply continue forward (2 ms later). Only the recording number is different
    def test_older_recording_at_the_end(self):
        def older(recording_id):
            return file_header(recording_id) + rows_from(1, 400, recording_id=recording_id, start_us=3002000)

        # 64 rows end exactly at a block, so an old row follows directly. 100 rows end inside a block
        for new_rows in (64, 100):
            newer = file_header() + rows_from(1, new_rows)
            blocks_end = len(newer) // 512 * 512
            complete = (blocks_end - headerBytes) // rowBytes
            table, report = self.decode(newer[:blocks_end] + older(0x3A7D)[blocks_end:], overwrite=True)
            self.check_loops(table, range(1, complete + 1))
            self.assertIn("no good row, only damaged or older data", report)
            self.assertIn("Damaged bytes skipped:    0", report)

            # With the same number the old rows do get in, so the number is really what keeps them out
            table, _ = self.decode(newer[:blocks_end] + older(recordingId)[blocks_end:], overwrite=True)
            self.assertEqual(table[-1]["loop"], "400")

    def test_new_file_without_rows_on_top_of_an_older_one(self):
        table, _ = self.decode(file_header() + rows_from(1, 50, recording_id=0x1111))
        self.assertEqual(table, [])

    # The second safety net: the recording number is the same by chance
    def test_going_backwards_is_left_out(self):
        earlier_time = rows_from(200, 210, start_us=500000)
        table, report = self.decode(file_header() + rows_from(101, 200) + rows_from(50, 150) + earlier_time)
        self.check_loops(table, range(101, 201))
        self.assertIn("WARNING: 112 row(s) were left out", report)

    def test_a_long_bad_stretch_stops_the_search(self):
        data = file_header() + rows_from(1, 5) + bytes(decode_log.searchBytes + 5000) + rows_from(6, 8)
        table, report = self.decode(data)
        self.check_loops(table, range(1, 6))
        self.assertIn("bytes were not searched, use --scan-all", report)
        table, _ = self.decode(data, overwrite=True, scan_all=True)
        self.check_loops(table, range(1, 9))

    def test_unknown_row_type(self):
        other = finish_row(7, b"something new", recordingId)
        table, report = self.decode(file_header() + rows_from(1, 3) + other + rows_from(4, 6) + other)
        self.check_loops(table, range(1, 7))
        self.assertIn("Unknown row type 7:       2 row(s) skipped", report)
        self.assertIn("Damaged bytes skipped:    0", report)

    def test_offsets_come_from_the_header(self):
        columns = "1,time_us,u64,8\n1,loop,u32,16\n1,imu0_status,u8,52\n2,filter_height,f32,8\n"
        table, _ = self.decode(file_header(columns=columns) + rows_from(1, 3))
        self.assertEqual(table[2], {"loop": "3", "time_us": "3030000", "imu0_status": "OK"})

    def test_start_and_end(self):
        table, report = self.decode(file_header() + rows_from(1, 500), start=1, end=2)
        self.check_loops(table, range(101, 202))
        self.assertIn("Rows:                     500", report)
        self.assertIn("Rows in sensors.csv:      101", report)

    def test_excel_warning(self):
        limit = decode_log.excelRowLimit
        self.addCleanup(setattr, decode_log, "excelRowLimit", limit)
        decode_log.excelRowLimit = 11
        _, report = self.decode(file_header() + rows_from(1, 10))       # 10 rows and the names are 11 lines
        self.assertNotIn("Excel", report)
        _, report = self.decode(file_header() + rows_from(1, 11), overwrite=True)
        self.assertIn("Excel", report)

    # Bad logs must stop with a clear message and must not leave an output folder
    def check_refused(self, data, message):
        self.log.write_bytes(data)
        with self.assertRaisesRegex(decode_log.LogError, message):
            decode_log.decode(self.log)
        self.assertFalse((self.folder / "LOG0001").exists())

    def test_bad_files_are_refused(self):
        good = file_header() + rows_from(1, 3)
        self.check_refused(b"X" + good[1:], "not a ZENITH log")
        self.check_refused(flip_byte(good, 30), "header is damaged")
        self.check_refused(file_header(version=2), "format 2")
        self.check_refused(b"", "too short")
        self.check_refused(good[:4000], "too short")
        self.check_refused(file_header(columns="1,loop,u32\n"), "makes no sense")
        self.check_refused(file_header(columns="1,loop,u32,230\n"), "does not fit")

    def test_force_reads_a_damaged_header(self):
        table, report = self.decode(flip_byte(file_header() + rows_from(1, 3), 30), force=True)
        self.check_loops(table, range(1, 4))
        self.assertIn("the header is damaged", report)

    def test_old_output_is_kept(self):
        self.decode(file_header() + rows_from(1, 3))
        with self.assertRaisesRegex(decode_log.LogError, "--overwrite"):
            decode_log.decode(self.log)
        self.decode(file_header() + rows_from(1, 3), overwrite=True)
        info = (self.folder / "LOG0001" / "file_info.txt").read_text(encoding="utf-8")
        for text in ("2027/breadboard", "abc1234-dirty", "imu1=LSM6DSV80X", "m/s^2", "Rows:"):
            self.assertIn(text, info)

    def test_command_line(self):
        self.log.write_bytes(file_header() + rows_from(1, 3))
        arguments, printed = sys.argv, io.StringIO()
        self.addCleanup(setattr, sys, "argv", arguments)
        sys.argv = ["decode_log.py", str(self.log), "--out", str(self.folder / "results")]
        with contextlib.redirect_stdout(printed):
            decode_log.main()
        self.assertIn("Rows:                     3", printed.getvalue())
        self.assertTrue((self.folder / "results" / "LOG0001" / "sensors.csv").is_file())


# ---------- Logs with tilt, height, speed and flight state (row version 2) ----------
# The old 232-byte tests above stay, because they prove that older logs can still be read
newRowBytes = 264
estimateList = "".join(f"1,{name},{kind},{232 + at}\n" for name, kind, at in (
    ("tilt_status", "u8", 0), ("tilt_deg", "f32", 8), ("tilt_gyro_error_deg", "f32", 12),
    ("pad_status", "u8", 1), ("pad_is_new", "u8", 2), ("pad_height_m", "f32", 16),
    ("filter_status", "u8", 3), ("filter_height_m", "f32", 20), ("filter_speed_mps", "f32", 24),
    ("filter_accel_mps2", "f32", 28), ("flight_state", "u8", 4)))


def new_header():
    header = bytearray(file_header(columns=column_list() + estimateList)[:-2])
    header[12:14] = struct.pack("<H", newRowBytes)
    return bytes(header) + struct.pack("<H", checksum16(header, 0xFFFF))


def new_row(loop, tilt=1, pad=1, filter=1, state=0):
    body = sensor_row(loop)[8:] + struct.pack("<5B3x6f", tilt, pad, 1, filter, state,
                                              tilt * 5.25, tilt * 0.5, pad * 10.5, filter * 11.5, filter * -12.5, filter * 13.5)
    row = finish_row(1, body, recordingId)
    assert len(row) == newRowBytes
    return row


class EstimateTest(unittest.TestCase):
    setUp, decode, check_loops = DecoderTest.setUp, DecoderTest.decode, DecoderTest.check_loops

    def test_estimates(self):
        rows = [new_row(1, tilt=0, pad=0, filter=0, state=255), new_row(2, filter=0, state=255)]
        rows += [new_row(3 + state, state=state) for state in range(5)] + [new_row(8, state=77)]
        table, report = self.decode(new_header() + b"".join(rows))
        self.check_loops(table, range(1, 9))

        names = ("tilt_deg", "tilt_gyro_error_deg", "pad_height_m", "filter_height_m", "filter_speed_mps",
                 "filter_accel_mps2")
        self.assertEqual([table[0][name] for name in names], [""] * 6)
        self.assertEqual([table[0][name] for name in ("tilt_status", "pad_status", "filter_status")], ["NOT READY"] * 3)
        self.assertEqual([table[1][name] for name in names], ["5.25", "0.5", "10.5", "", "", ""])
        self.assertEqual([table[2][name] for name in names], ["5.25", "0.5", "10.5", "11.5", "-12.5", "13.5"])
        self.assertEqual(table[2]["tilt_status"], "OK")
        self.assertEqual(table[2]["pad_is_new"], "1")
        self.assertEqual([row["flight_state"] for row in table],
                         ["NOT READY", "NOT READY", "GROUND", "BURN", "COAST", "OVERSHOOT", "DESCENT", "UNKNOWN 77"])
        self.assertEqual(float(table[2]["baro2_raw_pressure_pa"]), barometer_numbers(3, 2)[0])
        self.assertIn("filter ready 75.0% of the time", report)
        self.assertIn("COAST 12.5%", report)


if __name__ == "__main__":
    unittest.main()
