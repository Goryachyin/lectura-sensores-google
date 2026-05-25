#include <Arduino.h>
#include <WiFi.h>
#include "WiFiManager.h"
#include "SensorDS18B20.h"
#include "SensorDHT22.h"
#include "SheetsLogger.h"

// ─── Instancias globales ──────────────────────────────────────────────────────
WiFiManager wifiManager("SensorTemp-Config", "sensor1234");

// ─── Google Sheets ────────────────────────────────────────────────────────────
const char* SHEETS_URL = "https://script.google.com/macros/s/AKfycbwIiHppgzQFgSu7GhMM7v8LDBAVd3WbczTOLOy-WlRm_k5KpRHNaP_VMkGX3x0WZ-tk/exec";
SheetsLogger sheetsLogger(SHEETS_URL);

const uint8_t DS18B20_PIN = 4;
const uint8_t DHT22_PINS[] = {25, 26, 27};

SensorDS18B20Manager ds18b20(DS18B20_PIN, 4);
SensorDHT22Manager dht22(DHT22_PINS, 3);

unsigned long lastReadMs = 0;
const unsigned long READ_INTERVAL_MS = 30000;

enum DsSlot : uint8_t {
    DS_SUPERIOR_FRENTE = 0,
    DS_SUPERIOR_TRASERA = 1,
    DS_INFERIOR_FRENTE = 2,
    DS_INFERIOR_TRASERA = 3,
};

const char* DS_SLOT_NAMES[] = {
    "superior_frente",
    "superior_trasera",
    "inferior_frente",
    "inferior_trasera",
};

// ─── Setup ────────────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n[Boot] Iniciando SensorTemp ESP32...");

    wifiManager.begin();

    if (wifiManager.isConnected()) {
        ds18b20.begin();
        dht22.begin();

        Serial.println("[DS18B20] Mapeo logico configurado:");
        for (uint8_t i = 0; i < 4; ++i) {
            Serial.printf("  slot[%u] %s -> %s\n", i, DS_SLOT_NAMES[i], ds18b20.addressToString(i).c_str());
        }

        Serial.println("[OK] Sistema listo.");
    }
}

// ─── Loop ─────────────────────────────────────────────────────────────────────
void loop() {
    if (!wifiManager.isConnected()) {
        wifiManager.handlePortal();
    } else {
        unsigned long now = millis();
        if (now - lastReadMs >= READ_INTERVAL_MS) {
            lastReadMs = now;

            // ── DS18B20 ───────────────────────────────────────────────────
            float dsTemp[4]  = {};
            bool  dsValid[4] = {};
            ds18b20.requestTemperatures();
            Serial.println("[Lectura] DS18B20");
            for (uint8_t i = 0; i < 4; ++i) {
                dsValid[i] = ds18b20.readCelsiusByIndex(i, dsTemp[i]);
                if (dsValid[i]) {
                    Serial.printf("  DS[%u] (%s) = %.2f C\n", i, DS_SLOT_NAMES[i], dsTemp[i]);
                } else {
                    Serial.printf("  DS[%u] (%s) = N/A\n", i, DS_SLOT_NAMES[i]);
                }
            }

            // ── DHT22 ─────────────────────────────────────────────────────
            SensorDHT22Manager::Reading dhtReadings[3] = {};
            Serial.println("[Lectura] DHT22");
            for (uint8_t i = 0; i < dht22.sensorCount(); ++i) {
                dht22.readByIndex(i, dhtReadings[i]);
                if (dhtReadings[i].valid) {
                    Serial.printf("  DHT[%u] = %.2f C | %.2f %%\n", i, dhtReadings[i].temperature, dhtReadings[i].humidity);
                } else {
                    Serial.printf("  DHT[%u] = N/A\n", i);
                }
            }

            // ── Enviar a Google Sheets ────────────────────────────────────
            sheetsLogger.send(dsTemp, dsValid, dhtReadings, (int8_t)WiFi.RSSI());
        }
    }
}
