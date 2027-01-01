# Checks a LOG file made by bench/bench_card_writer.cpp.
# Use: python tools/logging/check_card_writer.py D:/LOG0001.BIN
import sys

HEADER_BYTES = 4096
BLOCK_BYTES = 512


def expected_block(number):
    """The same pattern as fillBlock() on the Teensy"""
    return number.to_bytes(4, "little") + bytes((number + i) % 256 for i in range(4, BLOCK_BYTES))


def check(path):
    with open(path, "rb") as file:
        header = file.read(HEADER_BYTES)
        if len(header) != HEADER_BYTES or not header.startswith(b"ZENITHLG"):
            return "FAIL: this does not start with a log header"

        number = 0
        while True:
            block = file.read(BLOCK_BYTES)
            if not block:
                break
            if block != expected_block(number):
                return (f"FAIL: block {number} is wrong. {number} good blocks came before it.\n"
                        "This is normal only if the card was pulled out or the file was never closed.")
            number += 1
    if number == 0:
        return "FAIL: the file has no blocks"
    return f"PASS: {number} blocks, all correct, {HEADER_BYTES + number * BLOCK_BYTES} bytes"


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("Use: python check_card_writer.py LOG0001.BIN")
    result = check(sys.argv[1])
    print(result)
    sys.exit(0 if result.startswith("PASS") else 1)
