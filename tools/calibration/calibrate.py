# Bat 12/29/2026 - Here is the starting point for calibration menus Path: year -> board -> what to calibrate -> sensor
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


def year_menu(year):
    while True:
        names = boards.list_boards(year)
        choice = choose(f"ACS{year}", names)
        if choice is None:
            return
        board_menu(year, names[choice])

def main():
    ui.setup()
    while True:
        years = boards.list_years()
        choice = choose("CALIBRATION", [f"ACS{year}" for year in years])
        if choice is None:
            return
        year_menu(years[choice])

if __name__ == "__main__":
    try:
        main()
    except (KeyboardInterrupt, EOFError):
        print("\n  Calibration closed.")