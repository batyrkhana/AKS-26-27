// Shows the Teensy's SD card on the laptop over USB, so the card can stay in the board
#include <Arduino.h>
#include <SD.h>
#include <MTP_Teensy.h>

void setup() {
  MTP.begin();
  if (SD.begin(BUILTIN_SDCARD)) MTP.addFilesystem(SD, "SD Card");
}

void loop() { MTP.loop(); }