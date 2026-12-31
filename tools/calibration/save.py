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