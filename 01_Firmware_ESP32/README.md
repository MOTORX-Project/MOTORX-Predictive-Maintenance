<div align="center">

# 🔧 MOTORX Edge Firmware, Hardware Prototype & Simulation (`Project 1`)

**Real-Time Multi-Sensor Acquisition, Statistical Feature Extraction & Rule-Based Fault Detection on ESP32**

[![Wokwi Simulation](https://img.shields.io/badge/Interactive%20Simulation-Run%20on%20Wokwi-2EA44F?style=for-the-badge&logo=espressif&logoColor=white)](https://wokwi.com/projects/483291166415935489)
[![Microcontroller](https://img.shields.io/badge/MCU-ESP32--WROOM--32-00979D?style=for-the-badge&logo=espressif&logoColor=white)](#2-circuit-schematic--pin-mapping)
[![Firmware Code](https://img.shields.io/badge/Firmware%20Code-Code%20(Project%201).ino-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](Code%20(Project%201).ino)

</div>

---

## 1. Interactive Circuit Simulation (Wokwi)

Before physical hardware assembly, the complete multi-sensor acquisition, threshold logic, and local HMI signaling pipeline were verified in a virtual testbed environment.

> 🔗 **Live Interactive Simulation:** [**Click here to launch MOTORX on Wokwi**](https://wokwi.com/projects/483291166415935489)

<div align="center">
  <img src="simulation/wokwi_simulation.png" alt="MOTORX Wokwi Virtual Circuit Simulation" width="90%"/>
  <br/>
  <sub><b>Figure 1:</b> Interactive Wokwi simulation wiring ESP32 with ADXL345, ACS712, DS18B20, IR Tachometer, OLED, LEDs, and Buzzer.</sub>
</div>

---

## 2. Circuit Schematic & Pin Mapping

The electrical schematic below illustrates the dual-bus I2C architecture (separating the high-speed ADXL345 accelerometer from the SSD1306 OLED display), voltage conditioning, 1-Wire thermal sensing, and optical interrupt interfacing:

<div align="center">
  <img src="diagrams/circuit_schematic.jpg" alt="MOTORX Complete Electrical Schematic" width="90%"/>
  <br/>
  <sub><b>Figure 2:</b> Complete hardware schematic for the MOTORX ESP32 edge monitoring node.</sub>
</div>

| Subsystem | Component | Interface / Protocol | ESP32 GPIO Pin(s) | Sampling / Function |
| :--- | :--- | :--- | :--- | :--- |
| **Main Controller** | ESP32-WROOM-32 | Dual-Core 240 MHz | — | Edge DSP, Health/RUL & Serial CSV |
| **Vibration Sensor** | ADXL345 (3-Axis) | I2C Bus 0 (`400 kHz`) | `SDA: 21`, `SCL: 22` | 150 vectors/cycle ($RMS, Mean, Std$) |
| **Current Sensor** | ACS712 (20A) | 12-bit ADC (`11 dB`) | `GPIO 34` | 1,000 samples/cycle + 500-sample zero-calib |
| **Temp. Sensor** | DS18B20 Waterproof | 1-Wire (`4.7kΩ` pull-up) | `GPIO 32` | Motor stator housing temperature (°C) |
| **Speed Sensor** | IR Optical Tachometer | Hardware Rising ISR | `GPIO 27` | Non-contact shaft speed (RPM) & stall check |
| **Local Display** | SSD1306 0.96" OLED | I2C Bus 1 | `SDA: 25`, `SCL: 13` | Live telemetry, status & Health progress bar |
| **Visual/Audio HMI** | Green / Yellow / Red LEDs + Buzzer | Digital GPIO (`220Ω`) | `18, 19, 15` & `GPIO 2` | `NORMAL`, `WARNING`, and `2 kHz` `FAULT` alerts |

---

## 3. Physical Hardware Prototype Assembly

The physical prototype was mounted on a dedicated wooden induction-motor testbed without modifying internal motor windings:

### A. System Boot, Controller & Non-Invasive Sensors

| System Boot (`MOTORX Starting...`) | ESP32 Main Controller |
| :---: | :---: |
| <img src="hardware_prototype/system_boot_oled.jpg" width="100%"/> | <img src="hardware_prototype/mcu_esp32_controller.jpg" width="100%"/> |
| *Immediate splash screen & LED self-test on power-up* | *ESP32-WROOM-32 main processing unit* |

| ADXL345 Vibration Sensor | ACS712 Current Sensor |
| :---: | :---: |
| <img src="hardware_prototype/sensor_adxl345_vibration.jpg" width="100%"/> | <img src="hardware_prototype/sensor_acs712_current.jpg" width="100%"/> |
| *Mounted directly on motor housing* | *In-series AC phase current sensing* |

| DS18B20 Temperature Probe | IR Optical Tachometer |
| :---: | :---: |
| <img src="hardware_prototype/sensor_ds18b20_temp.jpg" width="100%"/> | <img src="hardware_prototype/sensor_ir_rpm.jpg" width="100%"/> |
| *Thermal contact on motor casing* | *Aligned with reflective tape on fan blade* |

### B. Local Human-Machine Interface (HMI)

| SSD1306 OLED Display | Status LED Indicators |
| :---: | :---: |
| <img src="hardware_prototype/hmi_oled_display.jpg" width="100%"/> | <img src="hardware_prototype/hmi_led_indicators.jpg" width="100%"/> |
| *Real-time telemetry screen* | *Green / Yellow / Red LEDs* |

| Acoustic Buzzer | Current-Limiting Resistors |
| :---: | :---: |
| <img src="hardware_prototype/hmi_buzzer.jpg" width="100%"/> | <img src="hardware_prototype/hmi_resistors.jpg" width="100%"/> |
| *2 kHz fault alarm* | *220Ω protection network* |

---

## 4. Operational States, Fault Logic & Experimental Validation

MOTORX evaluates motor health every **1.0 second** using a hierarchical diagnostic decision tree protected by a **3-cycle debounce confirmation filter** ($N_{\text{confirm}} = 3$) and a **4-cycle startup grace window** to eliminate transient false triggers.

### Diagnostic Decision Rules

| Operational State | Diagnostic Condition | System Status | Local HMI Response | Validation / Detection Method |
| :--- | :--- | :---: | :--- | :--- |
| **`NORMAL`** | All parameters within nominal bounds | `NORMAL` | 🟢 Green LED ON | Unloaded healthy fan rotation |
| **`WARNING`** | Any metric $\ge 85\%$ of threshold or `Health < 75%` | `WARNING` | 🟡 Yellow LED ON | Early mechanical/thermal stress |
| **`UNBALANCE`** | $Vib_{Std} > 1.35\text{ m/s}^2$ (3 consecutive cycles) | `FAULT` | 🔴 Red LED + Buzzer | Asymmetric bolt & nut attached to blade |
| **`OVERCURRENT`** | $Curr_{RMS} > 1.25\text{ A}$ while $RPM > 100$ | `FAULT` | 🔴 Red LED + Buzzer | External mechanical shaft loading |
| **`OVERHEAT`** | Housing temperature $T_c > 50.0^\circ\text{C}$ | `FAULT` | 🔴 Red LED + Buzzer | Controlled external hot-air heating |
| **`STALL`** | $RPM < 100$ **AND** $Curr_{RMS} \ge 1.50\text{ A}$ (3 cycles) | `FAULT` | 🔴 Red LED + Buzzer | Multi-sensor fusion rule (zero speed + locked-rotor current) |
| **`STOPPED`** | $RPM < 100$ **AND** $Curr_{RMS} < 1.50\text{ A}$ | `NORMAL` | 🟢 Green LED (`STOPPED`) | Safe motor power-off state |

> **Note on `STALL` vs. `STOPPED` Mathematical Discrimination:**  
> To avoid physically locking the rotor shaft for extended periods—which risks permanent winding burnout—`STALL` is modeled analytically in firmware via **multi-sensor fusion**. When optical speed drops below $RPM_{\min}$ ($100\text{ RPM}$), the firmware evaluates current draw against $STALL\_CUR\_TH$ ($1.50\text{ A}$) across `stallCycles >= 3` consecutive windows: if $Curr_{RMS} < 1.50\text{ A}$, the motor is safely classified as **`STOPPED`**; if $Curr_{RMS} \ge 1.50\text{ A}$ persists for 3 cycles with zero rotation, a **`STALL`** fault is triggered immediately.

### Physical Fault Injection Setup

| Mechanical Unbalance Setup | Thermal Overheat Setup |
| :---: | :---: |
| <img src="fault_states/fault_injection_unbalance.jpg" width="100%"/> | <img src="fault_states/fault_injection_overheat.jpg" width="100%"/> |
| *Asymmetric bolt & nut mass mounted on rotor blade* | *Controlled thermal stress applied to motor casing* |

### Live OLED Telemetry & LED Validation Across States

| `STOPPED` State (Power Off) | `NORMAL` State (`Health: 100%`) |
| :---: | :---: |
| <img src="fault_states/state_stopped_oled.jpg" width="100%"/> | <img src="fault_states/state_normal_oled.jpg" width="100%"/> |
| *Green LED ON • Zero RPM & idle current* | *Green LED ON • Nominal parameters* |

| `WARNING` State (`Health: 25%`) | `UNBALANCE` Fault (`VIB: 16.07`) |
| :---: | :---: |
| <img src="fault_states/state_warning_oled.jpg" width="100%"/> | <img src="fault_states/state_unbalance_oled.jpg" width="100%"/> |
| *Yellow LED ON • Early degradation alert* | *Red LED ON • High vibration dispersion* |

| `OVERCURRENT` Fault (`CUR: 1.35 A`) | `OVERHEAT` Fault (`TEMP: 73.62 °C`) |
| :---: | :---: |
| <img src="fault_states/state_overcurrent_oled.jpg" width="100%"/> | <img src="fault_states/state_overheat_oled.jpg" width="100%"/> |
| *Red LED ON • Excessive phase current draw* | *Red LED ON • Critical casing temperature* |

---

## 5. Real-Time Edge Processing Pipeline

> 💻 **Source Code:** [**View `Code (Project 1).ino` (ESP32 C++ Firmware)**](Code%20(Project%201).ino)

1. **Startup Auto-Calibration:** Acquires 500 ADC readings at boot to establish the exact zero-current midpoint voltage ($V_{\text{zero}}$), eliminating ACS712 thermal offset drift.
2. **Time-Domain Feature Extraction:** Computes **Root Mean Square (RMS)**, **Arithmetic Mean**, and **Standard Deviation (Std)** over each 1.0-second window for both triaxial vibration magnitude and AC current.
3. **Health Score & RUL Estimation:** Combines normalized stress penalties ($\sigma_{\text{vib}}, \sigma_{\text{curr}}, \sigma_{\text{temp}}$) into an exponentially smoothed **Health Score ($0\text{--}100\%$)** and estimates **Remaining Useful Life ($RUL = H \times 1.2\text{ hrs}$)**.
4. **CSV Telemetry Streaming:** Outputs synchronized 14-column feature vectors via USB Serial (`115200 baud`) to build the master training dataset (`../02_Dataset/motorx_dataset_final.csv`).
