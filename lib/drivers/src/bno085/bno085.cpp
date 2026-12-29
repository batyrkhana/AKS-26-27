#include "bno085/bno085.h"


// Bat 12/26/2026 - BNO085 has units of m/s^2 and radians per second, convert to g and degrees per second

constexpr float metersPerSecond2InOneG  = 9.80665f;
constexpr float degreesInOneRadian      = 57.29578f;

constexpr uint32_t bnoBusSpeedHz        = 1000000;      // Bat 12/26/2026 - This is at 1MHz and max for this chip is 3MHz
constexpr uint16_t timeMsBetweenReports = 10;           // Bat 12/26/2026 - new data is set every 10ms at 100Hz
constexpr uint8_t noWakePin             = 255;          // Bat 12/26/2026 - P0 connected to 3v

// Bat 12/26/2026 - Store bus and pins
Bno085::Bno085(SpiBus bus, uint8_t selectPin, uint8_t interruptPin, uint8_t resetPin)
    : bus(bus), selectPin(selectPin), interruptPin(interruptPin), resetPin(resetPin) {}

bool Bno085::start() {
    // Bat 12/26/2026 - Select the correct bus
    SPIClass& spi = (bus ==SpiBus::bus0) ? SPI : SPI1;

    // Bat 12/26/2026 - Start each time with nothing stored
    latest = {};
    haveAccel = false;
    haveTurn = false;

    // Bat 12/26/2026 - Step 1 Restart chip
    bool answered = false; 
    for (int attempt = 0; attempt < 3 && !answered; attempt++){
        answered = chip.beginSPI(selectPin, noWakePin, interruptPin, resetPin, bnoBusSpeedHz, spi);
        digitalWrite(selectPin, HIGH); 
    }
    if (!answered) return false;    // Bat 12/26/2026 - Give up on the sensor if no answer

    // Bat 12/26/2026 - Step 2 Request acceleration + turn rate
    for (int attempt = 0; attempt < 5 && !(haveAccel && haveTurn); attempt++) { 
        if (!haveAccel) chip.enableAccelerometer(timeMsBetweenReports);
        if (!haveTurn)  chip.enableGyro(timeMsBetweenReports);

        // Bat 12/26/2026 - set timeframe to listen
        const uint32_t timeStartedMs = millis();
        while (millis() - timeStartedMs < 100) update();
    }
    return haveAccel && haveTurn;
}

void Bno085::update() { 
    // Bat 12/26/2026 - LOW Interrupt while awaiting data
    for (int count = 0; count < 10 && digitalRead(interruptPin) == LOW; count++) {
        // Bat 12/26/2026 - Read message
        const uint16_t report = chip.getReadings();
        digitalWrite(selectPin, HIGH); 

        if (report == SENSOR_REPORTID_ACCELEROMETER) {
            // Bat 12/26/2026 - Acceleration conversion from m/s^2 to g
            latest.accelX = chip.getAccelX() / metersPerSecond2InOneG;
            latest.accelY = chip.getAccelY() / metersPerSecond2InOneG;
            latest.accelZ = chip.getAccelZ() / metersPerSecond2InOneG;
            haveAccel = true;
            newAccel = true;
        }
        else if (report == SENSOR_REPORTID_GYROSCOPE) {
            // Bat 12/26/2026 - Turn rate conversion from rad per sec to deg per sec
            latest.turnX = chip.getGyroX() * degreesInOneRadian;
            latest.turnY = chip.getGyroY() * degreesInOneRadian;
            latest.turnZ = chip.getGyroZ() * degreesInOneRadian;
            haveTurn = true;
            newTurn = true;
        }
    }
}

ImuReading Bno085::read() {
    update();       // Bat 12/28/2026 - Collect waiting messages

    // Bat 12/28/2026 - Check if acceleration adn turn rate arrived then set to new
    latest.isNew = newAccel && newTurn;
    if (latest.isNew) {
        newAccel = false;
        newTurn = false;
    }
    latest.worked = haveAccel && haveTurn;
    return latest;
};