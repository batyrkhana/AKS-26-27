#pragma once
// Bat 12/25/2026 - Format for a singl emeasurement from a barometer

struct BarometerReading {
    bool worked;            // Bat 12/25/2026 - False value if invalid numbers
    float pressurePa;       // Bat 12/25/2026 - Air pressure in pascals
    float temperatureC;     // Bat 12/25/2026 - Chip temperature in degrees C
};