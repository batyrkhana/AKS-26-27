# Bat 12/29/2026 - Here is the starting point for calibration menus Path: year -> board -> what to calibrate -> sensor
import msvcrt
import re
import time
import boards
import connection
import recording
import terminal_ui as ui

# Bat 12/29/2026 - Draws a numbered menu and returns the choice, to go back it would be NONE
def choose(title, options, extra=None):
    while True:
        ui.heading(title)
        for number, option in enumerate(options, start=1):
            ui.row(f"  [{number}]  {option}")
        if extra:
            ui.row(f"  [a]  {extra}")
        ui.row("  [b]  Back")
        ui.border()
        answer = input("  Select > ").strip().lower()
        if answer == "b":
            return None
        if answer == "a" and extra:
            return "add"
        if answer.isdecimal() and 1 <= int(answer) <= len(options):
            return int(answer) - 1
        print("  That is not one of the options.")

# Bat 12/29/2026 - Shows a list of steps. Each step gets connected to real code later
def steps_menu(title, steps):
    while True:
        choice = choose(title, steps)
        if choice is None:
            return
        print(f"  {steps[choice]}: not built yet.")

# Bat 12/30/2026 - The following code requests if a recording is to be kept with the following conditions: True = keep, False = record again, None = stop
def ask_keep():
    while True:
        answer = input("  [Enter] Keep   [r] Record again   [b] Stop > ").strip().lower()
        if answer in ("", "r", "b"):
            return {"": True, "r": False, "b": None}[answer]

# Bat 12/30/2026 - Records all of the IMUs at once, 1 position at a time. Returns {position: recording} or None if stopped
def record_positions(year, board, sensors, title, positions, seconds, first, decimals):
    imus = boards.sensors_of_kind(sensors, "imu")
    recordings = {}
    with connection.Board(year, board, sensors) as teensy:
        for number, (position, instruction) in enumerate(positions, start=1):
            keep = False
            while not keep:
                print(f"\n  STEP {number} of {len(positions)}: {instruction}")
                if input("  Press Enter to start, or b to stop > ").strip().lower() == "b":
                    return None
                recordings[position] = recording.record(teensy, imus, seconds)
                recording.show_averages(f"{title} | {position}", recordings[position], first, decimals)
                keep = ask_keep()
                if keep is None:
                    return None
    return recordings

def gyro_bias(year, board, sensors):
    positions = [("still", "Put the board on a table and do not touch it.")]
    return record_positions(year, board, sensors, "GYRO BIAS (rad/s)", positions, 30, first=3, decimals=5)

def six_positions(year, board, sensors):
    positions = [(arrow, f"Point the board's {arrow} arrow straight UP and hold it still.")
                 for arrow in ("+X", "-X", "+Y", "-Y", "+Z", "-Z")]
    return record_positions(year, board, sensors, "SIX-POSITION TEST (m/s^2)", positions, 10, first=0, decimals=3)

# Bat 12/30/2026 - The steps that record. Every IMU gets recorded, no matter which 1 was picked
recorders = {"Gyro Bias": gyro_bias, "Six-Position Test": six_positions}

# Bat 12/30/2026 - Pick 1 IMU, then pick what to do with it
def imu_menu(year, board, sensors):
    title = f"ACS{year} > {board} > IMUs"
    imus = boards.sensors_of_kind(sensors, "imu")
    steps = ["Gyro Bias", "Six-Position Test", "Gyro Direction"]
    while True:
        choice = choose(title, imus)
        if choice is None:
            return
        while True:
            step = choose(f"{title} > {imus[choice]}", steps)
            if step is None:
                break
            if steps[step] not in recorders:
                print(f"  {steps[step]}: not built yet.")
                continue
            try:
                if recorders[steps[step]](year, board, sensors) is None:
                    print("  Stopped. Nothing was kept.")
                else:
                    print("  Recording finished. The math and saving are not connected yet.")
            except connection.BoardError as error:
                print(f"\n  {error}")

# Bat 12/29/2026 - Checks that every sensor works and sends new readings. IF all of the sensors have passed this check, TRUE is returned
def check_sensors(year, board, sensors):
    seconds = 2
    counts = {name: 0 for name, model in sensors}
    with connection.Board(year, board, sensors) as teensy:
        print(f"  Counting new readings for {seconds} seconds...")
        end = time.monotonic() + seconds
        for reading in teensy.readings("ALL"):
            if reading and reading[0] in counts:
                counts[reading[0]] += 1
            if time.monotonic() >= end:
                break
        status = teensy.status
    ui.heading("CHECK SENSORS")
    passed = True
    for name, model in sensors:
        good = status[name] == "OK" and counts[name] > 0
        passed = passed and good
        ui.row(f"  {name:<12} {model:<12} {'OK' if good else 'FAILED':<8} {counts[name] / seconds:5.0f} readings/s")
    ui.border()
    print("  All sensors passed." if passed else "  Fix the failed sensors before calibrating.")
    return passed

# Bat 12/29/2026 - Shows 1 sensor changing live until Enter is pressed
def live_readings(year, board, sensors):
    names = [name for name, model in sensors]
    choice = choose(f"ACS{year} > {board} > Live Readings", names)
    if choice is None:
        return
    is_imu = names[choice] in boards.sensors_of_kind(sensors, "imu")
    print("  acceleration x y z (m/s^2)    turn x y z (rad/s)" if is_imu else "  pressure (Pa)    temperature (C)")
    print("  Press Enter to stop.")
    next_print = 0
    with connection.Board(year, board, sensors) as teensy:
        for reading in teensy.readings(names[choice]):
            if msvcrt.kbhit() and msvcrt.getwch() == "\r":
                break
            if reading is None or time.monotonic() < next_print:
                continue
            next_print = time.monotonic() + 0.1     # Bat 12/29/2026 - 10 times a second is easy to read
            numbers = reading[2]
            if is_imu:
                text = "".join(f"{n:9.2f}" for n in numbers[:3]) + "  " + "".join(f"{n:9.3f}" for n in numbers[3:])
            else:
                text = f"{numbers[0]:12.1f} {numbers[1]:12.1f}"
            print("\r  " + text, end="   ", flush=True)
    print()


# Bat 12/29/2026 - Here is all that can be done with 1 board
def board_menu(year, board):
    sensors = boards.load_sensors(year, board)
    title = f"ACS{year} > {board}"
    options = ["Check Sensors", "Calibrate IMUs", "Calibrate Barometers", "Board-to-Rocket Direction",
               "Verify Calibration", "Review and Save", "Live Readings"]
    while True:
        choice = choose(title, options)
        if choice is None:
            return
        picked = options[choice]
        if picked == "Calibrate IMUs":
            imu_menu(year, board, sensors)
        elif picked == "Calibrate Barometers":
            # Bat 12/29/2026 - The barometers are calibrated together because they are compared with each other
            steps_menu(f"{title} > Barometers", ["Response Check", "Pressure Offset"])
        elif picked in ("Check Sensors", "Live Readings"):
            try:
                if picked == "Check Sensors":
                    check_sensors(year, board, sensors)
                else:
                    live_readings(year, board, sensors)
            except connection.BoardError as error:
                print(f"  {error}")
        else:
            print(f"  {picked}: not built yet.")


# Bat 12/29/2026 - Asks for a new year and makes its folder
def ask_new_year():
    try:
        boards.add_year(input("  New year, such as 2029 > ").strip())
    except ValueError as error:
        print(f"  {error}")

# Bat 12/29/2026 - Asks for the sensors 1 at a time with sensor 0 going first
def ask_sensors():
    print("  Known models: " + ", ".join(boards.models))
    print("  Add them in order, sensor 0 first. Press Enter on an empty line to finish.")
    sensors = []
    while True:
        name = input("  Sensor name, such as ST_1 > ").strip()
        if not name:
            return sensors
        # Bat 12/29/2026 - The Teensy has room for 19 letters, and ALL is one of its commands
        if not re.fullmatch(r"[A-Za-z0-9_]{1,19}", name) or name == "ALL" or name in dict(sensors):
            print("  Use a new name with up to 19 letters, numbers or _.")
            continue
        model = input("  Model > ").strip().upper()
        if model not in boards.models:
            print("  Unknown model. Add it to the models list in boards.py first.")
            continue
        sensors.append((name, model))

# Bat 12/29/2026 - Asks for a new board and saves it
def ask_new_board(year):
    board = input("  Board name, such as fullscale > ").strip().lower()
    if not re.fullmatch(r"[a-z0-9_]+", board):
        print("  Use only letters, numbers and _.")
        return
    if (boards.root / year / board).exists():
        print(f"  {board} already exists.")
        return
    sensors = ask_sensors()
    if not boards.sensors_of_kind(sensors, "imu") or not boards.sensors_of_kind(sensors, "barometer"):
        print("  Not saved: a board needs at least 1 IMU and 1 barometer.")
        return
    boards.add_board(year, board, sensors)
    print("  Saved. Now add this to platformio.ini:")
    print()
    print(f"[env:{board}_{year}_calibration]")
    print("extends = env:teensy41")
    print("build_flags =")
    print(" ${env:teensy41.build_flags}")
    print(f" -Iconfig/calibration/{year}/{board}")
    print("build_src_filter = ${calibration.build_src_filter}")

# Bat 12/29/2026 - Shows the boards of 1 year
def year_menu(year):
    while True:
        names = boards.list_boards(year)
        choice = choose(f"ACS{year}", names, extra="Add a new board")
        if choice is None:
            return
        if choice == "add":
            ask_new_board(year)
        else:
            board_menu(year, names[choice])

# Bat 12/29/2026 - Shows the years. This is the first menu
def main():
    ui.setup()
    while True:
        years = boards.list_years()
        choice = choose("CALIBRATION", [f"ACS{year}" for year in years], extra="Add a year")
        if choice is None:
            return
        if choice == "add":
            ask_new_year()
        else:
            year_menu(years[choice])


if __name__ == "__main__":
    try:
        main()
    except (KeyboardInterrupt, EOFError):
        print("\n  Calibration closed.")