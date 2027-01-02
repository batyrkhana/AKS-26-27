<p align="center">
  <img src="docs/images/zenith-banner.png" alt="NDRT ACS | ZENITH: a rocket trajectory from pad through boost and coast to apogee, drawn inside a wireframe dome" width="100%">
</p>

# ZENITH: Modular GNC Flight Software

Notre Dame Rocketry Team | 2026-2027 Apogee Controls System  (NDRT ACS 2026-2027)

ZENITH is a modular platform designed for all NDRT apogee control systems across multiple competition seasons from subscale to full-scale high powered rocketry. It estimates the rocket's state, predicts its apogee, and extends the rocket's variable control surfaces during coast to bring the flight vehicle to its target apogee. Each part of the system has been designed with rapid iteration in mind:

1. Modularity: All modules are interchangeable through standardized interfaces, allowing individual components to be swapped, enabling rapid iteration and prototyping.
2. Independent Verification: All modules can be independently tested and validated against a team defined set of performance metrics.
3. Hardware Abstraction: The Hardware Abstraction Layer (HAL) allows different sensors to be integrated through a common interface, allowing for a simplified design.
4. Configurability: Vehicle-specific parameters are independently configurable in the software and are clearly separated from the rest of the software architecture.
5. Reusability: Core Guidance, Navigation, and Control (GNC) modules are designed to be reusable from one competition season to the next, speeding up development time and maximizing improvement.

![Platform](https://img.shields.io/badge/platform-Teensy%204.1-0C2340)
![Language](https://img.shields.io/badge/C%2B%2B-17-0C2340?logo=cplusplus&logoColor=white)
![Build](https://img.shields.io/badge/build-PlatformIO-0C2340?logo=platformio&logoColor=white)
![Loop rate](https://img.shields.io/badge/main%20loop-100%20Hz-0C2340)
![Status](https://img.shields.io/badge/status-in%20development-C99700)
[![License](https://img.shields.io/badge/license-Attribution%20%2B%20No--AI-lightgrey)](LICENSE)

[Highlights](#highlights) · [Architecture](#system-architecture) · [Control](#model-predictive-control) · [Hardware](#hardware) · [Status](#project-status) · [Getting Started](#getting-started) · [License](#copyright-and-license)

---

## Highlights

- **Fixed-rate 100 Hz flight loop** with timing instrumentation that records late, skipped, and longest cycles
- **Six-sensor avionics** with three IMUs and three barometers across two SPI buses
- **Quaternion attitude tracking** initialized from gravity on the pad and propagated by gyroscope in flight
- **Four-state Kalman filter** estimating altitude, velocity, acceleration, and accelerometer bias
- **Flight phase detection** using time-based confirmation, with a barometer-only backup for liftoff
- **Non-blocking SD card logging** that buffers data in memory and writes to the card in spare loop time
- **Guided calibration suite** in Python that records, solves, verifies, and deploys sensor corrections to the flight computer

## System Architecture

The software is divided into a synchronous 100 Hz loop, which estimates the vehicle state and commands the servo, and asynchronous sensor data collection. The detected flight phase determines how the control surfaces are commanded.

<p align="center">
  <img src="docs/images/flight-software-architecture.png" alt="Flight software architecture: sensor data enters a 100 Hz loop, passes through preprocessing, attitude estimation, filtration, and state determination, and produces a servo command for each flight phase" width="100%">
</p>
<p align="center"><em>Figure 1. Target flight software architecture. See <a href="#project-status">Project Status</a> for what is implemented today.</em></p>

| Flight phase | Control surface behavior |
|:--|:--|
| **Ground** | Retracted |
| **Motor Burn** | Retracted |
| **Coast** | Commanded by the model predictive controller |
| **Overshoot** | Fully extended to maximize drag |
| **Descent** | Fully retracted |

## Model Predictive Control

During coast, the controller will evaluate a discrete set of candidate tab extensions, predict the apogee that each one would produce, and command the best validated option.

<p align="center">
  <img src="docs/images/mpc-flow.png" alt="Controller flow: starting state, midpoint integration, candidate range, RK4 validation, then either an optimized or a retracted servo command" width="80%">
</p>
<p align="center"><em>Figure 2. Planned control cycle.</em></p>

1. **Screen:** a fast midpoint integration predicts the apogee for every candidate extension.
2. **Validate:** the best candidates are re-evaluated with fourth-order Runge-Kutta (RK4) integration.
3. **Command:** the best validated extension is converted to a servo angle. If no candidate is valid, the tabs retract.

## Hardware

| Component | Full-scale flight board | Breadboard |
|:--|:--|:--|
| **Flight computer** | Teensy 4.1 (600 MHz Arm Cortex-M7) | Teensy 4.1 |
| **IMUs** | 3 × LSM6DSV80X | 1 × LSM6DSV80X, 2 × BNO085 |
| **Barometers** | 3 × BMP581 | 3 × BMP390 |
| **Actuation** | Brushless servo driving four linear tabs | Not connected |

Both configurations build from the same source. The target board is selected at compile time.

## Project Status

| Subsystem | Status |
|:--|:--|
| Breadboard sensor drivers and hardware abstraction | ✅ Implemented |
| Fixed-rate 100 Hz flight loop | ✅ Implemented |
| Calibration suite | ✅ Implemented on the breadboard |
| Vector, quaternion, and rotation math | ✅ 51 unit tests passing |
| Attitude estimation | ✅ Running on the breadboard, drift reduction in progress |
| Vertical Kalman filter | 🟡 Connected to the flight loop, launch tuning and hardware checks next |
| Flight phase detection | 🟡 Connected to the flight loop, 17 unit tests passing |
| SD card data logging | 🟡 Recording sensor data, endurance tests next |
| Atmosphere model | 🟡 Implemented, connects to apogee prediction next |
| Drag table and apogee prediction | ⬜ Planned |
| Model predictive control and actuation | ⬜ Planned |
| Full-scale hardware validation | ⬜ Planned |

## Repository Structure

```text
AKS-26-27/
├── src/                Program entry point
├── lib/
│   ├── core/           Shared data types, constants, and math
│   ├── hal/            Hardware abstraction layer
│   ├── drivers/        Sensor and indicator drivers
│   ├── sensing/        Acquisition and calibration
│   ├── estimation/     Attitude and vertical state estimation
│   ├── flight_phase/   Flight state machine
│   ├── aero/           Atmosphere and drag models
│   ├── prediction/     Apogee prediction
│   ├── control/        Model predictive controller
│   ├── actuation/      Tab limits and servo commands
│   ├── logging/        Flight data recording
│   └── flight_loop/    100 Hz scheduler
├── config/             Settings, calibration, and vehicle parameters
├── bench/              Single-component hardware tests
├── debug/              Module-level tests
├── tools/              Calibration and logging utilities
└── docs/               Project documentation
```

## Getting Started

**Requirements:** [PlatformIO](https://platformio.org/), Python 3, and a Teensy 4.1. The laptop tests also need GCC.

```bash
git clone https://github.com/batyrkhana/AKS-26-27.git
cd AKS-26-27

# Build and upload to the breadboard
pio run -e breadboard -t upload

# Build for the full-scale flight board
pio run -e fullscale

# Run the unit tests on a laptop
pio test -e native -f test_01_math -f test_02_flight_state -f test_16_air_model -f test_17_estimation
```

## Copyright and License

**Copyright © 2026-2027 Batyrkhan Alimzhanov.**

Original source code, documentation, and diagrams are licensed under the [Attribution and No-AI Training License](LICENSE): you may not use this work without attribution, and you may not use any part of it to train AI models or index/ingest it into AI chat or retrieval systems.

Third-party components and work from previous NDRT teams remain the property of their respective owners. The LSM6DSV80X register definitions are copyright STMicroelectronics and are used under the [BSD 3-Clause License](lib/drivers/src/lsm6dsv80x/LICENSE).

This is a student project and does not represent an official publication of the University of Notre Dame.
