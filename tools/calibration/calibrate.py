# Bat 12/29/2026 - Here is the starting point for calibration menus Path: year -> board -> what to calibrate -> sensor
import re
import boards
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

# Bat 12/29/2026 - Pick 1 IMU, then pick what to do with it
def imu_menu(title, imus):
    while True:
        choice = choose(title, imus)
        if choice is None:
            return
        steps_menu(f"{title} > {imus[choice]}", ["Gyro Bias", "Six-Position Test", "Gyro Direction"])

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
            imu_menu(f"{title} > IMUs", boards.sensors_of_kind(sensors, "imu"))
        elif picked == "Calibrate Barometers":
            # Bat 12/29/2026 - The barometers are calibrated together because they are compared with each other
            steps_menu(f"{title} > Barometers", ["Response Check", "Pressure Offset"])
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