# Turns one flight log (LOG0001.BIN) into a table you can open in Excel, plus a short report.
# Use: python tools/logging/decode_log.py LOG0001.BIN
# The log itself is only read, never changed.
import argparse
import binascii
import mmap
import os
import re
import struct
import sys
from collections import Counter, namedtuple
from operator import itemgetter
from pathlib import Path

# Bat 01/01/2026 - Definition for what a log is supposed to look like 
magic = b"ZENITHLG"
knownFormat = 1
headerSize = 4096
headerStruct = struct.Struct("<8sHHHH32s48s96s3900sHH")
labelStruct = struct.Struct("<HBBHH")       # marker, type, version, bytes, checksum
rowMarker = 0xAC5A
sensorType = 1
statusNames = {0: "MISSING", 1: "OK", 2: "OLD"}
readyNames = {0: "NOT READY", 1: "OK"}
stateNames = {0: "GROUND", 1: "BURN", 2: "COAST", 3: "OVERSHOOT", 4: "DESCENT", 255: "NOT READY"}
estimateNames = ("tilt", "pad", "filter")      # Worked out by the flight code, not sensors
numberTypes = {"u8": ("B", 1), "u16": ("H", 2), "u32": ("I", 4), "u64": ("Q", 8), "f32": ("f", 4)}

searchBytes = 8 * 1024 * 1024       # Stop after this much without a good row (about 6 minutes of data)
excelRowLimit = 1048576


class LogError(Exception):
    pass


Column = namedtuple("Column", "name number_type offset")
Header = namedtuple("Header", "first_row row_bytes loops_per_second board code_version models columns "
                              "recording_id checksum_ok")


# Bat 01/01/2026 - Read the header
def text_of(raw):
    return raw.split(b"\0")[0].decode("ascii", "backslashreplace")


# Each line is "row_type,name,number_type,offset". Only the sensor rows are used for now
def read_columns(text, row_bytes):
    columns = []
    for line in text.splitlines():
        try:
            row_type, name, number_type, offset = line.split(",")
            size = numberTypes[number_type][1]
            row_type, offset = int(row_type), int(offset)
        except (ValueError, KeyError):
            raise LogError(f"A line in the header's column list makes no sense: {line!r}") from None
        if row_type != sensorType:
            continue
        if offset < labelStruct.size or offset + size > row_bytes:
            raise LogError(f"Column {name} does not fit inside a row.")
        columns.append(Column(name, number_type, offset))

    names = [column.name for column in columns]
    if len(set(names)) != len(names):
        raise LogError("The column list has the same name twice.")
    for needed in ("loop", "time_us"):
        if needed not in names:
            raise LogError(f"The column list has no {needed} column.")
    return columns


def read_header(data, force=False):
    raw = data[:headerSize]
    (found, version, first_row, row_bytes, rate, board, code, models,
     column_list, recording_id, saved_checksum) = headerStruct.unpack(raw)

    if found != magic:
        raise LogError("This is not a ZENITH log (the first 8 letters are wrong).")
    checksum_ok = binascii.crc_hqx(raw[:-2], 0xFFFF) == saved_checksum
    if not checksum_ok and not force:
        raise LogError("The header is damaged (wrong checksum). Add --force to try anyway, "
                       "but then check the columns carefully.")
    if version != knownFormat:
        raise LogError(f"This log uses format {version}, but this decoder only knows format {knownFormat}.")
    if first_row < headerSize or row_bytes <= labelStruct.size:
        raise LogError("The sizes in the header make no sense.")

    columns = read_columns(text_of(column_list), row_bytes)
    return Header(first_row, row_bytes, rate, text_of(board), text_of(code), text_of(models),
                  columns, recording_id, checksum_ok)


# Bat 01/01/2026 - Unpack the rows
# Bat 01/01/2026 - return a tuple
def picker(places):
    places = list(places)
    if len(places) > 1:
        return itemgetter(*places)
    return lambda values: tuple(values[p] for p in places)


# Bat 01/01/2026 - Define what each row is supposed to be looking like ie the formt
def make_row_struct(columns, row_bytes):
    layout, at = "<", 0
    for column in columns:
        if column.offset < at:
            raise LogError(f"Column {column.name} overlaps the one before it.")
        letter, size = numberTypes[column.number_type]
        layout += f"{column.offset - at}x{letter}"
        at = column.offset + size
    return struct.Struct(layout + f"{row_bytes - at}x")


# Bat 01/01/2026 - Tracker for where the numbers located for each unpacked row
class RowLayout:
    def __init__(self, header):
        columns = sorted(header.columns, key=lambda column: column.offset)
        self.place = {column.name: i for i, column in enumerate(columns)}
        self.unpack = make_row_struct(columns, header.row_bytes).unpack_from
        self.loop, self.time = self.place["loop"], self.place["time_us"]

        # Bat 01/01/2026 - "imu0_status" means that every column starting with "imu0_" belongs to the sensor imu0
        self.sensors = [column.name[:-len("_status")] for column in header.columns
                        if re.fullmatch(r"(imu|baro)\d+_status", column.name)]
        # Older logs have no estimates, so only use the ones in this log
        self.estimates = [name for name in estimateNames if name + "_status" in self.place]
        self.groups = self.sensors + self.estimates
        self.has_state = "flight_state" in self.place
        places = [self.place[group + "_status"] for group in self.groups]
        self.statuses = picker(places + ([self.place["flight_state"]] if self.has_state else []))


# Bat 01/01/2026 - Find the rows
# Walks through the file from row to row. After damage it searches for the next good row.
# Space is reserved before a flight, so after a power cut the end of the file can hold anything, even rows
# of an older log. Every recording has its own random number, and the row checksums start from it, so older
# rows fail the check. Loop or time going backwards is a second safety net.
class Recording:
    def __init__(self, data, header, layout, scan_all=False):
        self.data = data
        self.header = header
        self.layout = layout
        self.scan_all = scan_all
        self.good_end = header.first_row    # Bat 01/01/2026 - Where the last good row ended
        self.damaged_bytes = 0
        self.damaged_places = 0
        self.unknown_types = Counter()      # Bat 01/01/2026 - Good rows of a type this decoder does not know
        self.backwards_rows = 0

    # Bat 01/01/2026 - Gives (type, bytes in row) if a good row starts here, otherwise None
    def check_row(self, at):
        if at + labelStruct.size > len(self.data):
            return None
        marker, row_type, version, size, saved_checksum = labelStruct.unpack_from(self.data, at)
        if marker != rowMarker or size < labelStruct.size or at + size > len(self.data):
            return None
        if row_type == sensorType and size != self.header.row_bytes:
            return None
        row = self.data[at:at + size]
        result = binascii.crc_hqx(row[:6] + b"\0\0" + row[8:], self.header.recording_id)
        return (row_type, size) if result == saved_checksum else None

    def next_marker(self, at):
        limit = len(self.data)
        if not self.scan_all:
            limit = min(limit, self.good_end + searchBytes)
        return self.data.find(struct.pack("<H", rowMarker), at, limit)

    def note_damage(self, at):
        if at > self.good_end:
            self.damaged_bytes += at - self.good_end
            self.damaged_places += 1

    # Bat 01/01/2026 - Gives every sensor row of this recording in order
    def rows(self):
        loop_place, time_place = self.layout.loop, self.layout.time
        last_loop = last_time = -1
        at = self.good_end
        while at >= 0:
            found = self.check_row(at)
            if not found:
                at = self.next_marker(at + 1)
                continue

            row_type, size = found
            if row_type == sensorType:
                row = self.layout.unpack(self.data, at)
                if row[loop_place] <= last_loop or row[time_place] <= last_time:
                    self.backwards_rows += 1
                    at = self.next_marker(at + size)
                    continue
                last_loop, last_time = row[loop_place], row[time_place]
            else:
                self.unknown_types[row_type] += 1

            self.note_damage(at)
            at += size
            self.good_end = at
            if row_type == sensorType:
                yield row

    # Bat 01/01/2026 - Explains why the reading stopped, for the report
    def ending(self):
        left = len(self.data) - self.good_end
        searched = left if self.scan_all else min(left, searchBytes)
        if left == 0:
            return "the end of the file"
        # Bat 01/01/2026 - Compare small pieces of data 
        ends = range(self.good_end, self.good_end + searched, 1 << 20)
        pieces = (self.data[at:min(at + (1 << 20), self.good_end + searched)] for at in ends)
        only_zeros = not any(piece.strip(b"\0") for piece in pieces)
        what = "only zeros" if only_zeros else "no good row, only damaged or older data"
        text = f"{what} in the next {searched} bytes"
        if searched < left:
            text += f". The last {left - searched} bytes were not searched, use --scan-all for that"
        return text


# Bat 01/01/2026 - Write the table
class CsvLines:
    def __init__(self, layout, header):
        first = ["loop", "time_us"]
        self.names = first + [column.name for column in header.columns if column.name not in first]
        self.types = {column.name: column.number_type for column in header.columns}
        self.groups, self.estimates, self.has_state = layout.groups, layout.estimates, layout.has_state
        self.in_order = picker(layout.place[name] for name in self.names)
        self.patterns = {}

    def pattern_for(self, statuses):
        status_of = dict(zip(self.groups, statuses))
        cells = []
        for name in self.names:
            sensor, _, reading = name.partition("_")
            status = status_of.get(sensor)
            names = readyNames if sensor in self.estimates else statusNames
            if name == "flight_state":
                state = statuses[-1]
                cells.append("%.0s" + stateNames.get(state, f"UNKNOWN {state}"))
            elif status is not None and reading == "status":
                cells.append("%.0s" + names.get(status, f"UNKNOWN {status}"))
            elif status == 0 and reading != "is_new":
                cells.append("%.0s")
            else:
                # 9 digits are enough to get exactly the same 32-bit number back
                cells.append("%.9g" if self.types[name] == "f32" else "%d")
        return ",".join(cells) + "\n"

    def line(self, row, statuses):
        if statuses not in self.patterns:
            self.patterns[statuses] = self.pattern_for(statuses)
        return self.patterns[statuses] % self.in_order(row)


# Bat 01/01/2026 - Preparae teh numbers for the report
class Summary:
    def __init__(self):
        self.rows = 0
        self.rows_in_csv = 0
        self.first = self.last = None
        self.longest_gap_us = 0
        self.gap_start_us = 0          
        self.status_counts = Counter()


def write_csv(path, recording, layout, header, start=None, end=None):
    summary, lines = Summary(), CsvLines(layout, header)
    from_us = 0 if start is None else start * 1e6
    until_us = float("inf") if end is None else end * 1e6
    first_us = last_us = None

    with open(path, "w", encoding="utf-8", newline="", buffering=1 << 20) as file:
        file.write(",".join(lines.names) + "\n")
        for row in recording.rows():
            time_us = row[layout.time]
            if first_us is None:
                first_us = last_us = time_us
                summary.first = row
            if time_us - last_us > summary.longest_gap_us:
                summary.longest_gap_us = time_us - last_us
                summary.gap_start_us = last_us - first_us
            last_us = time_us
            summary.last = row
            summary.rows += 1
            statuses = layout.statuses(row)
            summary.status_counts[statuses] += 1

            if from_us <= time_us - first_us <= until_us:
                file.write(lines.line(row, statuses))
                summary.rows_in_csv += 1
    return summary


# Bat 01/01/2026 - Post extract report
def percent(part, whole):
    return f"{1000 * part // whole / 10:.1f}%"


def sensor_lines(summary, layout, header):
    models = dict(part.split("=", 1) for part in header.models.split(",") if "=" in part)
    lines = []
    for i, sensor in enumerate(layout.sensors):
        counts = Counter()
        for statuses, rows in summary.status_counts.items():
            counts[statuses[i]] += rows
        shares = "   ".join(f"{name} {percent(counts[number], summary.rows)}"
                            for number, name in ((1, "OK"), (2, "OLD"), (0, "MISSING")))
        lines.append(f"  {sensor:<6} {models.get(sensor, 'unknown model'):<14} {shares}")
    return lines


def estimate_lines(summary, layout):
    if not layout.estimates and not layout.has_state:
        return []
    lines, first = ["Worked out by the flight code:"], len(layout.sensors)
    for i, name in enumerate(layout.estimates, first):
        ready = sum(rows for statuses, rows in summary.status_counts.items() if statuses[i] == 1)
        lines.append(f"  {name:<6} ready {percent(ready, summary.rows)} of the time")
    if layout.has_state:
        counts = Counter()
        for statuses, rows in summary.status_counts.items():
            counts[statuses[-1]] += rows
        lines.append("  state  " + "   ".join(f"{stateNames.get(state, f'UNKNOWN {state}')} {percent(rows, summary.rows)}"
                                               for state, rows in sorted(counts.items())))
    return lines


def row_lines(summary, recording, layout, header):
    first, last = summary.first, summary.last
    seconds = (last[layout.time] - first[layout.time]) / 1e6
    rate = (summary.rows - 1) / seconds if seconds > 0 else 0
    loops_missing = last[layout.loop] - first[layout.loop] + 1 - summary.rows

    def final(name):
        return last[layout.place[name]] if name in layout.place else "not in this log"

    return [f"Rows:                     {summary.rows}",
            f"Duration:                 {seconds:.2f} s",
            f"Average rate:             {rate:.2f} rows per second (planned: {header.loops_per_second})",
            f"Longest gap:              {summary.longest_gap_us / 1000:.2f} ms, "
            f"{summary.gap_start_us / 1e6:.2f} s after the first row",
            f"Damaged bytes skipped:    {recording.damaged_bytes} in {recording.damaged_places} place(s)",
            f"Rows lost by the logger:  {final('log_rows_lost')} (its own count)",
            f"Rows missing in total:    {loops_missing} (from the loop numbers)",
            f"Late loops:               {final('loop_late_count')}",
            f"Skipped loops:            {final('loop_skipped_count')}",
            "Sensors:", *sensor_lines(summary, layout, header), *estimate_lines(summary, layout)]


def make_report(summary, recording, layout, header):
    lines = row_lines(summary, recording, layout, header) if summary.rows else ["No good rows were found."]
    for row_type, rows in sorted(recording.unknown_types.items()):
        lines.append(f"Unknown row type {row_type}:       {rows} row(s) skipped")
    lines.append(f"Stopped at byte:          {recording.good_end}")
    lines.append(f"After that:               {recording.ending()}")

    if recording.backwards_rows:
        lines.append(f"WARNING: {recording.backwards_rows} row(s) were left out, "
                     "because their loop or time went backwards.")
    if not header.checksum_ok:
        lines.append("WARNING: the header is damaged. The columns may be wrong.")
    if summary.rows_in_csv != summary.rows:
        lines.append(f"Rows in sensors.csv:      {summary.rows_in_csv} (only the part you asked for)")
    if summary.rows_in_csv + 1 > excelRowLimit:
        lines.append(f"WARNING: sensors.csv has more than {excelRowLimit} lines, so Excel will not show the end. "
                     "Use --start and --end (seconds) to save a shorter part.")
    return "\n".join(lines) + "\n"


def unit_of(name):
    if name == "flight_state":
        return "name of the state"
    if name in [estimate + "_status" for estimate in estimateNames]:
        return "OK or NOT READY"
    for ending, unit in (("_deg", "deg"), ("_mps2", "m/s^2"), ("_mps", "m/s"), ("_height_m", "m")):
        if name.endswith(ending):
            return unit
    if name.endswith("_status"):
        return "MISSING, OK or OLD"
    for part, unit in (("accel", "m/s^2"), ("gyro", "rad/s"), ("pressure", "Pa"), ("temp", "deg C")):
        if part in name:
            return unit
    for ending, unit in (("_us", "us"), ("_bytes", "bytes")):
        if name.endswith(ending):
            return unit
    return "-"


def make_info(log_path, size, header, report):
    lines = [f"Log file:           {log_path.name} ({size} bytes)",
             f"Format version:     {knownFormat}",
             f"Header checksum:    {'OK' if header.checksum_ok else 'WRONG'}",
             f"Recording number:   {header.recording_id}",
             f"Board:              {header.board}",
             f"Code version:       {header.code_version}",
             f"Loops per second:   {header.loops_per_second}",
             f"Bytes per row:      {header.row_bytes}",
             "", "SENSOR MODELS", *("  " + model for model in header.models.split(",")),
             "", "COLUMNS (name, unit, number type, place in the row)"]
    lines += [f"  {c.name:<24}{unit_of(c.name):<20}{c.number_type:<5}{c.offset}" for c in header.columns]
    lines += ["", "Raw values are from before calibration. An empty cell means there was nothing to save yet.",
              "", "REPORT", report]
    return "\n".join(lines)


# Bat 01/01/2026 - Put all of the little sections together after extraction
def output_folder(log_path, out, overwrite):
    folder = Path(out if out else log_path.parent) / log_path.stem
    if folder.exists() and not folder.is_dir():
        raise LogError(f"{folder} is a file, so a folder with that name cannot be made. Use --out.")
    if folder.exists() and any(folder.iterdir()) and not overwrite:
        raise LogError(f"{folder} already has files in it. Add --overwrite to replace the old output.")
    return folder


def decode(log_path, out=None, overwrite=False, start=None, end=None, force=False, scan_all=False):
    log_path = Path(log_path)
    size = log_path.stat().st_size
    if size < headerSize:
        raise LogError("The file is too short to be a log.")
    folder = output_folder(log_path, out, overwrite)

    # Bat 01/01/2026 - mmap lets us use the file like one long list of bytes
    with open(log_path, "rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as data:
        header = read_header(data, force)
        layout = RowLayout(header)
        recording = Recording(data, header, layout, scan_all)

        # Bat 01/01/2026 - Only add the name for the table once it is finished
        folder.mkdir(parents=True, exist_ok=True)
        unfinished = folder / "sensors.csv.unfinished"
        try:
            summary = write_csv(unfinished, recording, layout, header, start, end)
            report = make_report(summary, recording, layout, header)
            os.replace(unfinished, folder / "sensors.csv")
        finally:
            unfinished.unlink(missing_ok=True)
    (folder / "file_info.txt").write_text(make_info(log_path, size, header, report), encoding="utf-8")
    return folder, report


def main():
    parser = argparse.ArgumentParser(description="Turns a ZENITH log (.BIN) into sensors.csv and file_info.txt")
    parser.add_argument("log", help="for example LOG0001.BIN")
    parser.add_argument("--out", help="where to put the new folder (normally next to the log)")
    parser.add_argument("--overwrite", action="store_true", help="replace the output of an earlier run")
    parser.add_argument("--start", type=float, help="first second to save, counted from the first row")
    parser.add_argument("--end", type=float, help="last second to save, counted from the first row")
    parser.add_argument("--force", action="store_true", help="continue even if the header is damaged")
    parser.add_argument("--scan-all", action="store_true", help="search the whole file for rows (slower)")
    choices = parser.parse_args()
    if choices.start is not None and choices.end is not None and choices.end < choices.start:
        parser.error("--end must be after --start")

    try:
        folder, report = decode(choices.log, choices.out, choices.overwrite, choices.start, choices.end,
                                choices.force, choices.scan_all)
    except PermissionError as error:
        sys.exit(f"ERROR: cannot use {error.filename}. If it is open in Excel, close it and try again.")
    except (LogError, OSError) as error:
        sys.exit(f"ERROR: {error}")
    print(report, end="")
    print(f"Saved in {folder}")


if __name__ == "__main__":
    main()
