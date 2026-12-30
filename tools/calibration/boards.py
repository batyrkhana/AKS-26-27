# Bat 12/29/2026 - Finds and reads the calibration folders: config/calibration/<year>/<board>/board_names.h
from pathlib import Path
import re

root = Path(__file__).resolve().parents[2] / "config" / "calibration"

# Bat 12/29/2026 - The menus are built from the folder names, so a new folder is a new menu option
def list_years():
    return sorted(p.name for p in root.iterdir() if p.is_dir() and re.fullmatch(r"\d{4}", p.name))

def list_boards(year):
    return sorted(p.name for p in (root / year).iterdir() if (p / "board_names.h").is_file())

# Bat 12/29/2026 - Here is a catalogue of every sensor model available for the tool
models = {
    "LSM6DSV80X": "imu",
    "BNO085":     "imu",
    "BMP390":     "barometer",
    "BMP581":     "barometer",
}

# Bat 12/29/2026 - Reads the same file the Teensy uses, so the names only exist in 1 place
def load_sensors(year, board):
    text = (root / year / board / "board_names.h").read_text(encoding="utf-8")
    text = re.sub(r"//.*", "", text)    # Bat 12/29/2026 - Ignore the comments
    return re.findall(r'\{\s*"([^"]+)"\s*,\s*"([^"]+)"\s*\}', text)

# Bat 12/29/2026 - Gives only the names of the IMUs or only the names of the barometers
def sensors_of_kind(sensors, kind):
    return [name for name, model in sensors if models.get(model) == kind]



# Bat 12/29/2026 - Makes the folder for a new year
def add_year(year):
    if not re.fullmatch(r"20\d\d", year):
        raise ValueError("Type a year such as 2029.")
    if (root / year).exists():
        raise ValueError(f"{year} already exists.")
    (root / year).mkdir()

# Bat 12/29/2026 - Makes the folder for a new board and writes its board_names.h
def add_board(year, board, sensors):
    lines = ["#pragma once", '#include "sensor_name.h"', "",
             "// Made by the calibration menu. ORDER MATTERS: 1st name = sensor 0, 2nd = sensor 1, 3rd = sensor 2",
             f'constexpr char boardName[] = "{year}/{board}";']
    for kind, list_name in (("imu", "imuNames"), ("barometer", "barometerNames")):
        lines.append(f"constexpr SensorName {list_name}[] = {{")
        lines += [f'    {{"{name}", "{model}"}},' for name, model in sensors if models[model] == kind]
        lines.append("};")
    folder = root / year / board
    folder.mkdir()
    (folder / "board_names.h").write_text("\n".join(lines) + "\n", encoding="utf-8")



