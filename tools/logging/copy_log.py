# Copies a log from the SD card inside the Teensy to the laptop. Nothing on the card is changed.
# First upload the card program:  pio run -e breadboard_send_card -t upload
#   python copy_log.py                            lists the files on the card
#   python copy_log.py LOG0003.BIN --out FOLDER   copies one log
# It needs pyserial. PlatformIO's own Python already has it: .platformio/penv/Scripts/python.exe in your user folder
# A log that was not stopped is 1.5 GB, so the copy ends where its own rows end. --all copies everything.
import argparse
import binascii
import struct
import sys
import time
import zlib
from pathlib import Path

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    sys.exit("ERROR: pyserial is missing. Run this with the python.exe in .platformio/penv/Scripts")

headerBytes = 4096
partBytes = 1024 * 1024
tries = 3
teensyUsbId = 0x16C0
marker = struct.pack("<H", 0xAC5A)


def open_teensy():
    ports = [port.device for port in list_ports.comports() if port.vid == teensyUsbId]
    if len(ports) != 1:
        sys.exit(f"ERROR: expected one Teensy, found {len(ports)}.")
    try:
        usb = serial.Serial(ports[0], 115200, timeout=3, write_timeout=3)
    except serial.SerialException:
        sys.exit(f"ERROR: {ports[0]} is in use. Close the serial monitor and try again.")
    time.sleep(0.3)
    usb.reset_input_buffer()
    return usb


def list_files(usb):
    usb.write(b"L\n")
    files = {}
    while True:
        line = usb.readline().decode("ascii", "replace").strip()
        if line == "END":
            return files
        name, _, size = line.rpartition(" ")
        if line.startswith("ERROR"):
            sys.exit(line)
        if not name or not size.isdigit():
            sys.exit("ERROR: no clear answer. Is the card program (breadboard_send_card) on the Teensy?")
        files[name] = int(size)


def read_part(usb, name, start, size):
    for _ in range(tries):
        usb.write(f"R {name} {start} {size}\n".encode("ascii"))
        if usb.readline().strip() == b"OK":
            data, crc = usb.read(size), usb.read(4)
            if len(data) == size and len(crc) == 4 and zlib.crc32(data) == struct.unpack("<I", crc)[0]:
                return data
        time.sleep(0.5)
        usb.reset_input_buffer()
    sys.exit(f"ERROR: could not read {name} at byte {start}.")


# True if this part has at least one good row of this recording
def has_row(data, recording_id):
    at = data.find(marker)
    while at >= 0:
        if at + 8 <= len(data):
            size, saved = struct.unpack_from("<HH", data, at + 4)
            row = data[at:at + size]
            if size >= 8 and len(row) == size:
                if binascii.crc_hqx(row[:6] + b"\0\0" + row[8:], recording_id) == saved:
                    return True
        at = data.find(marker, at + 1)
    return False


def copy(usb, name, size, path, everything):
    unfinished = path.with_name(path.name + ".unfinished")
    done, recording_id = 0, None
    try:
        with open(unfinished, "wb") as file:
            while done < size:
                data = read_part(usb, name, done, min(partBytes, size - done))
                if done == 0 and data[:8] == b"ZENITHLG" and len(data) >= headerBytes:
                    recording_id = struct.unpack_from("<H", data, headerBytes - 4)[0]
                file.write(data)
                done += len(data)
                print(f"\r{done / 1e6:.0f} MB", end="", flush=True)
                if recording_id is not None and not everything and not has_row(data, recording_id):
                    break
        unfinished.replace(path)
    finally:
        unfinished.unlink(missing_ok=True)
    print(f"\nSaved {path}")


def main():
    parser = argparse.ArgumentParser(description="Copies a log from the SD card inside the Teensy")
    parser.add_argument("name", nargs="?", help="for example LOG0003.BIN. Leave it out to list the files")
    parser.add_argument("--out", default=".", help="folder to save in")
    parser.add_argument("--all", action="store_true", help="copy the whole file, also the empty end")
    choices = parser.parse_args()

    with open_teensy() as usb:
        files = list_files(usb)
        if choices.name is None:
            for name, size in files.items():
                print(f"{name:<16}{size / 1e6:10.1f} MB")
            return
        if choices.name not in files:
            sys.exit(f"ERROR: {choices.name} is not on the card.")
        path = Path(choices.out) / choices.name
        if path.exists():
            sys.exit(f"ERROR: {path} already exists. Move it or choose another --out.")
        path.parent.mkdir(parents=True, exist_ok=True)
        copy(usb, choices.name, files[choices.name], path, choices.all)


if __name__ == "__main__":
    main()
