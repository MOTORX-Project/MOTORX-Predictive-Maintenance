<div align="center">

# ⚙️ MOTORX: AI-Driven Predictive Maintenance & Real-Time Fault Detection for Induction Motors

[![Platform](https://img.shields.io/badge/Hardware-ESP32%20Dual--Core-00979D?style=for-the-badge&logo=espressif&logoColor=white)](01_Firmware_ESP32/)
[![Simulation](https://img.shields.io/badge/Simulation-Wokwi%20Live%20Demo-2EA44F?style=for-the-badge&logo=espressif&logoColor=white)](https://wokwi.com/projects/483291166415935489)
[![Language](https://img.shields.io/badge/Firmware-C%2B%2B%20%2F%20Arduino-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](01_Firmware_ESP32/)
[![AI](https://img.shields.io/badge/Machine%20Learning-Python%20%7C%20XGBoost%20%7C%20RF-3776AB?style=for-the-badge&logo=python&logoColor=white)](03_AI_Models/)
[![Dataset](https://img.shields.io/badge/Dataset-4%2C071%20Samples-2EA44F?style=for-the-badge)](02_Dataset/)
[![Roadmap](https://img.shields.io/badge/Project%202-AI%2C%20Cloud%20%26%20Mobile%20Ready-blueviolet?style=for-the-badge)](04_Backend_API/)

**An Edge-to-Cloud IoT & Machine Learning Predictive Maintenance Framework for Small & Home Appliance Induction Motors**  
*Department of Communications and Electronics Engineering — Mansoura College Academy (2027)*

[System Architecture](#-system-architecture) • [Hardware & Sensors](#-hardware--pin-configuration) • [6 Fault States](#-operational-states--fault-logic) • [Dataset](#-dataset-overview) • [Project 2 Roadmap](#-project-2-deployment-roadmap) • [Team & Supervision](#-project-team--supervision)

</div>

---

## 📌 Project Overview

**MOTORX** is a non-invasive, real-time predictive maintenance system designed to monitor induction motors used in critical household and light-industrial appliances (fans, washing machines, refrigerators, and water pumps). 

Unlike reactive maintenance that waits for catastrophic failure, MOTORX continuously captures **Vibration, AC Current, Rotational Speed (RPM), and Surface Temperature** at the edge using an **ESP32**, computes real-time statistical features (**RMS, Mean, StdDev**), estimates **Motor Health Score (0–100%)** and **Remaining Useful Life (RUL)**, and logs a curated, balanced dataset (`4,071` records) to train high-accuracy machine learning fault classifiers in **Project 2**.

---
## 🎥 Project 1 Physical Prototype & Live Demo

<div align="center">
  <img src="docs/Photos of project1/MOTORX_project1.png" alt="MOTORX Physical Induction Motor Testbed" width="65%"/>
  <br/>
  <sub><b>Figure 1:</b> Assembled MOTORX induction motor.</sub>
</div>

<br/>

### ▶️ Live Hardware Operation Video

[![Watch Demo Video](https://img.shields.io/badge/Live%20Demo-Watch%20Hardware%20Video%20(MP4)-FF0000?style=for-the-badge&logo=youtube&logoColor=white)](https://github.com/MOTORX-Project/MOTORX-Predictive-Maintenance/blob/main/docs/Video%20Project%201/video%20of%20project%201.mp4)



---

## 🏗️ System Architecture

The end-to-end architecture bridges **Project 1 (Edge Sensing, Signal Processing & Dataset Collection)** with **Project 2 (AI Model Training, Cloud Inference, Web Dashboard & Mobile Alerts)**:

<div align="center">
  <img src="docs/system_architecture.png" alt="MOTORX 4-Layer System Architecture" width="95%"/>
</div>

### 🔨 6-Stage Hardware & Data Collection Workflow (`Project 1`)
<div align="center">
  <img src="docs/hardware_stages.png" alt="MOTORX 6-Stage Development Workflow" width="95%"/>
</div>

---

## 🔌 Hardware & Pin Configuration

| Component | Model / Spec | Measured Parameter | ESP32 Interface | GPIO Pin(s) |
| :--- | :--- | :--- | :--- | :--- |
| **Microcontroller** | ESP32 DevKit V1 | Edge Processing & Telemetry | Dual-Core 240 MHz | — |
| **Accelerometer** | ADXL345 (3-Axis) | Mechanical Vibration ($a_x, a_y, a_z$) | I2C Bus 0 | `SDA: 21`, `SCL: 22` |
| **Current Sensor** | ACS712 (20A) | RMS Current & Zero-Drift Tracking | 12-bit ADC (`11dB`) | `GPIO 34` |
| **Temp. Sensor** | DS18B20 Waterproof | Motor Housing Temperature (°C) | 1-Wire Protocol | `GPIO 32` |
| **Speed Sensor** | IR Optical Tachometer | Shaft Speed (RPM) & Stall Detection | Hardware Interrupt | `GPIO 27` |
| **Local Display** | SSD1306 0.96" OLED | Real-Time Telemetry & Health Bar | I2C Bus 1 | `SDA: 25`, `SCL: 13` |
| **Alert Indicators** | Green / Yellow / Red LEDs + Buzzer | Local Visual & Acoustic Warnings | Digital PWM / GPIO | `18, 19, 15` & `GPIO 2` |
> 📸 **Explore Full Hardware Prototype, Circuit Schematic, Wokwi Simulation & Live OLED Fault Tests:**  
> 👉 [**Open `01_Firmware_ESP32` Hardware & Simulation Documentation**](01_Firmware_ESP32/)

---

## 🚨 Operational States & Fault Logic

MOTORX classifies motor behavior into **6 distinct operational states** protected by a **3-cycle debounce confirmation filter** and a **4-cycle startup grace window** to eliminate false alarms:

| State | Trigger Condition | System Status | Local HMI Action | Maintenance Recommendation |
| :--- | :--- | :---: | :--- | :--- |
| **`NORMAL`** | All parameters within safe operating bounds | `NORMAL` | 🟢 Green LED | *Healthy* |
| **`UNBALANCE`** | $Vib_{Std} > 1.35\text{ m/s}^2$ for 3 consecutive cycles | `FAULT` | 🔴 Red LED + 2 kHz Buzzer | *Immediate Maintenance Required* |
| **`OVERCURRENT`** | $Curr_{RMS} > 1.25\text{ A}$ while motor is rotating | `FAULT` | 🔴 Red LED + 2 kHz Buzzer | *Immediate Maintenance Required* |
| **`OVERHEAT`** | Housing temperature $T_c > 50.0^\circ\text{C}$ | `FAULT` | 🔴 Red LED + 2 kHz Buzzer | *Immediate Maintenance Required* |
| **`STALL`** | $RPM < 100$ **AND** $Curr_{RMS} \ge 1.50\text{ A}$ (3 cycles) | `FAULT` | 🔴 Red LED + 2 kHz Buzzer | *Immediate Maintenance Required* |
| **`STOPPED`** | $RPM < 100$ **AND** $Curr_{RMS} < 1.50\text{ A}$ (Power Off) | `NORMAL` | 🟢 Green LED (`STOPPED`) | *Healthy* |

> **Early Warning Zone:** When any parameter exceeds **85%** of its fault threshold or **Motor Health drops below 75%**, the system triggers `WARNING` mode (🟡 Yellow LED — *Service Soon*).

---

## 📊 Dataset Overview (`motorx_dataset_final.csv`)

A curated, balanced multi-sensor dataset of **4,071 synchronized records** was collected directly from the physical induction motor testbed across all six operational classes as the final milestone of **Project 1**.

<details>
<summary><b>🔍 Click to expand the 14 Dataset Columns & AI Feature Vector</b></summary>

<br/>

- **8 Machine Learning Input Features ($\mathbf{x}$):**
  1. `VibrationRMS` — Root Mean Square of 3-axis acceleration magnitude (150 samples/sec)
  2. `VibrationMean` — Mean acceleration magnitude
  3. `VibrationStdDev` — Standard deviation of vibration (primary unbalance indicator)
  4. `CurrentRMS` — True RMS current with dynamic thermal DC-offset compensation (1,000 samples/sec)
  5. `CurrentMean` — Rectified mean current
  6. `CurrentStdDev` — Current waveform dispersion
  7. `RPM` — Exponentially smoothed optical shaft speed ($\alpha = 0.3$)
  8. `Temperature` — Motor casing temperature (°C)
- **6 Target & Diagnostic Labels:**
  - `Fault` (`NORMAL`, `UNBALANCE`, `OVERCURRENT`, `OVERHEAT`, `STALL`, `STOPPED`)
  - `Status` (`NORMAL`, `WARNING`, `FAULT`)
  - `Health` (0–100% smoothed stress-penalized score)
  - `RUL` (Estimated Remaining Useful Life in hours)
  - `Maintenance` & `Timestamp`

</details>

---

## 🚀 Project 2 Deployment Roadmap

The repository is pre-structured for seamless transition from **Project 1** into **Project 2 (AI Training, Cloud & Software Deployment)**:

- [x] **Project 1 — Hardware & Edge Firmware:** 4-sensor testbed, zero-drift calibration, health/RUL engine, and OLED/LED/Buzzer HMI.
- [x] **Project 1 — Data Collection & Dataset Compilation:** Experimental fault injection, cleaning, and balancing of `motorx_dataset_final.csv` (4,071 records).
- [ ] **Project 2 — Machine Learning Model Training (`03_AI_Models`):** Train, tune, and evaluate supervised classifiers (**Decision Tree, Random Forest, XGBoost**) on `motorx_dataset_final.csv`.
- [ ] **Project 2 — Wi-Fi Telemetry & REST API (`04_Backend_API`):** Upgrade ESP32 logging from USB Serial to HTTP/MQTT JSON streaming into a **FastAPI** backend.
- [ ] **Project 2 — Live AI Inference & Database:** Deploy trained **XGBoost / Random Forest** pipeline on cloud server with time-series database logging.
- [ ] **Project 2 — Web Dashboard & Mobile App (`05_Web_and_Mobile_App`):** Real-time gauges, historical fault charts, and push notifications for remote monitoring.

---
## 👥 Project Team & Supervision

- **Institution:** Mansoura College Academy — Department of Communications & Electronics Engineering
- **Tracks:** Hardware & Embedded Systems • Data Collection & AI • IoT, Backend & Mobile Software

### 🎓 Academic Supervision

| Role | Name |
| :--- | :--- |
| **Project Supervisor** | **Dr. Waleed Gaballah** |
| **Project Supervisor** | **Dr. Mai Shawkat** |
| **Teaching Assistant** | **Eng. Amira Mahmoud** |

### 👨‍💻 Project Team Members

| # | Team Member Name |
| :---: | :--- |
| **1** | **Moaz Ahmed Abdelwahed** |
| **2** | **Ahmed Sami Mohamed** |
| **3** | **Hamza Abdelmonem Khoshfi** |
| **4** | **Tamer Mohamed Tamim** |
| **5** | **Shaimaa Eid Abdelbaki** |
| **6** | **Amany Khaled Eladl** |
| **7** | **Menna Allah Ghazy** |
| **8** | **Manar Gamal Algredly** |
| **9** | **Hanan Ebrahim Abu Laila** |

---

<div align="center">
  <sub>Built with ❤️ by the MOTORX Graduation Project Team • 2027</sub>
</div>
