# Bat 12/29/2026 - The following is the communication layer to the Teensy when conecting over usb, the teensy is running the calibration program (bench_calibration.cpp)
# Bat 12/29/2026 - If you are feeling inquisitive here are some cool things to take back to your ACMS or computing class :P
# Bat 12/29/2026 - Magic methods are something like __init__ or __enter__ and basiclaly what happens is the following
# Bat 12/29/2026 - writing Board() calls __init__ and opens the USB port to check if the board is correct
# Bat 12/29/2026 - at a with block, the __enter__ magic method is called returning self which is the Teensy! OOOOOHHHHH


import time
import serial
from serial.tools import list_ports

teensyMaker = 0x16C0    # Bat 12/29/2026 - This is the number displayed by each teensy over usb

# Bat 12/29/2026 - The following is a board error check for a user to fix

class BoardError(Exception):
    pass

def find_port():
    ports = [p.device for p in list_ports.comports() if p.vid == teensyMaker]
    if not ports:
        raise BoardError("No Teensy found. Plug in the USB cable.")
    if len(ports) > 1:
        raise BoardError("More than 1 Teensy found. Unplug the others.")
    return ports[0]

# Listens to the FLIGHT program, which prints CALIBRATION,<board>,<id> once a second. Gives (board, id)
def running_calibration(seconds=4):
    port = find_port()
    try:
        with serial.Serial(port, 115200, timeout=1) as usb:
            end = time.monotonic() + seconds
            while time.monotonic() < end:
                parts = usb.readline().decode("ascii", errors="replace").strip().split(",")
                if parts[0] == "CALIBRATION" and len(parts) == 3:
                    return parts[1], parts[2]
    except serial.SerialException:
        raise BoardError(f"{port} is busy or was unplugged. Close the serial monitor and try again.") from None
    raise BoardError("No calibration line arrived. Upload the flight program first.")

class Board:
    # Bat 12/29/2026 - Opens the USB port and makes sure that this is the board picked in the menu
    def __init__(self, year, board, sensors):
        port = find_port()
        try:
            self.usb = serial.Serial(port, 115200, timeout=0.2, write_timeout=1)
        except serial.SerialException:
            raise BoardError(f"{port} is busy. Close the serial monitor and try again.") from None
        self.waiting = b""      # Bat 12/29/2026 - Letters that arrived but are not a full line yet
        try:
            self.say_hello()
            if self.name != f"{year}/{board}":
                raise BoardError(f"Wrong board: the menu says {year}/{board}, but the Teensy says {self.name}.")
            if sorted(self.status) != sorted(name for name, model in sensors):
                raise BoardError("The sensor names do not match. Upload the calibration program again.")
        except BaseException:
            self.close()
            raise

    # Bat 12/29/2026 - These 2 let you write: with Board(...) as teensy. The port then always gets closed
    def __enter__(self):
        return self

    def __exit__(self, *error):
        self.close()

    def close(self):
        try:
            self.send("STOP")
        except BoardError:
            pass
        self.usb.close()

    def send(self, command):
        try:
            self.usb.write((command + "\n").encode("ascii"))
        except serial.SerialException:
            raise BoardError("Lost the Teensy. Check the USB cable.") from None

    # Bat 12/29/2026 - Returns 1 line split at the commas. It is an empty list if there is no full line yet
    # Bat 12/29/2026 - It takes everything that is waiting at once, because 1 letter at a time is too slow for 6 sensors
    def read_line(self):
        if b"\n" not in self.waiting:
            try:
                self.waiting += self.usb.read(self.usb.in_waiting or 1)
            except serial.SerialException:
                raise BoardError("Lost the Teensy. Check the USB cable.") from None
            if b"\n" not in self.waiting:
                return []
        line, self.waiting = self.waiting.split(b"\n", 1)
        return line.decode("ascii", errors="replace").strip().split(",")

    # Bat 12/29/2026 - Asks which board this is and which sensors work
    def say_hello(self):
        self.name = None
        self.status = {}
        self.send("\nSTOP")
        self.send("HELLO")
        end = time.monotonic() + 3
        while time.monotonic() < end:
            parts = self.read_line()
            if parts[:1] == ["BOARD"] and len(parts) == 2:
                self.name = parts[1]
            elif parts[:1] == ["SENSOR"] and len(parts) == 4:
                self.status[parts[1]] = parts[3]
            elif parts == ["READY"] and self.name:
                return
        raise BoardError("The Teensy did not answer. Upload the calibration program first.")

    # Bat 12/29/2026 - Gives new readings one by one as (name, time in us, [numbers]). It gives None if nothing arrived
    def readings(self, name):
        self.send(f"START,{name}")
        try:
            while True:
                parts = self.read_line()
                if (parts[:1] == ["IMU"] and len(parts) == 9) or (parts[:1] == ["BARO"] and len(parts) == 5):
                    try:
                        yield parts[1], int(parts[2]), [float(number) for number in parts[3:]]
                    except ValueError:
                        pass            # Bat 12/29/2026 - Skip a damaged line
                elif not parts:
                    yield None
        finally:
            self.send("STOP")