<div align="center">

# ⚙️ MOTORX: AI-Driven Predictive Maintenance & Real-Time Fault Detection for Induction Motors

[![Platform](https://img.shields.io/badge/Hardware-ESP32%20Dual--Core-00979D?style=for-the-badge&logo=espressif&logoColor=white)](https://www.espressif.com/)
[![Language](https://img.shields.io/badge/Firmware-C%2B%2B%20%2F%20Arduino-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](#)
[![AI](https://img.shields.io/badge/Machine%20Learning-Python%20%7C%20XGBoost%20%7C%20RF-3776AB?style=for-the-badge&logo=python&logoColor=white)](#)
[![Dataset](https://img.shields.io/badge/Dataset-4%2C071%20Samples-2EA44F?style=for-the-badge)](#)
[![Status](https://img.shields.io/badge/Project%201-Data%20Collection%20Completed%20%E2%9C%94-success?style=for-the-badge)](#)
[![Roadmap](https://img.shields.io/badge/Project%202-AI%2C%20Cloud%20%26%20Mobile%20Ready-blueviolet?style=for-the-badge)](#)

**An Edge-to-Cloud IoT & Machine Learning Predictive Maintenance Framework for Small & Home Appliance Induction Motors**  
*Department of Communications and Electronics Engineering — Mansoura College Academy (2026)*

[System Architecture](#-system-architecture) • [Hardware & Sensors](#-hardware--pin-configuration) • [6 Fault States](#-operational-states--fault-logic) • [Dataset](#-dataset-overview) • [Project 2 Roadmap](#-project-2-deployment-roadmap)

</div>

---

## 📌 Project Overview

**MOTORX** is a non-invasive, real-time predictive maintenance system designed to monitor induction motors used in critical household and light-industrial appliances (fans, washing machines, refrigerators, and water pumps). 

Unlike reactive maintenance that waits for catastrophic failure, MOTORX continuously captures **Vibration, AC Current, Rotational Speed (RPM), and Surface Temperature** at the edge using an **ESP32**, computes real-time statistical features (**RMS, Mean, StdDev**), estimates **Motor Health Score (0–100%)** and **Remaining Useful Life (RUL)**, and collects labeled multi-sensor telemetry (`4,071` records) to train high-accuracy machine learning fault classifiers in **Project 2**.

---

## 🏗️ System Architecture

The end-to-end architecture bridges **Project 1 (Edge Sensing, Signal Processing & Dataset Collection)** with **Project 2 (AI Model Training, Cloud Inference, Web Dashboard & Mobile Alerts)**:

```text
┌─────────────────────────────┐      ┌─────────────────────────────┐      ┌─────────────────────────────┐      ┌─────────────────────────────┐
│     1. SENSING LAYER        │      │      2. EDGE (ESP32)        │      │      3. CLOUD & AI          │      │      4. APPLICATIONS        │
│        [Project 1]          │      │        [Project 1]          │      │        [Project 2]          │      │        [Project 2]          │
├─────────────────────────────┤      ├─────────────────────────────┤      ├─────────────────────────────┤      ├─────────────────────────────┤
│ • ADXL345  (Vibration)      │      │ • Signal Processing         │      │ • Backend API               │      │ • Web Dashboard             │
│ • ACS712   (Current)        │─────▶│   (RMS, Mean & StdDev)      │─────▶│   (Data Ingestion)          │─────▶│   (Charts & Status)         │
│ • DS18B20  (Temperature)    │      │ • Health Score & RUL        │ Wi-Fi│ • AI Model                  │ REST │ • Mobile App                │
│ • IR Sensor (Speed RPM)     │      │ • Local Alerts (OLED/LEDs)  │Serial│   (Fault Detection)         │ API  │   (Remote Alerts)           │
└─────────────────────────────┘      └─────────────────────────────┘      └─────────────────────────────┘      └─────────────────────────────┘
