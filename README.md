# Heat Pump Arduino Project

⚠️ **Project Status: Work in Progress**  
This project is under active development.  
Planned additions:
- Graph outputs for simulation results
- More detailed test scenarios
- Extended error handling and defrost simulation
- Polynomiac calculations for the Compressor Output based on Superheat and Subcooling
- Refrigerant amount detection based on superheat and performance

---

## Overview
This project is a **heat pump controller simulator** written in modern C++ for both **PC simulation** and **Arduino deployment**.  
It models the behavior of a residential heat pump system, including:
- Space heating / cooling control
- Domestic Hot Water (DHW) production
- Degree-minutes regulation (Siemens RVS style)
- Error handling with severity levels (CRITICAL vs WARNING)
- Circulator and compressor modulation
- RS-485/Serial communication with outdoor unit (Siemens RVS21 style)

The project is organized so the same codebase can be:
- Compiled and executed on **PC** using a mock `Arduino.h` to simulate sensors/outputs.
- Uploaded directly to a real **Arduino board** for hardware testing.

---

## Project Structure
├── Heat_Pump_Arduino_Project.cpp # Main program (loop, setup, state machine)
├── Configuration.h # Inline configuration values and constants
├── OperationParameters.h # Operation + OperationParams structs
├── NTC.h # Thermistor handling (analogRead simulation)
├── Arduino.h # Arduino shim for PC simulation
└── README.md # This file


---

## Features
- **Heating / Cooling control** with slope + offset curve calculation
- **DHW mode** with kick start, degree-minutes, cap detection, and backup fallback
- **Error classification**:
  - CRITICAL → system stops safely
  - WARNING → continues in degraded mode
- **Cooldown handling** with post-pump cycle
- **Simulation support**:
  - Predefined temperature scenarios
  - Safe mocks for `digitalRead`, `digitalWrite`, `analogRead`, `analogWrite`
  - Logging of control states to console

---

## Configuration
Main configuration lives in `Configuration.h`:
- Temperature limits  
- Compressor and circulator PWM limits  
- Thermostat mode selection  
- Degree-minutes thresholds  
- DHW restart differentials  
- Heating/Cooling restart differentials  
- Optional external thermostat support  

---

## Arduino Connections

**Analog Inputs**
- A0 = Temperature Inlet  
- A1 = Temperature Outlet  
- A2 = Outdoor Temperature  
- A3 = DHW Temperature  
- A4 = Ambient Temperature  

**Digital Outputs**
- D2 = IO DHW 3-Way Valve  
- D4 = IO Circulator  
- D5 = PWM Circulator Output  
- D6 = IO Electric Backup  
- D9 = IO Cooling Indicator  
- D12 = IO DHW Electric Backup  
- D13 = IO Operation LED  

**Digital Inputs**
- D3 = External Thermostat  
- D10 = External Error  
- D11 = Flow Switch  

**Software Serial**
- D7 = Rx  
- D8 = Tx  

---

## License
MIT License — you are free to use, modify, and distribute this project.

---

## Author
Built by **Kostas** — combining HVAC experience with software engineering 
