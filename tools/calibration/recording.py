# Bat 12/30/2026 - The following file just goes and records the readings from the sensors which will later be used for the calibration stage
import time
import terminal_ui as ui

settleSeconds = 1       # Bat 12/30/2026 - The first second is thrown away so the board can stop shaking

# Bat 12/30/2026 - Returns every new reading as {sensor name: [(name, time in us, [numbers]), ...]}
def record(teensy, names, seconds, doing="Hold still"):
    recorded = {name: [] for name in names}
    start = time.monotonic()
    last_shown = None
    for reading in teensy.readings("ALL"):
        passed = time.monotonic() - start - settleSeconds
        if passed >= seconds:
            break
        left = "wait" if passed < 0 else f"{seconds - passed:.0f} s left"
        if left != last_shown:
            print(f"\r  {doing}... {left}", end="      ", flush=True)
            last_shown = left
        if passed >= 0 and reading and reading[0] in recorded:
            recorded[reading[0]].append(reading)
    print("\r  Recorded.                          ")    
    return recorded

# Bat 12/30/2026 - Averages each number of 1 sensor, such as x, y and z
def average(readings):
    columns = zip(*(numbers for name, time_us, numbers in readings))
    return [sum(column) / len(readings) for column in columns]

# Bat 12/30/2026 - Shows the averages with the first being 0 for acceleration and the subsequent 3 for turn rate
def show_averages(title, recorded, first, decimals):
    ui.heading(title)
    ui.row(f"  {'':<12}{'x':>10}{'y':>10}{'z':>10}{'readings':>12}")
    for name, readings in recorded.items():
        if readings:
            xyz = average(readings)[first:first + 3]
            ui.row(f"  {name:<12}" + "".join(f"{n:10.{decimals}f}" for n in xyz) + f"{len(readings):12}")
        else:
            ui.row(f"  {name:<12}  NO READINGS")
    ui.border()