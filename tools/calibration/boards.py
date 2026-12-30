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