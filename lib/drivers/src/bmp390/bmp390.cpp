#ifdef ARDUINO
#include <Arduino.h>
#include "bmp390.h"

// Bat 12/25/2026 - This is the storage locations for the infromation inside the chip
// Bat 12/25/2026 - You can obtain the following from teh Bosch's BMP390 datasheet.
constexpr uint8_t idRegister        =   0x00;
constexpr uint8_t errorRegister     =   0x02;
constexpr uint8_t statusRegister    =   0x03;
constexpr uint8_t dataRegister      =   0x04;
constexpr uint8_t powerRegister     =   0x1B;
constexpr uint8_t averageRegister   =   0x1C;
constexpr uint8_t rateRegister      =   0x1D;
constexpr uint8_t filterRegister    =   0x1F;
constexpr uint8_t factoryRegister   =   0x31;
constexpr uint8_t commandRegister   =   0x7E;

constexpr uint8_t correctId         =   0x60;   // Bat 12/25/2026 - Id for special commands

// Bat 12/25/2026 - Store the information about the bus and pin select 
Bmp390::Bmp390(SpiBus bus, uint8_t selectPin) : bus(bus), selectPin(selectPin) {}

void Bmp390::readBytes(uint8_t firstRegister, uint8_t* data, uint8_t count) {
    // Bat 12/25/2026 - This is to define the amount of information that will be read so having 21 bytes and an extra junk byte
    uint8_t reply[24] = {};

    // Bat 12/25/2026 - Read extra byte
    readRegisters(bus, selectPin, firstRegister, reply, count+1);

    // Bat 12/25/2026 - Copy everything to the reply
    for (uint8_t i = 0; i < count; i++){
        data[i] = reply[i+1];
    }
}

void Bmp390::writeByte(uint8_t registerAddress, uint8_t value){
    // Bat 12/25/2026 - &value means the location where the value is to be stored
    writeRegisters(bus,selectPin,registerAddress, &value, 1);
}

bool Bmp390::start() {
    // Bat 12/25/2026 - Step 1: Check if this is the correct chip
    uint8_t id = 0;
    readBytes(idRegister, &id, 1);
    if (id != correctId){
        return false;
    }

    // Bat 12/25/2026 - Step 2: Restart the chip to ensure settings are up to date
    writeByte(commandRegister, 0xB6);
    delay(10);

    // Bat 12/25/2026 - Step 3: Obtain the correction numbers for the chip
    loadFactoryNumbers();

    // Bat 12/25/2026 - Step 4: Choose the correct settings
    writeByte(averageRegister,  0x03);  // Bat 12/25/2026 - average the 8 pressure samples to reduce noise
    writeByte(rateRegister,     0x02);  // Bat 12/25/2026 - define as 50 measreuemnts / second
    writeByte(filterRegister,   0x04);  // Bat 12/25/2026 - smoothing

    // Bat 12/25/2026 - Step 5: Begin taking measurements after the settings are specified
    writeByte(powerRegister, 0x33);
    delay(100);

    // Bat 12/25/2026 - Step 6: Ensure that the chip accepted all of the reguests
    uint8_t error = 0;
    uint8_t power = 0;
    readBytes(errorRegister, &error, 1);
    readBytes(powerRegister, &power, 1);
    return error == 0 && power == 0x33; 
}

void Bmp390::loadFactoryNumbers() {
    // Bat 12/25/2026 - Storage size for the correciton numbers
    uint8_t n[21] = {};
    readBytes(factoryRegister, n, 21);

    // Bat 12/25/2026 - Code to conver the bytes to real numbers
    // Bat 12/25/2026 - unsigned 16 is two non negative bytes
    // Bat 12/25/2026 - signed 16 is two bytes that CAN be negative
    // Bat 12/25/2026 - signed 8 is one byte that CAN be negative
    auto unsigned16 = [&](int i){ return static_cast<uint16_t>(n[i] | n[i+1] << 8);};
    auto signed16   = [&](int i){ return static_cast<int16_t>(unsigned16(i));};
    auto signed8    = [&](int i){ return static_cast<int8_t>(n[i]);};

    // Bat 12/25/2026 - Rescale each of the numbers using ldexp() 
    // Bat 12/25/2026 - The following numbers can all be obtained from the Bosch datasheet.

    // Bat 12/25/2026 - Rescaled numbers for Temperature
    t1  =   ldexp(unsigned16(0), 8);
    t2  =   ldexp(unsigned16(2), -30);
    t3  =   ldexp(signed8(4), -48);

    // Bat 12/25/2026 - Rescaled numbers for Pressure
    p1  =   ldexp(signed16(5) - 16384, -20);
    p2  =   ldexp(signed16(7) - 16384, -29);
    p3  =   ldexp(signed8(9), -32);
    p4  =   ldexp(signed8(10), -37);
    p5  =   ldexp(unsigned16(11), 3);
    p6  =   ldexp(unsigned16(13), -6);
    p7  =   ldexp(signed8(15), -8);
    p8  =   ldexp(signed8(16), -15);
    p9  =   ldexp(signed16(17), -48);
    p10 =   ldexp(signed8(19), -48);
    p11 =   ldexp(signed8(20), -65);
}

BarometerReading Bmp390::read() {
    BarometerReading reading = {};

    // Bat 12/28/2026 - Ask the barometer if you have a new measurement and stops if no
    // Bat 12/28/2026 - What is happening: the code checks the 5th bit of the status register if its 1 
    uint8_t status = 0;
    readBytes(statusRegister, &status, 1);
    reading.isNew = (status & 0x20) != 0;
    if(!reading.isNew) return reading;

    // Bat 12/25/2026 - Pass in pressure and temperature together
    uint8_t d[6] = {};
    readBytes(dataRegister, d, 6);

    // Bat 12/25/2026 - Form a single number of out bytes
    const double rawPressure    =   d[0] | (d[1] << 8) | (d[2] << 16);
    const double rawTemperature =   d[3] | (d[4] << 8) | (d[5] << 16);

    // Bat 12/25/2026 - Prepare the temperature as a propper value
    const double difference = rawTemperature - t1; 
    const double t = difference * t2 + difference * difference * t3;    // Bat 12/25/2026 - Temperature in celsius

    // Bat 12/25/2026 - Bosch pressure formual
    const double offset = p5 + p6 * t + p7 * t * t + p8 * t * t * t;   // starting value
    const double scale  = p1 + p2 * t + p3 * t * t + p4 * t * t * t;   // raw to pascals
    const double curve  = p9 + p10 * t;                                // small bend

    // Bat 12/25/2026 - Pascal conversion
    const double pressure = offset 
                            + rawPressure * scale
                            + rawPressure * rawPressure * curve
                            + rawPressure * rawPressure * rawPressure * p11;
    
    // Bat 12/25/2026 - Make the returning answer as a type
    reading.pressurePa  = static_cast<float>(pressure);
    reading.temperatureC = static_cast<float>(t);

    // Bat 12/25/2026 - Bount the readings within the rated range for the sensor
    reading.worked = pressure > 30000.0 && pressure < 125000.0 && t > -40.0 && t < 85.0;
    return reading;
}
#endif