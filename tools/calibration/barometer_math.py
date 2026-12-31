# Bat 12/31/2026 - The following code turns barometer raw readings into calibrated values
# Bat 12/31/2026 - 1 reading = (name, time in us, [pressure in Pa, temperature in C])
from statistics import fmean, median, pstdev

minReadings = 100
maxSpread = 10.0                    # Bat 12/31/2026 - Pa, still air stays under this
lowest, highest = 30000, 110000     # Bat 12/31/2026 - Pa, any real pressure on the ground is between these
maxOffset = 300.0                   # Bat 12/31/2026 - Pa, further than this from the others means broken, not just offset
gravity = 9.80665
airGasConstant = 287.05             # Bat 12/31/2026 - J / (kg K)

class PressureError(Exception):
    pass

# Bat 12/31/2026 - Averages the pressure, but only if the air was really still
def still_pressure(readings):
    if len(readings) < minReadings:
        raise PressureError(f"Only {len(readings)} readings arrived, {minReadings} are needed. Check the wiring.")
    pressures = [numbers[0] for name, time_us, numbers in readings]
    if not lowest < fmean(pressures) < highest:
        raise PressureError("This pressure is impossible. Check the wiring.")
    if pstdev(pressures) > maxSpread:
        raise PressureError("The pressure was not steady. Close doors, keep the board still and record again.")
    return fmean(pressures)

# Bat 12/31/2026 - How much the pressure should drop after going up by height_m
def expected_drop(pressure, temperature_c, height_m):
    return pressure * gravity * height_m / (airGasConstant * (temperature_c + 273.15))

# Bat 12/31/2026 - TIME FOR A WORKOUT LADS: this is a test for the barometer response and how it works is as follows
# Bat 12/31/2026 - You will go an climb a flight of stars, as you go up, the pressure should drop
# Bat 12/31/2026 - Record at bottom, climb, and record at the top
def response_check(bottom, top, height_m):
    drops = {name: still_pressure(bottom[name]) - still_pressure(top[name]) for name in bottom}
    first = next(iter(bottom.values()))
    expected = expected_drop(still_pressure(first), fmean(numbers[1] for _, _, numbers in first), height_m)
    middle = median(drops.values())
    passed = {name: (drop, 0.6 * expected <= drop <= 1.4 * expected and abs(drop - middle) <= 6)
              for name, drop in drops.items()}
    return passed, expected

# Bat 12/31/2026 - The pressure offset is comuted when all pressure sensors are side bise side in the same air 
# Bat 12/31/2026 - Average of all the pressure sensors is counted as the truth GIVEN that there is no trusted reference
def pressure_offsets(recordings, reference=None):
    averages = {name: still_pressure(readings) for name, readings in recordings.items()}
    if reference is None:
        if len(averages) < 2:
            raise PressureError("At least 2 barometers are needed without a reference pressure.")
        middle = median(averages.values())
        for name, pressure in averages.items():
            if abs(pressure - middle) > maxOffset:
                raise PressureError(f"{name} is {abs(pressure - middle):.0f} Pa from the others. Replace it.")
        reference = fmean(averages.values())
    offsets = {name: pressure - reference for name, pressure in averages.items()}
    if max(abs(o) for o in offsets.values()) > maxOffset:
        raise PressureError("The reference is too far from the barometers. Check the number you typed.")
    return {name: {"pressureOffset": offset} for name, offset in offsets.items()}

# Bat 12/31/2026 - The following is the verification stage as after correction each barometer must be within 6 Pa of the middle one, so any 2 are within 12 Pa (about 1 m)
def verify(recordings, values):
    corrected = {name: still_pressure(recordings[name]) - v["pressureOffset"] for name, v in values.items()}
    middle = median(corrected.values())
    return {name: (pressure - middle, abs(pressure - middle) <= 6) for name, pressure in corrected.items()}