// Sends files from the Teensy's SD card to the laptop over USB, so the card can stay in the board.
// It only reads: nothing on the card is changed. Used by tools/logging/copy_log.py
//   L                  lists the files
//   R name start size  sends that part of a file, then a CRC32 checksum
#include <Arduino.h>
#include <SdFat.h>
#include <stdio.h>
#include <string.h>

static SdFs sd;
static bool cardWorks = false;
alignas(4) static uint8_t piece[16384];

static uint32_t addToCrc(uint32_t crc, const uint8_t* data, size_t bytes) {
  crc = ~crc;
  for (size_t i = 0; i < bytes; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0);
  }
  return ~crc;
}

static void listFiles() {
  FsFile folder = sd.open("/", O_RDONLY);
  FsFile file;
  char name[64];
  while (file.openNext(&folder, O_RDONLY)) {
    file.getName(name, sizeof(name));
    if (!file.isDir()) Serial.printf("%s %llu\n", name, (unsigned long long)file.fileSize());
    file.close();
  }
  Serial.println("END");
}

static void sendPart(const char* name, unsigned long start, unsigned long size) {
  FsFile file = sd.open(name, O_RDONLY);
  if (!file || !file.seekSet(start)) {
    Serial.println("ERROR cannot open that part");
    return;
  }

  Serial.println("OK");
  uint32_t crc = 0;
  bool readWorked = true;
  while (size > 0) {
    const size_t bytes = size < sizeof(piece) ? size : sizeof(piece);
    if (file.read(piece, bytes) != (int)bytes) readWorked = false;
    crc = addToCrc(crc, piece, bytes);
    Serial.write(piece, bytes);
    size -= bytes;
  }
  if (!readWorked) crc = ~crc;      // A wrong checksum tells the laptop to ask again
  Serial.write(reinterpret_cast<const uint8_t*>(&crc), sizeof(crc));
  Serial.send_now();
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(500);
  cardWorks = sd.begin(SdioConfig(FIFO_SDIO));
}

void loop() {
  if (!Serial.available()) return;
  char line[80] = "";
  const size_t length = Serial.readBytesUntil('\n', line, sizeof(line) - 1);
  line[length] = '\0';

  char name[40];
  unsigned long start, size;
  if (!cardWorks) Serial.println("ERROR the Teensy cannot read the SD card");
  else if (strcmp(line, "L") == 0) listFiles();
  else if (sscanf(line, "R %39s %lu %lu", name, &start, &size) == 3) sendPart(name, start, size);
  else Serial.println("ERROR unknown command");
}
