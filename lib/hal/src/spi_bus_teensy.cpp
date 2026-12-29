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

void readRegisters(SpiBus bus, 
                    uint8_t selectPin, 
                    uint8_t firstRegister, 
                    uint8_t* data, 
                    uint16_t count) {
    // Bat 12/26/2026 - Pick the correct bus to use.
    SPIClass& spi = (bus == SpiBus::bus0) ? SPI : SPI1;

    spi.beginTransaction(busSettings);      // use the defined speed and mode
    digitalWrite(selectPin, LOW);           // start talking to the sensor
    spi.transfer(firstRegister | 0x80);     // 0x80 is "read"

    // Bat 12/26/2026 - After each byte, move to the next register 
    for(uint16_t i = 0; i < count; i++) {
        data[i] = spi.transfer(0xFF);          // supposed to send a 0 to get a byte in return
    }
    digitalWrite(selectPin, HIGH);          // stop talking to the sensor
    spi.endTransaction();                   // here is where you free the bus to be used by other sensors
}

void writeRegisters(SpiBus bus, 
                    uint8_t selectPin, 
                    uint8_t firstRegister,
                    const uint8_t* data, 
                    uint16_t count) {
    SPIClass& spi = (bus == SpiBus::bus0) ? SPI : SPI1; 

    spi.beginTransaction(busSettings);      // use the defined speed and mode
    digitalWrite(selectPin, LOW);           // start talking to the sensor
    spi.transfer(firstRegister & 0x7F);     // declare intention to write
    for (uint16_t i = 0; i< count; i++) {
        spi.transfer(data[i]);              // send one byte
    }
    digitalWrite(selectPin, HIGH);          // stop talking to the sensor
    spi.endTransaction();                   // free the bus to be used by another sensor
}
#endif