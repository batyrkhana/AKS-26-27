# Bat 12/31/2026 - The following code saves the calibration parameters as 2 files with the same values:
# Bat 12/31/2026 -  calibration.json    is what is being used to read back parameters by this tool
# Bat 12/31/2026 -  calibration_values.h    is what is read by the flight code, don't edit this file by hand. 
import json
import math
import os
import zlib
import boards
import imu_math

class SaveError(Exception):
    pass

# Bat 12/31/2026 - Define how many numbers each value has
sizes = {"gyroBias": 3, "accelBias": 3, "accelScale": 3, "axisMap": 9, "pressureOffset": 1}
values_of_kind = {"imu": {"gyroBias", "accelBias", "accelScale", "axisMap"}, "barometer": {"pressureOffset"}}

def folder(year, board):
    return boards.root / year / board

# Bat 12/31/2026 - Flatten the different shapes / formats into a singular list to be used
def flat(value):
    if not isinstance(value, list):
        return [value]
    return [number for item in value for number in flat(item)]

def is_axis_map(value):
    rows_ok = isinstance(value, list) and len(value) == 3 and all(isinstance(r, list) and len(r) == 3 for r in value)
    return (rows_ok and all(sorted(abs(n) for n in row) == [0, 0, 1] for row in value)
            and imu_math.determinant(value) == 1)

# Bat 12/31/2026 - Stops impossible values before they can reach the rocket
def check(sensors, data):
    models = dict(sensors)
    for name, values in data["sensors"].items():
        if name not in models:
            raise SaveError(f"{name} is not on this board.")
        names = set(values) - {"date"}
        if not names <= values_of_kind[boards.models[models[name]]]:
            raise SaveError(f"{name} has a value that does not belong to this type of sensor.")
        if ("accelBias" in names) != ("accelScale" in names):
            raise SaveError(f"{name} needs both accelBias and accelScale.")
        for value_name in names:
            numbers = flat(values[value_name])
            if len(numbers) != sizes[value_name] or not all(type(n) in (int, float) and math.isfinite(n) for n in numbers):
                raise SaveError(f"{name} {value_name} is damaged.")
        if not all(0.8 < n < 1.2 for n in values.get("accelScale", [])):
            raise SaveError(f"{name} accelScale is too far from 1.")
        if "axisMap" in names and not is_axis_map(values["axisMap"]):
            raise SaveError(f"{name} axisMap is not a real set of axes.")
    if data["boardToRocket"] is not None and not is_axis_map(data["boardToRocket"]):
        raise SaveError("boardToRocket is not a real set of axes.")

# Bat 12/31/2026 - Reads what was saved before, initially a new board is an empty read
def load(year, board, sensors):
    file = folder(year, board) / "calibration.json"
    if not file.exists():
        return {"board": f"{year}/{board}", "boardToRocket": None, "sensors": {}}
    try:
        data = json.loads(file.read_text(encoding="utf-8"))
        if data["board"] != f"{year}/{board}":
            raise SaveError(f"calibration.json belongs to {data['board']}.")
        check(sensors, data)
    except (ValueError, KeyError, TypeError, AttributeError):
        raise SaveError("calibration.json is damaged. Get the old one back from Git.") from None
    return data

# Bat 12/31/2026 - Writes new values over old ones
def merge(old, new_values, date):
    data = json.loads(json.dumps(old))      
    for name, values in new_values.items():
        if name == "boardToRocket":
            data["boardToRocket"] = values
        else:
            data["sensors"].setdefault(name, {}).update(values, date=date)
    return data

# Bat 12/31/2026 - Embed an indicator to use for cross referencing later
def calibration_id(data):
    text = json.dumps(data, sort_keys=True, separators=(",", ":"))
    return f"{zlib.crc32(text.encode()):08X}"

# Bat 12/31/2026 - Turns a Python value into C++ text. Example: True is converted into true and 0.5 is converted into 0.5f
def cpp(value):
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, list):
        return "{" + ", ".join(cpp(v) for v in value) + "}"
    if isinstance(value, int):
        return str(value)
    text = f"{value:.9g}"
    return text + ("f" if "." in text or "e" in text else ".0f")

def floats(numbers):
    return [float(n) for n in numbers]

same_axes = [[1, 0, 0], [0, 1, 0], [0, 0, 1]]

# Bat 12/31/2026 - This is where the C++ file is being written
def header_text(sensors, data):
    lines = ["#pragma once",
             "// Made by the calibration tool. Do not edit: change it by calibrating again",
             '#include "calibration_types.h"', "",
             f'constexpr char calibrationBoard[] = "{data["board"]}";',
             f'constexpr char calibrationId[]    = "{calibration_id(data)}";', "",
             "constexpr RocketDirection boardToRocket = "
             f"{{{cpp(data['boardToRocket'] is not None)}, {cpp(data['boardToRocket'] or same_axes)}}};", "",
             "// gyro OK, gyro bias, accel OK, accel bias, accel scale, axes OK, axis map",
             "constexpr ImuCalibration imuCalibrations[] = {"]
    for name in boards.sensors_of_kind(sensors, "imu"):
        v = data["sensors"].get(name, {})
        parts = ["gyroBias" in v, floats(v.get("gyroBias", [0, 0, 0])),
                 "accelBias" in v, floats(v.get("accelBias", [0, 0, 0])), floats(v.get("accelScale", [1, 1, 1])),
                 "axisMap" in v, v.get("axisMap", same_axes)]
        lines.append(f"    {cpp(parts)},  // {name}")
    lines += ["};", "", "// offset OK, offset", "constexpr BarometerCalibration barometerCalibrations[] = {"]
    for name in boards.sensors_of_kind(sensors, "barometer"):
        v = data["sensors"].get(name, {})
        lines.append(f"    {cpp(['pressureOffset' in v, float(v.get('pressureOffset', 0))])},  // {name}")
    return "\n".join(lines + ["};", ""])

# Bat 12/31/2026 - Initial behavior is that a new calib file is written alongside the old one and then once finished, the old one is replaced
def save(year, board, sensors, data):
    check(sensors, data)
    files = {"calibration.json": json.dumps(data, indent=2) + "\n", "calibration_values.h": header_text(sensors, data)}
    for name, text in files.items():
        (folder(year, board) / (name + ".new")).write_text(text, encoding="utf-8", newline="\n")
    for name in files:
        os.replace(folder(year, board) / (name + ".new"), folder(year, board) / name)


def files_agree(year, board, sensors):
    file = folder(year, board) / "calibration_values.h"
    return file.exists() and file.read_text(encoding="utf-8") == header_text(sensors, load(year, board, sensors))