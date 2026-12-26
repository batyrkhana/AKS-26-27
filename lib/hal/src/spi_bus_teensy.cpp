#ifdef ARDUINO
#include <Arduino.h>
#include <SPI.h>
#include "settings.h"
#include "spi_bus.h"

// Bat 12/26/2026 - Set the frequency to 1 MHz
static const SPISettings busSettings(1000000, MSBFIRST, SPI_MODE3);

void startSpiBuses() {
  SPI.setMOSI(spi0DataOutPin);
  SPI.setMISO(spi0DataInPin);
  SPI.setSCK(spi0ClockPin);
  SPI.begin();

  SPI1.setMOSI(spi1DataOutPin);
  SPI1.setMISO(spi1DataInPin);
  SPI1.setSCK(spi1ClockPin);
  SPI1.begin();
}

uint8_t readRegister(SpiBus bus, uint8_t selectPin, uint8_t registerAddress) {
  SPIClass& spi = (bus == SpiBus::bus0) ? SPI : SPI1;

  spi.beginTransaction(busSettings);
  digitalWrite(selectPin, LOW);             // start talk
  spi.transfer(registerAddress | 0x80);     // 0x80 is "read"
  const uint8_t answer = spi.transfer(0);   // obtain the reply
  digitalWrite(selectPin, HIGH);            // stop talking
  spi.endTransaction();

  return answer;
}
#endif