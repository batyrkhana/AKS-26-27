# Bat 12/29/2026 - Here is the starting point for calibration menus Path: year -> board -> what to calibrate -> sensor
import copy
import save
import msvcrt
import re
import time
import boards
import connection
import recording
import terminal_ui as ui
import itertools
import imu_math
import barometer_math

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

# Bat 12/30/2026 - Takes 1 sensor out of the six recordings: {"+X": its readings, "-X": ...}
def by_arrow(recordings, name):
    return {arrow: recorded[name] for arrow, recorded in recordings.items()}

# Bat 12/30/2026 - Shows an axis map as words, such as X=+Y: the board's X is the sensor's Y
def value_text(value_name, value):
    if value_name == "pressureOffset":
        return f"{value:10.1f} Pa"
    if value_name not in ("axisMap", "boardToRocket"):
        return "".join(f"{n:10.5f}" for n in value)
    parts = []
    for letter, row in zip("XYZ", value):
        axis = next(i for i in range(3) if row[i])
        parts.append(f"{letter}={'+' if row[axis] > 0 else '-'}{'XYZ'[axis]}")
    return "   " + "  ".join(parts)

maxAlignment = 2    # Bat 12/30/2026 - # degrees between 2 IMUs

# Bat 12/30/2026 - Shows the angle between each pair of IMUs given now that they share the board's axes
def show_alignment(recordings, results):
    for a, b in itertools.combinations(results, 2):
        angle = imu_math.alignment(by_arrow(recordings, a), results[a], by_arrow(recordings, b), results[b])
        ui.row(f"  {a} and {b}: {angle:.1f} deg apart {'OK' if angle <= maxAlignment else 'WARNING: crooked'}")

# Bat 12/30/2026 - Turns the recordings of 1 step into values for every IMU: {sensor: {value name: value}}
# Bat 12/30/2026 - If an imu fails, its failure reason is displayed and it is not used
def calculate(step, recordings, imus):
    results = {}
    ui.heading(f"{step.upper()} | RESULTS")
    for name in imus:
        try:
            if step == "Gyro Bias":
                results[name] = imu_math.gyro_bias(recordings["still"][name])
            else:
                results[name] = imu_math.six_positions(by_arrow(recordings, name))
        except imu_math.RecordingError as error:
            ui.row(f"  {name:<12} FAILED: {error}")
            continue
        for value_name, value in results[name].items():
            ui.row(f"  {name:<12} {value_name:<11}{value_text(value_name, value)}")
    if step == "Six-Position Test":
        show_alignment(recordings, results)
    ui.border()
    return results

# Bat 12/31/2026 - All of the values for 1 sensor (the ones already saved and awaiting)
def values_now(year, board, sensors, waiting, name):
    saved = save.load(year, board, sensors)["sensors"].get(name, {})
    return {**saved, **waiting.get(name, {})}

# Bat 12/31/2026 - This part asks what to keep (IMPORTANT: All of the IMUs were recorded together and thus all of them can be kept)
def keep_results(results, picked, waiting):
    if not results:
        print("  Nothing passed, so there is nothing to keep.")
        return
    while True:
        answer = input(f"  [Enter] Keep all that passed   [1] Only {picked}   [d] Drop > ").strip().lower()
        if answer == "d":
            return
        if answer == "1" and picked not in results:
            print(f"  {picked} did not pass.")
        elif answer in ("", "1"):
            for name in results if answer == "" else [picked]:
                waiting.setdefault(name, {}).update(results[name])
            print("  Kept. Next: Verify Calibration, then Review and Save.")
            return

# Bat 12/31/2026 - Calibration values are tested against new recordings 
# Bat 12/31/2026 - This is basically what happens: put the board in 4 positions and leave it still, for each one, the code corrects the new readings
# Bat 12/31/2026 - correction happens like this: 1. is the gyro reading about 0? 2. is acceleration adding up to about 9.81?
def verify_calibration(year, board, sensors, waiting, verified):
    values = {name: values_now(year, board, sensors, waiting, name) for name, model in sensors}
    imus = {name: v for name, v in values.items() if "gyroBias" in v and "accelBias" in v}
    barometers = {name: v for name, v in values.items() if "pressureOffset" in v}
    if not imus and not barometers:
        print("  Nothing to verify yet. An IMU needs both Gyro Bias and the Six-Position Test.")
        return
    positions = ["flat on the table", "tilted about 30 deg, leaning on something", "tilted another way", "flat again"]
    passed = {name: True for name in [*imus, *barometers]}    
    with connection.Board(year, board, sensors) as teensy:
        for number, position in enumerate(positions, start=1):
            print(f"\n  STEP {number} of {len(positions)}: put the board {position} and let go.")
            if input("  Press Enter to start, or b to stop > ").strip().lower() == "b":
                return
            recorded = recording.record(teensy, list(passed), 5)
            ui.heading(f"VERIFY | {position}")
            for name, v in imus.items():
                try:
                    turn, gravity, good = imu_math.verify(recorded[name], v)
                    text = f"turn {turn:.3f} deg/s   gravity off by {gravity:.4f} g"
                except imu_math.RecordingError as error:
                    good, text = False, str(error)
                passed[name] = passed[name] and good
                ui.row(f"  {name:<12} {text}   {'OK' if good else 'FAILED'}")
            try:
                results = barometer_math.verify(recorded, barometers) if barometers else {}
            except barometer_math.PressureError as error:
                results = {name: (0.0, False) for name in barometers}
                ui.row(f"  Barometers: {error}")
            for name, (left, good) in results.items():
                passed[name] = passed[name] and good
                ui.row(f"  {name:<12} {left:+.1f} Pa from the middle one   {'OK' if good else 'FAILED'}")
            ui.border()
    for name, good in passed.items():
        verified.pop(name, None)
        if good and name in waiting:
            verified[name] = copy.deepcopy(waiting[name])
    failed = [name for name, good in passed.items() if not good]
    print("  Failed: " + ", ".join(failed) if failed else "  Everything passed.")

# Reads which calibration the flight program is running, and compares it with the saved files
def compare_with_teensy(year, board, sensors):
    if not save.files_agree(year, board, sensors):
        print("  The 2 saved files are different from each other. Calibrate and save again, or get them from Git.")
        return
    saved = (f"{year}/{board}", save.calibration_id(save.load(year, board, sensors)))
    running = connection.running_calibration()
    print(f"  Saved:   {saved[0]}  {saved[1]}")
    print(f"  Running: {running[0]}  {running[1]}")
    print("  MATCH" if running == saved else "  NOT THE SAME. Upload the flight program for this board again.")

# Bat 12/31/2026 - Shows the old and the new values, and then writes them after a yes
def review_and_save(year, board, sensors, all_waiting, verified):
    waiting = {name: v for name, v in all_waiting.items() if name == "boardToRocket" or verified.get(name) == v}
    skipped = [name for name in all_waiting if name not in waiting]
    if skipped:
        print("  Not verified yet, so not saved: " + ", ".join(skipped))
    if not waiting:
        print("  Nothing to save.")
        return
    old = save.load(year, board, sensors)
    ui.heading("REVIEW AND SAVE")
    for name, values in waiting.items():
        saved = old["sensors"].get(name, {})
        if name == "boardToRocket":     # belongs to the whole board, not to 1 sensor
            name, values, saved = "Board", {name: values}, old
        for value_name, value in values.items():
            before = saved.get(value_name)
            ui.row(f"  {name} {value_name}")
            ui.row(f"      old {value_text(value_name, before) if before is not None else '   not calibrated'}")
            ui.row(f"      new {value_text(value_name, value)}")
    ui.border()
    if input("  Type yes to save > ").strip().lower() != "yes":
        print("  Not saved. The new values are still waiting.")
        return
    save.save(year, board, sensors, save.merge(old, waiting, time.strftime("%Y-%m-%d")))
    for name in waiting:
        del all_waiting[name]
    print("  Saved. Upload the flight program, then use Compare with Teensy.")

# Bat 12/31/2026 - Asks for a number such as a height
def ask_number(question, default):
    while True:
        answer = input(question).strip()
        if not answer:
            return default
        try:
            number = float(answer)
            if number > 0:
                return number
        except ValueError:
            pass
        print("  Type a number above 0.")

# Bat 12/31/2026 - Determination function for a failed barometer if it fails the stair test
def pressure_response(year, board, sensors):
    names = boards.sensors_of_kind(sensors, "barometer")
    height = ask_number("  How many meters up are the stairs? [Enter] for 3 > ", 3.0)
    with connection.Board(year, board, sensors) as teensy:
        input("  Stand at the BOTTOM and hold the board still. Press Enter > ")
        bottom = recording.record(teensy, names, 10)
        input("  Now climb, and hold the board still at the TOP. Press Enter > ")
        top = recording.record(teensy, names, 10)
    results, expected = barometer_math.response_check(bottom, top, height)
    ui.heading("RESPONSE CHECK", f"Expected drop: about {expected:.0f} Pa")
    for name, (drop, passed) in results.items():
        ui.row(f"  {name:<12} dropped {drop:6.1f} Pa   {'OK' if passed else 'FAILED: does not follow'}")
    ui.border()
    return [name for name, (drop, passed) in results.items() if passed]

# Bat 12/31/2026 - To measure the pressure offset you hold the barometers 60 s side by side in still air
def pressure_offset(year, board, sensors, names, waiting):
    reference = ask_number("  Trusted pressure in Pa at this exact height? [Enter] if you have none > ", None)
    input("  Put the board down in still air. Press Enter > ")
    with connection.Board(year, board, sensors) as teensy:
        recorded = recording.record(teensy, names, 60)
    results = barometer_math.pressure_offsets(recorded, reference)
    ui.heading("PRESSURE OFFSET", None if reference else "RELATIVE ONLY: they now agree with each other")
    for name, values in results.items():
        ui.row(f"  {name:<12} pressureOffset{value_text('pressureOffset', values['pressureOffset'])}")
    ui.border()
    if input("  [Enter] Keep   [d] Drop > ").strip().lower() != "d":
        waiting.update(results)
        print("  Kept. Next: Verify Calibration, then Review and Save.")

def barometer_menu(year, board, sensors, waiting):
    follows = []        # Bat 12/31/2026 - List of barometers that have passed the stair test while the barometer menu has been open
    while True:
        choice = choose(f"ACS{year} > {board} > Barometers", ["Response Check", "Pressure Offset"])
        if choice is None:
            return
        try:
            if choice == 0:
                follows = pressure_response(year, board, sensors)
            elif not follows:
                print("  Do the Response Check first.")
            else:
                pressure_offset(year, board, sensors, follows, waiting)
        except (connection.BoardError, barometer_math.PressureError) as error:
            print(f"\n  {error}")

# Bat 12/31/2026 - Find IMU's that can be tested
def ready_imus(year, board, sensors, waiting):
    values = {name: values_now(year, board, sensors, waiting, name) for name in boards.sensors_of_kind(sensors, "imu")}
    return {name: v for name, v in values.items() if "gyroBias" in v and "axisMap" in v}

# Bat 12/31/2026 - Test the IMU's turning directions
def gyro_direction(year, board, sensors, waiting):
    ready = ready_imus(year, board, sensors, waiting)
    if not ready:
        print("  Do Gyro Bias and the Six-Position Test first.")
        return
    with connection.Board(year, board, sensors) as teensy:
        for axis, letter in enumerate("XYZ"):
            print(f"\n  Point the +{letter} arrow at your eyes. After the countdown starts, turn the board 90 deg")
            print("  counterclockwise within 8 seconds, then hold it still.")
            if input("  Press Enter to start, or b to stop > ").strip().lower() == "b":
                return
            recorded = recording.record(teensy, list(ready), 8, doing="Turn it")
            ui.heading(f"GYRO DIRECTION | +{letter} (degrees turned)")
            for name, values in ready.items():
                try:
                    turned = imu_math.degrees_turned(recorded[name], values)
                    result = "OK" if imu_math.turn_passed(turned, axis) else "FAILED"
                    ui.row(f"  {name:<12}" + "".join(f"{n:8.0f}" for n in turned) + f"   {result}")
                except imu_math.RecordingError as error:
                    ui.row(f"  {name:<12} FAILED: {error}")
            ui.border()

maxNoseAngle = 10       # Bat 12/31/2026 - degrees

# Bat 12/31/2026 - Saves which board arrow points at the nose, after checking it with the nose held up
def rocket_direction(year, board, sensors, waiting):
    ready = ready_imus(year, board, sensors, waiting)
    if not ready:
        print("  Do Gyro Bias and the Six-Position Test first.")
        return
    arrows = ["+X", "-X", "+Y", "-Y", "+Z", "-Z"]
    choice = choose("WHICH BOARD ARROW POINTS AT THE NOSE?", arrows)
    if choice is None:
        return
    rocket_map = imu_math.board_to_rocket(arrows[choice])
    if input("  Hold the rocket with its nose straight up. Press Enter, or b to stop > ").strip().lower() == "b":
        return
    with connection.Board(year, board, sensors) as teensy:
        recorded = recording.record(teensy, list(ready), 5)
    passed = True
    ui.heading("BOARD-TO-ROCKET DIRECTION")
    for name, values in ready.items():
        try:
            angle = imu_math.nose_angle(recorded[name], values, rocket_map)
            good = angle <= maxNoseAngle
            ui.row(f"  {name:<12} nose is {angle:.1f} deg from up   {'OK' if good else 'FAILED'}")
        except imu_math.RecordingError as error:
            good = False
            ui.row(f"  {name:<12} FAILED: {error}")
        passed = passed and good
    ui.border()
    if passed:
        waiting["boardToRocket"] = rocket_map
        print("  Kept. Use Review and Save to save it.")
    else:
        print("  Not kept. Check the arrow you picked and hold the nose straight up.")

# Bat 12/30/2026 - Pick 1 IMU, then pick what to do with it
def imu_menu(year, board, sensors, waiting):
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
            try:
                if steps[step] == "Gyro Direction":
                    gyro_direction(year, board, sensors, waiting)
                    continue
                recordings = recorders[steps[step]](year, board, sensors)
                if recordings is None:
                    print("  Stopped. Nothing was kept.")
                    continue
                keep_results(calculate(steps[step], recordings, imus), imus[choice], waiting)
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
    waiting = {}        # Bat 12/31/2026 - new values that are not saved yet
    verified = {}       # Bat 12/31/2026 - the ones out of those that passed Verify Calibration
    title = f"ACS{year} > {board}"
    options = ["Check Sensors", "Calibrate IMUs", "Calibrate Barometers", "Board-to-Rocket Direction",
               "Verify Calibration", "Review and Save", "Live Readings", "Compare with Teensy"]
    while True:
        choice = choose(title, options)
        if choice is None:
            if waiting and input("  You have unsaved values. Type yes to throw them away > ").strip().lower() != "yes":
                continue
            return
        picked = options[choice]
        if picked == "Calibrate IMUs":
            imu_menu(year, board, sensors, waiting)
        elif picked in ("Board-to-Rocket Direction", "Verify Calibration", "Review and Save", "Compare with Teensy"):
            try:
                if picked == "Board-to-Rocket Direction":
                    rocket_direction(year, board, sensors, waiting)
                elif picked == "Verify Calibration":
                    verify_calibration(year, board, sensors, waiting, verified)
                elif picked == "Compare with Teensy":
                    compare_with_teensy(year, board, sensors)
                else:
                    review_and_save(year, board, sensors, waiting, verified)
            except (connection.BoardError, save.SaveError, OSError) as error:
                print(f"  {error}")
        elif picked == "Calibrate Barometers":
            # Bat 12/29/2026 - The barometers are calibrated together because they are compared with each other
            barometer_menu(year, board, sensors, waiting)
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