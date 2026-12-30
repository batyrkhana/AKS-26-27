// Bat 12/29/2026 - So what is this: this is intended to be a program for calibration which requests Teensy for raw sensor readings
// Bat 12/29/2026 - All of the calibration math is handled on the laptop and works as following:
// Bat 12/29/2026 - 1. read sensors -> 2. go and check for user input -> 3. send new readings
// Bat 12/29/2026 - During the calibration step, this file ACTS AS THE MAIN.CPP FILE when the breadboard_calibration environment is established

#include <Arduino.h>
#include <string.h>
#include "sensing.h"
#include "board_names.h"    // Bat 12/29/2026 - Comes from the folder of the board being used

// Bat 12/29/2026 - Stops the build if a sensor name is missing, this is basically an abstraction layer so the only thing you need to change is in the calibration folder
template <typename List>
constexpr int countOf(const List& list) { return sizeof(list) / sizeof(list[0]); }
static_assert(countOf(imuNames) == imuCount, "This board needs one name for every IMU");
static_assert(countOf(barometerNames) == barometerCount, "This board needs one name for every barometer");


SensorFrame sensors = {};
char sending[20] = "";      // name of the sensor being sent, ALL, or empty for none
char command[32] = "";      // the line typed so far
size_t commandLength = 0;

bool shouldSend(const char* name) {
    return strcmp(sending, "ALL") == 0 || strcmp(sending, name) == 0;
}

bool nameExists(const char* name) {
    if (strcmp(name, "ALL") == 0) return true;
    for (const SensorName& s : imuNames)       if (strcmp(name, s.name) == 0) return true;
    for (const SensorName& s : barometerNames) if (strcmp(name, s.name) == 0) return true;
    return false;
}

void sendBoardInfo() {
    Serial.printf("BOARD,%s\n", boardName);
    for (int i = 0; i < imuCount; i++)
        Serial.printf("SENSOR,%s,%s,%s\n", imuNames[i].name, imuNames[i].model,
            sensors.imus[i].worked ? "OK" : "FAILED");
    for (int i = 0; i < barometerCount; i++)
        Serial.printf("SENSOR,%s,%s,%s\n", barometerNames[i].name, barometerNames[i].model,
            sensors.barometers[i].worked ? "OK" : "FAILED");
    Serial.println("READY");
}

void runCommand() {
    if (strcmp(command, "HELLO") == 0) {
        sendBoardInfo();
    } else if (strcmp(command, "STOP") == 0) {
        sending[0] = '\0';
        Serial.println("STOPPED");
    } else if (strncmp(command, "START,", 6) == 0 && nameExists(command + 6)) {
        strlcpy(sending, command + 6, sizeof(sending));
    } else {
        Serial.printf("ERROR,%s\n", command);
    }
}

void readCommands() {
    while (Serial.available()) {
        const char letter = Serial.read();
        if (letter == '\n' || letter == '\r') {
            command[commandLength] = '\0';
            if (commandLength > 0) runCommand();
            commandLength = 0;
        } else if (commandLength < sizeof(command) - 1) {
            command[commandLength++] = letter;
        }
    }
}

void sendNewReadings() {
    for (int i = 0; i < imuCount; i++) {
        const ImuReading& r = sensors.imus[i];
        if (!r.isNew || !shouldSend(imuNames[i].name)) continue;
        Serial.printf("IMU,%s,%lu,%.5f,%.5f,%.5f,%.6f,%.6f,%.6f\n",
            imuNames[i].name, (unsigned long)r.timeUs,
            r.accelX, r.accelY, r.accelZ, r.turnX, r.turnY, r.turnZ);
    }
    for (int i = 0; i < barometerCount; i++) {
        const BarometerReading& r = sensors.barometers[i];
        if (!r.isNew || !shouldSend(barometerNames[i].name)) continue;
        Serial.printf("BARO,%s,%lu,%.2f,%.2f\n",
            barometerNames[i].name, (unsigned long)r.timeUs, r.pressurePa, r.temperatureC);
    }
}

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 3000) {}
    startSensors();
}

void loop() {
    readSensors(sensors);
    readCommands();
    sendNewReadings();
}