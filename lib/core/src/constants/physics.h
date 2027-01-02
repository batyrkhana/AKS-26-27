#pragma once

// Bat 12/30/2026 - These are standardized information from one year to another so you don't need to change anythign here

constexpr float gravityMps2 = 9.80665f;
constexpr float airGamma = 1.4f;                    // Bat 12/30/2026 - Heat ratio of air
constexpr float airGasConstant = 287.05f;           // Bat 12/30/2026 - Units of J / (kg k) of dry air

constexpr float standardPressurePa = 101325.0f;
constexpr float standardTemperatureK = 288.15f;     

constexpr float airCoolingKPerM = 0.0065f;          // Bat 01/01/2026 - Air gets 6.5 K colder every 1000 m
constexpr float airPressureExponent = gravityMps2 / (airGasConstant * airCoolingKPerM);   // Bat 01/01/2026 - About 5.256