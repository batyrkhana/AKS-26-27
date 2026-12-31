# Bat 12/31/2026 - Conversion of IMU recordings into calibration values
# Bat 12/31/2026 - You will only find the math here
# Bat 12/31/2026 - Here one reading is represented like this: (name, time in us, [accel x, y, z, turn x, y, z]) in m/s^2 and rad/s
from math import acos, degrees, hypot, radians
from statistics import fmean, pstdev

minReadings = 100           # Bat 12/31/2026 - fewer than this means that the sensor kept dropping out
maxTurnSpread = 0.02        # Bat 12/31/2026 - rad/s, a still gyro stays under this
maxAccelSpread = 0.3        # Bat 12/31/2026 - m/s^2, a still accelerometer stays under this
maxGyroBias = 0.087         # Bat 12/31/2026 - rad/s, about 5 deg/s

class RecordingError(Exception):
    pass

# Bat 12/31/2026 - Convert a list of readings into 6 columns: all of the accel x, then all of the accel y, and so on
def columns(readings):
    return list(zip(*(numbers for name, time_us, numbers in readings)))

# Bat 12/31/2026 - Averages all 6 numbers if the board is  still
def still_average(readings):
    if len(readings) < minReadings:
        raise RecordingError(f"Only {len(readings)} readings arrived, {minReadings} are needed. Check the wiring.")
    data = columns(readings)
    if max(pstdev(c) for c in data[:3]) > maxAccelSpread or max(pstdev(c) for c in data[3:]) > maxTurnSpread:
        raise RecordingError("The board moved. Put it down, let go and record again.")
    return [fmean(c) for c in data]

# Bat 12/31/2026 - Determines gyro bias (gyro bias is basically what the readings are when nothing is turning)
def gyro_bias(readings):
    bias = still_average(readings)[3:]
    if max(abs(b) for b in bias) > maxGyroBias:
        raise RecordingError("The gyro is too far from 0. The board was turning, or this gyro is broken.")
    return {"gyroBias": bias}