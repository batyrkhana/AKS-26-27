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

gravity = 9.80665
maxGravityError = 1.5       # Bat 12/31/2026 - m/s^2, how far the axis pointing up may be from 9.81
maxSideways = 2.0           # Bat 12/31/2026 - m/s^2, the most the other 2 axes may read

# Bat 12/31/2026 - Finds which sensor axis points up, returning 2 values: (the axis X/Y/Z as either 0/1/2) AND also the direction (+1 or -1)
def axis_pointing_up(accel, arrow):
    axis = max(range(3), key=lambda i: abs(accel[i]))
    sideways = max(abs(accel[i]) for i in range(3) if i != axis)
    if abs(abs(accel[axis]) - gravity) > maxGravityError or sideways > maxSideways:
        raise RecordingError(f"{arrow} up: no axis reads close to 9.81. Hold the arrow straight up. "
                             "If it was straight, this sensor is crooked or broken.")
    return axis, 1 if accel[axis] > 0 else -1

# Bat 12/31/2026 - The determinant is +1 for a real chip and -1 for a mirrored one that cannot exist
def determinant(m):
    return (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
          - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
          + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]))

# Bat 12/31/2026 - recordings = {"+X": readings with the board's +X arrow up, "-X": ..., and so on}
# Bat 12/31/2026 - axisMap: each row is 1 board axis, and says which sensor axis it is: board = axisMap * sensor
def six_positions(recordings):
    bias, scale = [0.0] * 3, [1.0] * 3
    axis_map = [[0] * 3 for _ in range(3)]
    for row, letter in enumerate("XYZ"):
        plus = still_average(recordings[f"+{letter}"])[:3]
        minus = still_average(recordings[f"-{letter}"])[:3]
        axis, sign = axis_pointing_up(plus, f"+{letter}")
        if axis_pointing_up(minus, f"-{letter}") != (axis, -sign):
            raise RecordingError(f"+{letter} and -{letter} are not opposites. Repeat the six positions in order.")
        axis_map[row][axis] = sign
        up, down = (plus[axis], minus[axis]) if sign > 0 else (minus[axis], plus[axis])
        bias[axis] = (up + down) / 2
        scale[axis] = 2 * gravity / (up - down)
    if determinant(axis_map) != 1:
        raise RecordingError("The axes do not fit together. Check the arrows on the board and repeat the six positions.")
    return {"accelBias": bias, "accelScale": scale, "axisMap": axis_map}

# Bat 12/31/2026 - board = axisMap * sensor
def turn_axes(axis_map, xyz):
    return [sum(m * v for m, v in zip(row, xyz)) for row in axis_map]

# Bat 12/31/2026 - Applies the values to 1 reading. If a value is missing then it gets skipped
def correct(numbers, values):
    accel, turn = numbers[:3], numbers[3:]
    if "accelBias" in values:
        accel = [(a - b) * s for a, b, s in zip(accel, values["accelBias"], values["accelScale"])]
    if "gyroBias" in values:
        turn = [t - b for t, b in zip(turn, values["gyroBias"])]
    if "axisMap" in values:
        accel, turn = turn_axes(values["axisMap"], accel), turn_axes(values["axisMap"], turn)
    return list(accel) + list(turn)

# Bat 12/31/2026 - Angle in degrees between 2 arrows
def angle_between(a, b):
    cosine = sum(x * y for x, y in zip(a, b)) / (hypot(*a) * hypot(*b))
    return degrees(acos(max(-1.0, min(1.0, cosine))))

# Bat 12/31/2026 - The largest angle between 2 IMUs in any position after both were corrected. If the angle is 0, then means mounted perfectly
def alignment(recordings_a, values_a, recordings_b, values_b):
    return max(angle_between(correct(still_average(recordings_a[arrow]), values_a)[:3],
                             correct(still_average(recordings_b[arrow]), values_b)[:3])
               for arrow in recordings_a)

# Bat 12/31/2026 - IMPORTANT TENTATIVE: LIMITS ARE 0.1 deg/s and 0.02 g
maxTurnLeft = radians(0.1)
maxGravityLeft = 0.02 * gravity

# Bat 12/31/2026 - Takes a new still recording outputting the largest turn rate in deg/s, the gravity error in g, and pass status
def verify(readings, values):
    corrected = correct(still_average(readings), values)
    turn_left = max(abs(t) for t in corrected[3:])
    gravity_left = abs(hypot(*corrected[:3]) - gravity)
    return degrees(turn_left), gravity_left / gravity, turn_left <= maxTurnLeft and gravity_left <= maxGravityLeft