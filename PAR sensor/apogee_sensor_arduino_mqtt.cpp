// https://www.apogeeinstruments.com/sq-420-smart-original-quantum-sensor-usb-output/
// https://www.apogeeinstruments.com/apogee-usb-sensors-and-linux/
#include <Arduino.h>
#include <EspUsbHost.h> // Ensure version 2.x is installed via the IDE Library Manager
#include <WiFi.h>
#include <ArduinoHA.h>  // Home Assistant Integration handles MQTT internally

// --- Wi-Fi & MQTT Credentials (Fill in your details) ---
const char* ssid = "XXX";
const char* password = "XXX";
const char* brokerIp = "XXX";
const char* mqttUser = "XXX";
const char* mqttPass = "XXX";

// --- USB Sensor Command Mappings ---
const uint8_t GET_VOLT[]          = {0x55, 0x21};
const uint8_t READ_CALIBRATION[]  = {0x83, 0x21};
const uint8_t READ_SERIAL_NUM[]   = {0x87, 0x21};

// Global buffer variables for reading packages (Explicitly 64-byte array)
uint8_t incomingBuffer[64];
float sensorOffset = 0.0f;
float sensorMultiplier = 0.0f;
bool sensorIsHandshaked = false;

// --- Network and Home Assistant Objects ---
WiFiClient wifiClient;

// Define device metadata first (Required by ArduinoHA)
HADevice device("ESP32S3_PAR_Sensor");

// Pass the base network client and device configuration to the broker
HAMqtt haMqtt(wifiClient, device);

// Define the sensor entity for Home Assistant
HASensor parSensor("quantum_flux_density"); 

EspUsbHost usbHost;
EspUsbHostCdcSerial CdcSerial(usbHost);

// Timers for non-blocking network connection management
unsigned long lastNetworkCheck = 0;
const unsigned long networkCheckInterval = 10000; // Check connections every 10 seconds

float bytesToFloat(int startIdx) {
    float result;
    memcpy(&result, &incomingBuffer[startIdx], 4);
    return result;
}

bool sendCommandAndWait(const uint8_t* cmd, size_t cmdLen, int expectedBytes) {
    while (CdcSerial.available()) { CdcSerial.read(); }
    memset(incomingBuffer, 0, sizeof(incomingBuffer));

    CdcSerial.write(cmd, cmdLen);
    CdcSerial.flush(); 

    int bytesRead = 0;
    int timeout = 0;

    while (bytesRead < expectedBytes && timeout < 50) {
        if (CdcSerial.available()) {
            incomingBuffer[bytesRead++] = CdcSerial.read();
        } else {
            delay(10);
            timeout++;
        }
    }
    return (bytesRead >= expectedBytes);
}

void runSensorHandshake() {
    Serial.println(F("Querying USB device calibration parameters..."));
    
    if (sendCommandAndWait(READ_CALIBRATION, 2, 5)) {
        sensorMultiplier = bytesToFloat(1); 
        Serial.print(F("Retrieved Multiplier: ")); Serial.println(sensorMultiplier, 6);
    } else {
        Serial.println(F("Handshake Timeout: Multiplier frame dropped."));
        return;
    }

    if (sendCommandAndWait(READ_SERIAL_NUM, 2, 4)) { 
        sensorOffset = bytesToFloat(0);
        Serial.print(F("Retrieved Offset: ")); Serial.println(sensorOffset, 6);
        sensorIsHandshaked = true;
        Serial.println(F("--- USB Sensor Successfully Connected & Calibrated ---"));
    } else {
        Serial.println(F("Handshake Timeout: Offset frame dropped."));
    }
}

// Non-blocking Network Management Layer
void maintainNetworkConnections() {
    unsigned long currentMillis = millis();
    if (currentMillis - lastNetworkCheck < networkCheckInterval) {
        return; 
    }
    lastNetworkCheck = currentMillis;

    // Maintain Wi-Fi Link
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println(F("Wi-Fi disconnected! Initiating background reconnect..."));
        WiFi.disconnect();
        WiFi.begin(ssid, password);
    }
}

void setup() {
    Serial.begin(115200);
    delay(2000);
    Serial.println(F("--- Starting ESP32-S3 USB Host Environment ---"));

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);
    Serial.print("Connecting to Wi-Fi");
    
    int connectionTimeout = 0;
    while (WiFi.status() != WL_CONNECTED && connectionTimeout < 20) {
        delay(500);
        Serial.print(".");
        connectionTimeout++;
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\nWi-Fi Connected!");
    } else {
        Serial.println("\nWi-Fi startup connection timed out. Will retry in background loop.");
    }

    // Configure Home Assistant Device properties
    device.setName("ESP32-S3 + Apogee SQ420 Quantum PAR Sensor");
    device.setSoftwareVersion("1.0.0");
    device.setManufacturer("Espressif / Apogee");
    device.setModel("ESP32-S3 / SQ420");
    
    parSensor.setName("PAR sensor");
    parSensor.setUnitOfMeasurement("µmol/m²/s");
    parSensor.setIcon("mdi:lightbulb-sun"); 

    // Connect directly to the MQTT broker using ArduinoHA parameters
    haMqtt.begin(brokerIp, 1883, mqttUser, mqttPass);

    // Initialize USB Host Layer
    usbHost.begin();
    CdcSerial.begin(115200); 
    Serial.println(F("OTG USB Controller Live. Checking for attached hardware..."));
}

void loop() {
    maintainNetworkConnections();
    
    // Process internal Home Assistant MQTT heartbeats if Wi-Fi is up
    if (WiFi.status() == WL_CONNECTED) {
        haMqtt.loop();
    }

    // Check USB Handshake Status
    if (!sensorIsHandshaked) {
        if (CdcSerial.connected()) { 
            runSensorHandshake();
        } else {
            Serial.println(F("Waiting for sensor connection signature on the Native USB port..."));
            delay(1000);
        }
        return;
    }

    // Measure and sample data across a 1-second window
    float totalVoltage = 0.0f;
    int successfulSamples = 0;

    for (int i = 0; i < 5; i++) {
        if (sendCommandAndWait(GET_VOLT, 2, 5)) {
            float voltageReading = bytesToFloat(1); 
            totalVoltage += voltageReading;
            successfulSamples++;
        }
        delay(200); 
    }

    if (successfulSamples > 0) {
        float avgVoltage = totalVoltage / successfulSamples;
        float micromoles = (avgVoltage - sensorOffset) * sensorMultiplier * 1000.0f;
        if (micromoles < 0.0f) micromoles = 0.0f;

        Serial.print(F("Quantum Flux Density (PAR): "));
        Serial.print(micromoles, 2);
        Serial.println(F(" umol/m²/s"));

        // Only push data to Home Assistant if Wi-Fi is online
        if (WiFi.status() == WL_CONNECTED) {
            // Fix: Allocated proper 16-character string buffer size to avoid crashes
            char strBuffer[16];
            dtostrf(micromoles, 4, 2, strBuffer);
            parSensor.setValue(strBuffer);
        }
    } else {
        Serial.println(F("Warning: Link broken. Resetting tracking layers..."));
        sensorIsHandshaked = false;
    }

    delay(5000); 
}