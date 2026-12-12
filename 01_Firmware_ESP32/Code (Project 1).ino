// ============================================================
// MOTORX - ESP32 Motor Monitoring System
// 4 Sensors + OLED + 3 LEDs + Buzzer
//
// Current Version:
// - Rule-Based Fault Detection (including STALL)
// - Fault Confirmation
// - Motor Health Score
// - RUL Estimation
// - Maintenance Status
// - Health-Based Warning
// - AI Feature Extraction
// - Dataset Collection
// ============================================================

#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>

// ========================= PIN CONFIGURATION ==================

const int ADXL_SDA = 21;
const int ADXL_SCL = 22;

const int OLED_SDA = 25;
const int OLED_SCL = 13;

const int TEMP_PIN = 32;
const int IR_PIN = 27;
const int CURRENT_PIN = 34;

const int LED_GREEN = 18;
const int LED_YELLOW = 19;
const int LED_RED = 15;

const int BUZZER = 2;

// ========================= SENSOR CONFIGURATION ==============

const int MARKS = 1;

const float DIVIDER = 1.5;
const float SENS = 0.100;
const float NOISE_A = 0.06;

// ========================= FAULT THRESHOLDS ==================

const float VIB_TH = 1.35;
const float CUR_TH = 1.25;          // Raised to prevent false overcurrent on High speed / long runs
const float STALL_CUR_TH = 1.50;    // Raised stall threshold proportionally
const float TEMP_TH = 50.0;         // Lowered to 50.0C (Warning starts at 42.5C, Overheat fault > 50.0C)
const float RPM_MIN = 100;

// ========================= SAMPLE CONFIGURATION ==============

const int VIBRATION_SAMPLES = 150;
const int CURRENT_SAMPLES = 1000;
const int CALIBRATION_SAMPLES = 500;

const int FAULT_CONFIRMATION_COUNT = 3;
const int STARTUP_CYCLES_COUNT = 4;
const float HEALTH_WARNING_THRESHOLD = 75.0;

// ========================= CREATE SENSOR OBJECTS ============

Adafruit_ADXL345_Unified accel = Adafruit_ADXL345_Unified(12345);
TwoWire I2C_OLED = TwoWire(1);
Adafruit_SSD1306 oled(128, 64, &I2C_OLED, -1);
OneWire oneWire(TEMP_PIN);
DallasTemperature tempSensor(&oneWire);

// ========================= SYSTEM VARIABLES ==================

bool adxlOK = false;
bool oledOK = false;
bool tempOK = false;

float zeroV = 0;

// ========================= RPM VARIABLES =====================

volatile unsigned long pulses = 0;
volatile unsigned long lastPulse = 0;

float rawRPM = 0;
float filteredRPM = 0;
float previousRPM = 0;

unsigned long lastMeasurementTime = 0;

// ========================= SENSOR DATA =======================

float vibrationRMS = 0;
float vibrationMean = 0;
float vibrationStdDev = 0;

float currentRMS = 0;
float currentMean = 0;
float currentStdDev = 0;

float temperatureC = 0;

// ========================= MOTOR HEALTH ======================

float motorHealth = 100;
float previousHealth = 100;
float RUL = 120;
String maintenance = "Healthy";

// ========================= FAULT & STATUS ===================

String fault = "STOPPED";
String motorStatus = "NORMAL";
String detectedFault = "STOPPED";
String pendingFault = "NORMAL";

int abnormalCount = 0;
int startupCycles = 0;
int stallCycles = 0;

// ========================= LED & BUZZER STATUS ==============

int normalLED = 0;
int warningLED = 0;
int faultLED = 0;
int buzzerState = 0;

bool warningState = false;
bool healthWarning = false;

// ========================= DATASET FEATURES =================

float features[8];

// ========================= LOGGING MODES ====================

#define LOG_DEBUG   1
#define LOG_INFO    2
#define LOG_DATASET 3

int logMode = LOG_DEBUG;

// ============================================================
// RPM SENSOR INTERRUPT
// ============================================================

void IRAM_ATTR onPulse()
{
    unsigned long now = micros();
    if (now - lastPulse > 2000)
    {
        pulses++;
        lastPulse = now;
    }
}

// ============================================================
// READ CURRENT SENSOR VOLTAGE
// ============================================================

float readV()
{
    return (analogReadMilliVolts(CURRENT_PIN) / 1000.0) - DIVIDER;
}

// ============================================================
// CURRENT SENSOR CALIBRATION
// ============================================================

void calibrateCurrentSensor()
{
    Serial.println();
    Serial.println("Current sensor calibration");
    Serial.println("Keep the motor OFF during calibration");

    float voltageSum = 0;

    for (int i = 0; i < CALIBRATION_SAMPLES; i++)
    {
        voltageSum += readV();
        delayMicroseconds(200);
    }

    zeroV = voltageSum / CALIBRATION_SAMPLES;

    Serial.print("ACS712 Zero Voltage: ");
    Serial.println(zeroV, 3);
}

// ============================================================
// READ VIBRATION SENSOR
// ============================================================

void readVibration()
{
    vibrationRMS = 0;
    vibrationMean = 0;
    vibrationStdDev = 0;

    if (!adxlOK)
    {
        return;
    }

    float vibrationSum = 0;
    float vibrationSumSquares = 0;
    int validSamples = 0;

    for (int i = 0; i < VIBRATION_SAMPLES; i++)
    {
        sensors_event_t event;
        accel.getEvent(&event);

        float magnitude = sqrt(
            event.acceleration.x * event.acceleration.x +
            event.acceleration.y * event.acceleration.y +
            event.acceleration.z * event.acceleration.z
        );

        if (magnitude > 25.0 || magnitude < 1.0)
        {
            continue;
        }

        vibrationSum += magnitude;
        vibrationSumSquares += magnitude * magnitude;
        validSamples++;
    }

    if (validSamples == 0)
    {
        return;
    }

    vibrationMean = vibrationSum / validSamples;
    vibrationRMS = sqrt(vibrationSumSquares / validSamples);

    float vibrationVariance = (vibrationSumSquares / validSamples) - (vibrationMean * vibrationMean);
    vibrationVariance = max(vibrationVariance, 0.0f);
    vibrationStdDev = sqrt(vibrationVariance);
}

// ============================================================
// READ CURRENT SENSOR (WITH LONG-RUN ZERO DRIFT COMPENSATION)
// ============================================================

void readCurrent()
{
    float currentSum = 0;
    float currentSumSquares = 0;
    float voltageSum = 0;

    int validSamples = 0;

    for (int i = 0; i < CURRENT_SAMPLES; i++)
    {
        int adcValue = analogRead(CURRENT_PIN);

        if (adcValue > 4000 || adcValue < 10)
        {
            delayMicroseconds(200);
            continue;
        }

        float voltage = readV();
        voltageSum += voltage;

        float current = (voltage - zeroV) / SENS;

        if (abs(current) < 0.03)
        {
            current = 0;
        }

        currentSum += abs(current);
        currentSumSquares += current * current;
        validSamples++;

        delayMicroseconds(200);
    }

    if (validSamples == 0)
    {
        currentMean = 0;
        currentRMS = 0;
        currentStdDev = 0;
        return;
    }

    // Track slow thermal/switching DC offset drift on AC waveform
    // For pure AC, average voltage over multiple cycles equals true zeroV
    float avgCycleV = voltageSum / validSamples;
    if (abs(avgCycleV - zeroV) < 0.25)
    {
        zeroV = 0.95 * zeroV + 0.05 * avgCycleV;
    }

    currentMean = currentSum / validSamples;
    currentRMS = sqrt(currentSumSquares / validSamples);

    float currentVariance = (currentSumSquares / validSamples) - (currentMean * currentMean);
    currentVariance = max(currentVariance, 0.0f);
    currentStdDev = sqrt(currentVariance);

    if (currentRMS < NOISE_A)
    {
        currentRMS = 0;
    }
}

// ============================================================
// READ TEMPERATURE
// ============================================================

void readTemperature()
{
    tempSensor.requestTemperatures();
    float temp = tempSensor.getTempCByIndex(0);

    // Ignore transient -127.00 disconnection spikes while keeping last valid temp if needed
    if (temp != DEVICE_DISCONNECTED_C && temp > -50.0 && temp < 150.0)
    {
        temperatureC = temp;
        tempOK = true;
    }
    else
    {
        tempOK = false;
    }
}

// ============================================================
// CALCULATE RPM
// ============================================================

void calculateRPM()
{
    unsigned long now = millis();
    unsigned long elapsedTime = now - lastMeasurementTime;

    if (elapsedTime == 0)
    {
        return;
    }

    noInterrupts();
    unsigned long count = pulses;
    pulses = 0;
    interrupts();

    rawRPM = count * 60000.0 / elapsedTime / MARKS;

    if (rawRPM < RPM_MIN || rawRPM > 3500)
    {
        rawRPM = 0;
    }

    previousRPM = filteredRPM;

    if (rawRPM == 0)
    {
        filteredRPM = 0;
    }
    else
    {
        filteredRPM = 0.7 * filteredRPM + 0.3 * rawRPM;
    }

    lastMeasurementTime = now;
}

// ============================================================
// RULE-BASED FAULT DETECTION
// ============================================================

String getReason(
    float vibration,
    float amps,
    float rpm,
    float temperature,
    bool temperatureAvailable
)
{
    if (rpm < RPM_MIN)
    {
        startupCycles = 0;

        if (amps >= STALL_CUR_TH)
        {
            stallCycles++;
            if (stallCycles >= FAULT_CONFIRMATION_COUNT)
            {
                return "STALL";
            }
        }
        else
        {
            stallCycles = 0;
        }

        return "STOPPED";
    }

    stallCycles = 0;

    if (startupCycles < STARTUP_CYCLES_COUNT)
    {
        startupCycles++;
        return "NORMAL";
    }

    if (previousRPM - rpm > 200)
    {
        return "NORMAL";
    }

    if (temperatureAvailable && temperature > TEMP_TH)
    {
        return "OVERHEAT";
    }

    if (vibration > VIB_TH)
    {
        return "UNBALANCE";
    }

    if (amps > CUR_TH)
    {
        return "OVERCURRENT";
    }

    return "NORMAL";
}

// ============================================================
// FAULT CONFIRMATION
// ============================================================

String confirmFault(String newFault)
{
    if (newFault == "STOPPED" || newFault == "STALL")
    {
        pendingFault = newFault;
        abnormalCount = 0;
        return newFault;
    }

    if (newFault == "NORMAL")
    {
        pendingFault = "NORMAL";
        abnormalCount = 0;
        return "NORMAL";
    }

    if (newFault != pendingFault)
    {
        pendingFault = newFault;
        abnormalCount = 1;
    }
    else
    {
        abnormalCount++;
    }

    if (abnormalCount >= FAULT_CONFIRMATION_COUNT)
    {
        return pendingFault;
    }

    if (fault == "STOPPED")
    {
        return "NORMAL";
    }

    return fault;
}

// ============================================================
// STATUS DETECTION
// ============================================================

String getStatus(
    const String &reason,
    float vibration,
    float amps,
    float temperature,
    bool temperatureAvailable
)
{
    if (reason == "STOPPED")
    {
        return "NORMAL";
    }

    if (reason == "STALL")
    {
        return "FAULT";
    }

    if (startupCycles < STARTUP_CYCLES_COUNT)
    {
        return "NORMAL";
    }

    if (reason != "NORMAL")
    {
        return "FAULT";
    }

    bool nearThreshold =
        (vibration > 0.85 * VIB_TH) ||
        (amps > 0.85 * CUR_TH) ||
        (temperatureAvailable && temperature > 0.85 * TEMP_TH);

    return nearThreshold ? "WARNING" : "NORMAL";
}

// ============================================================
// MOTOR HEALTH SCORE
// ============================================================

void calculateMotorHealth()
{
    if ((filteredRPM < RPM_MIN && stallCycles < FAULT_CONFIRMATION_COUNT) || (filteredRPM >= RPM_MIN && startupCycles < STARTUP_CYCLES_COUNT))
    {
        motorHealth = 100;
        previousHealth = 100;
        RUL = 120;
        return;
    }

    float vibrationRatio = vibrationStdDev / VIB_TH;
    float currentRatio = currentRMS / CUR_TH;
    float temperatureRatio = 0;

    if (tempOK)
    {
        temperatureRatio = temperatureC / TEMP_TH;
    }

    float vibrationStress = 0;
    float currentStress = 0;
    float temperatureStress = 0;

    if (vibrationRatio > 0.55)
    {
        vibrationStress = (vibrationRatio - 0.55) * 45;
    }

    if (currentRatio > 0.55)
    {
        currentStress = (currentRatio - 0.55) * 35;
    }

    if (temperatureRatio > 0.70)
    {
        temperatureStress = (temperatureRatio - 0.70) * 30;
    }

    float rawHealth = 100 - (vibrationStress + currentStress + temperatureStress);

    if (fault != "NORMAL" && fault != "STOPPED")
    {
        if (rawHealth > 45)
        {
            rawHealth = 45;
        }
    }

    rawHealth = constrain(rawHealth, 0, 100);
    motorHealth = 0.5 * rawHealth + 0.5 * previousHealth;
    previousHealth = motorHealth;
    motorHealth = constrain(motorHealth, 0, 100);

    RUL = motorHealth * 1.2;
}

// ============================================================
// PREPARE AI FEATURES
// ============================================================

void prepareFeatures()
{
    features[0] = vibrationRMS;
    features[1] = vibrationMean;
    features[2] = vibrationStdDev;

    features[3] = currentRMS;
    features[4] = currentMean;
    features[5] = currentStdDev;

    features[6] = filteredRPM;
    features[7] = temperatureC;
}

// ============================================================
// LEDS AND BUZZER
// ============================================================

void setAlerts(const String &status)
{
    normalLED = 0;
    warningLED = 0;
    faultLED = 0;
    buzzerState = 0;

    warningState = false;
    healthWarning = false;

    if (motorHealth < HEALTH_WARNING_THRESHOLD)
    {
        healthWarning = true;
    }

    if (status == "FAULT")
    {
        digitalWrite(LED_GREEN, LOW);
        digitalWrite(LED_YELLOW, LOW);
        digitalWrite(LED_RED, HIGH);

        tone(BUZZER, 2000);

        faultLED = 1;
        buzzerState = 1;
        return;
    }

    if (status == "WARNING" || healthWarning)
    {
        digitalWrite(LED_GREEN, LOW);
        digitalWrite(LED_YELLOW, HIGH);
        digitalWrite(LED_RED, LOW);

        noTone(BUZZER);

        warningLED = 1;
        warningState = true;
        return;
    }

    digitalWrite(LED_GREEN, HIGH);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_RED, LOW);

    noTone(BUZZER);

    normalLED = 1;
}

// ============================================================
// OLED DISPLAY
// ============================================================

void displayData()
{
    if (!oledOK)
    {
        return;
    }

    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);

    if (fault == "STOPPED")
    {
        oled.setTextSize(2);
        oled.setCursor(22, 20);
        oled.println("STOPPED");
    }
    else
    {
        oled.setTextSize(1);

        oled.setCursor(0, 0);
        oled.println("MOTORX Monitor");

        oled.setCursor(0, 12);
        oled.print("VIB: ");
        oled.println(vibrationRMS);

        oled.setCursor(0, 22);
        oled.print("CUR: ");
        oled.println(currentRMS);

        oled.setCursor(0, 32);
        oled.print("RPM: ");
        oled.println((int)filteredRPM);

        oled.setCursor(0, 42);
        oled.print("TEMP: ");
        if (tempOK)
        {
            oled.print(temperatureC);
            oled.println(" C");
        }
        else
        {
            oled.println("--");
        }

        oled.setCursor(80, 12);
        oled.print("HLT:");
        oled.print((int)motorHealth);
        oled.println("%");

        int barWidth = constrain(map((int)motorHealth, 0, 100, 0, 40), 0, 40);
        oled.fillRect(80, 20, 40, 6, SSD1306_BLACK);
        oled.drawRect(80, 20, 40, 6, SSD1306_WHITE);
        oled.fillRect(80, 20, barWidth, 6, SSD1306_WHITE);

        oled.setCursor(0, 54);
        if (fault == "NORMAL")
        {
            oled.println("STATUS: NORMAL");
        }
        else
        {
            oled.print("STATUS: ");
            oled.println(fault);
        }
    }

    oled.display();
}

// ============================================================
// DATASET SERIAL OUTPUT
// ============================================================

void printDatasetHeader()
{
    Serial.println(
        "Timestamp,"
        "VibrationRMS,"
        "VibrationMean,"
        "VibrationStdDev,"
        "CurrentRMS,"
        "CurrentMean,"
        "CurrentStdDev,"
        "RPM,"
        "Temperature,"
        "Fault,"
        "Status,"
        "Health,"
        "RUL,"
        "Maintenance"
    );
}

void printDatasetRow()
{
    Serial.print(millis());
    Serial.print(",");
    Serial.print(features[0], 4);
    Serial.print(",");
    Serial.print(features[1], 4);
    Serial.print(",");
    Serial.print(features[2], 4);
    Serial.print(",");
    Serial.print(features[3], 4);
    Serial.print(",");
    Serial.print(features[4], 4);
    Serial.print(",");
    Serial.print(features[5], 4);
    Serial.print(",");
    Serial.print(features[6], 2);
    Serial.print(",");
    Serial.print(features[7], 2);
    Serial.print(",");
    Serial.print(fault);
    Serial.print(",");
    Serial.print(motorStatus);
    Serial.print(",");
    Serial.print(motorHealth, 2);
    Serial.print(",");
    Serial.print(RUL, 2);
    Serial.print(",");
    Serial.println(maintenance);
}

// ============================================================
// DEBUG & INFO OUTPUT
// ============================================================

void printDebugData()
{
    Serial.println();
    Serial.println("========== DEBUG ==========");
    Serial.print("Vibration RMS: "); Serial.println(vibrationRMS, 4);
    Serial.print("Vibration Mean: "); Serial.println(vibrationMean, 4);
    Serial.print("Vibration StdDev: "); Serial.println(vibrationStdDev, 4);
    Serial.print("Current RMS: "); Serial.println(currentRMS, 4);
    Serial.print("Current Mean: "); Serial.println(currentMean, 4);
    Serial.print("Current StdDev: "); Serial.println(currentStdDev, 4);
    Serial.print("RPM: "); Serial.println(filteredRPM);
    Serial.print("Temperature: ");
    if (tempOK) Serial.println(temperatureC); else Serial.println("Sensor Error");
    Serial.print("Detected Fault: "); Serial.println(detectedFault);
    Serial.print("Confirmed Fault: "); Serial.println(fault);
    Serial.print("Fault Confirmation Count: "); Serial.println(abnormalCount);
    Serial.print("Status: "); Serial.println(motorStatus);
    Serial.print("Motor Health: "); Serial.print(motorHealth); Serial.println("%");
    Serial.print("Health Warning: "); Serial.println(healthWarning ? "YES" : "NO");
    Serial.print("RUL: "); Serial.println(RUL);
    Serial.print("Maintenance: "); Serial.println(maintenance);
    Serial.println("=========================");
}

void printInfo()
{
    Serial.print("RPM: "); Serial.print(filteredRPM);
    Serial.print(" | Temp: "); if (tempOK) Serial.print(temperatureC); else Serial.print("--");
    Serial.print(" | Health: "); Serial.print(motorHealth);
    Serial.print("% | Fault: "); Serial.print(fault);
    Serial.print(" | Status: "); Serial.println(motorStatus);
}

// ============================================================
// SERIAL COMMANDS
// ============================================================

void readSerialCommands()
{
    if (!Serial.available())
    {
        return;
    }

    char command = Serial.read();

    if (command == 'd')
    {
        logMode = LOG_DEBUG;
        Serial.println("Switched to DEBUG mode");
    }
    else if (command == 'i')
    {
        logMode = LOG_INFO;
        Serial.println("Switched to INFO mode");
    }
    else if (command == 'c')
    {
        logMode = LOG_DATASET;
        Serial.println("Switched to DATASET mode");
        printDatasetHeader();
    }
}

// ============================================================
// SETUP
// ============================================================

void setup()
{
    Serial.begin(115200);
    delay(800);

    Serial.println();
    Serial.println("===== MOTORX - 4 Sensors =====");
    Serial.println("AI Model: Disabled");
    Serial.println("Dataset Features: Enabled");

    pinMode(LED_GREEN, OUTPUT);
    pinMode(LED_YELLOW, OUTPUT);
    pinMode(LED_RED, OUTPUT);
    pinMode(BUZZER, OUTPUT);

    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_RED, LOW);
    noTone(BUZZER);

    // Initialize OLED first so MOTORX appears immediately on power-up
    I2C_OLED.begin(OLED_SDA, OLED_SCL);
    oledOK = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
    Serial.println(oledOK ? "OLED OK" : "OLED NOT FOUND");

    if (oledOK)
    {
        oled.clearDisplay();
        oled.setTextColor(SSD1306_WHITE);
        oled.setTextSize(2);
        oled.setCursor(28, 18);
        oled.println("MOTORX");
        oled.setTextSize(1);
        oled.setCursor(32, 42);
        oled.println("Starting...");
        oled.display();
    }

    Serial.println("Test: GREEN");
    digitalWrite(LED_GREEN, HIGH); delay(1000); digitalWrite(LED_GREEN, LOW);

    Serial.println("Test: YELLOW");
    digitalWrite(LED_YELLOW, HIGH); delay(1000); digitalWrite(LED_YELLOW, LOW);

    Serial.println("Test: RED");
    digitalWrite(LED_RED, HIGH); delay(1000); digitalWrite(LED_RED, LOW);

    Serial.println("Test: BUZZER");
    tone(BUZZER, 2000); delay(500); noTone(BUZZER);

    Wire.begin(ADXL_SDA, ADXL_SCL);
    adxlOK = accel.begin(0x53) || accel.begin(0x1D);
    if (adxlOK)
    {
        accel.setRange(ADXL345_RANGE_2_G);
    }
    Serial.println(adxlOK ? "ADXL345 OK" : "ADXL345 NOT FOUND");

    tempSensor.begin();
    Serial.printf("DS18B20 found: %d\n", tempSensor.getDeviceCount());

    pinMode(IR_PIN, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(IR_PIN), onPulse, FALLING);
    lastMeasurementTime = millis();

    analogReadResolution(12);
    analogSetPinAttenuation(CURRENT_PIN, ADC_11db);
    calibrateCurrentSensor();

    if (oledOK)
    {
        oled.clearDisplay();
        oled.setTextColor(SSD1306_WHITE);
        oled.setTextSize(1);
        oled.setCursor(0, 6);  oled.println("MOTORX");
        oled.setCursor(0, 18); oled.println("Edge AI Based");
        oled.setCursor(0, 28); oled.println("Motor Health");
        oled.setCursor(0, 38); oled.println("Monitoring System");
        oled.setCursor(0, 50); oled.println("Ready...");
        oled.display();
    }

    delay(2500);

    fault = "STOPPED";
    motorStatus = "NORMAL";
    maintenance = "Healthy";
    setAlerts(motorStatus);
    displayData();

    Serial.println("==============================");
    Serial.println("MOTORX System Ready");
    Serial.println("Commands:");
    Serial.println("d = Debug");
    Serial.println("i = Info");
    Serial.println("c = Dataset");
    Serial.println("==============================");

    printDatasetHeader();
}

// ============================================================
// MAIN LOOP
// ============================================================

void loop()
{
    readSerialCommands();

    if (millis() - lastMeasurementTime >= 1000)
    {
        calculateRPM();
        readVibration();
        readCurrent();

        // Auto-zero current drift ONLY when motor is truly stopped (no RPM and no vibration)
        if (filteredRPM < RPM_MIN && vibrationStdDev < 0.15 && currentRMS < STALL_CUR_TH && currentRMS > 0)
        {
            zeroV = readV();
            currentRMS = 0;
            currentMean = 0;
            currentStdDev = 0;
        }

        readTemperature();

        detectedFault = getReason(
            vibrationStdDev,
            currentRMS,
            filteredRPM,
            temperatureC,
            tempOK
        );

        fault = confirmFault(detectedFault);
        calculateMotorHealth();

        motorStatus = getStatus(
            fault,
            vibrationStdDev,
            currentRMS,
            temperatureC,
            tempOK
        );

        if (motorStatus == "FAULT")
        {
            maintenance = "Immediate Maintenance Required";
        }
        else if (motorStatus == "WARNING")
        {
            maintenance = "Service Soon";
        }
        else
        {
            maintenance = "Healthy";
        }

        prepareFeatures();
        setAlerts(motorStatus);
        displayData();

        if (logMode == LOG_DEBUG)
        {
            printDebugData();
        }
        else if (logMode == LOG_INFO)
        {
            printInfo();
        }
        else if (logMode == LOG_DATASET)
        {
            printDatasetRow();
        }
    }

    delay(10);
}