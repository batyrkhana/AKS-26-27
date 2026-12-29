# NDRT ACS | ZENITH: Modular GNC Flight Software

Notre Dame Rocketry Team | 2026-2027 Apogee Controls System  (NDRT ACS 2026-2027)

ZENITH is a modular platform designed for all NDRT apogee control systems across multiple competition seasons from subscale to full-scale high powered rocketry. It estimates the rocket's state, predicts its apogee, and extends the rocket's variable control surfaces during coast to bring the flight vehicle to its target apogee. Each part of the system has been designed with rapid iteration in mind:

1. Modularity: All modules are interchangeable through standardized interfaces, allowing individual components to be swapped, enabling rapid iteration and prototyping.
2. Independent Verification: All modules can be independently tested and validated against a team defined set of performance metrics.
3. Hardware Abstraction: The Hardware Abstraction Layer (HAL) allows different sensors to be integrated through a common interface, allowing for a simplified design.
4. Configurability: Vehicle-specific parameters are independently configurable in the software and are clearly separated from the rest of the software architecture.
5. Reusability: Core Guidance, Navigation, and Control (GNC) modules are designed to be reusable from one competition season to the next, speeding up development time and maximizing improvement.
