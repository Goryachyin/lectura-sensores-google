#include <Arduino.h>
#include <WiFi.h>
#include "WiFiManager.h"
#include "SensorDS18B20.h"
#include "SensorDHT22.h"
#include "SheetsLogger.h"

// ─── Instancias globales ──────────────────────────────────────────────────────
WiFiManager wifiManager("SensorTemp-Config", "sensor1234");

// ─── Google Sheets ────────────────────────────────────────────────────────────
const char* SHEETS_URL = "https://script.google.com/macros/s/AKfycbzK7ChSQXi0AXdeyZ4s8vjXIbEfoogRU04_6DGnHe90J0iNmc-uvLRHC-FZLpBDTJTM/exec";

SheetsLogger sheetsLogger(SHEETS_URL);

const uint8_t DS18B20_PIN = 4;
const uint8_t DHT22_PINS[] = {25, 26, 27};

SensorDS18B20Manager ds18b20(DS18B20_PIN, 4);
SensorDHT22Manager dht22(DHT22_PINS, 3);

unsigned long lastReadMs = 0;
const unsigned long READ_INTERVAL_MS = 30000;  // 30s para pruebas
//const unsigned long READ_INTERVAL_MS = 10UL * 60UL * 1000UL;  // 10 minutos

// Estados para la máquina de conversión DS18B20 no bloqueante
enum class DsConvState : uint8_t { IDLE, WAITING };
static DsConvState dsConvState = DsConvState::IDLE;

// Contador de ciclos consecutivos sin ningún DS18B20 válido → dispara recovery
static uint8_t dsFailCount = 0;
static const uint8_t DS_FAIL_THRESHOLD = 3;

// Monitor de heap: se loguea cada HEAP_LOG_EVERY ciclos (3 ciclos × 10min = ~30 min)
static uint16_t heapLogCounter = 0;
static const uint16_t HEAP_LOG_EVERY = 3;
static const uint32_t HEAP_MIN_SAFE  = 20000;  // Reinicio controlado si cae de 20KB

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

    // ─── Mapeo fijo de sensores DS18B20 (identificado por prueba de temperatura) ──
    // superior_frente  → 2817308700A019F4  (estable en prueba, zona superior delantera)
    // superior_trasera → 28BAEC8700535708  (bajó en prueba, zona superior trasera)
    // inferior_frente  → 28C15487003A2D77  (subió en prueba, zona inferior delantera)
    // inferior_trasera → 28EB608700162767  (estable en prueba, zona inferior trasera)
    static const uint8_t ADDR_SUP_FRENTE[]  = { 0x28, 0x17, 0x30, 0x87, 0x00, 0xA0, 0x19, 0xF4 };
    static const uint8_t ADDR_SUP_TRASERA[] = { 0x28, 0xBA, 0xEC, 0x87, 0x00, 0x53, 0x57, 0x08 };
    static const uint8_t ADDR_INF_FRENTE[]  = { 0x28, 0xC1, 0x54, 0x87, 0x00, 0x3A, 0x2D, 0x77 };
    static const uint8_t ADDR_INF_TRASERA[] = { 0x28, 0xEB, 0x60, 0x87, 0x00, 0x16, 0x27, 0x67 };
    ds18b20.setExpectedAddress(DS_SUPERIOR_FRENTE,  ADDR_SUP_FRENTE);
    ds18b20.setExpectedAddress(DS_SUPERIOR_TRASERA, ADDR_SUP_TRASERA);
    ds18b20.setExpectedAddress(DS_INFERIOR_FRENTE,  ADDR_INF_FRENTE);
    ds18b20.setExpectedAddress(DS_INFERIOR_TRASERA, ADDR_INF_TRASERA);

    // Los sensores se inicializan siempre, independientemente de si hay WiFi.
    // Esto permite lecturas locales y recovery aunque el WiFi falle en el boot.
    ds18b20.begin();
    dht22.begin();

    Serial.println("[DS18B20] Mapeo logico configurado:");
    for (uint8_t i = 0; i < 4; ++i) {
        Serial.printf("  slot[%u] %s -> %s\n", i, DS_SLOT_NAMES[i], ds18b20.addressToString(i).c_str());
    }

    wifiManager.begin();

    Serial.println("[OK] Sistema listo.");
}

// ─── Loop ─────────────────────────────────────────────────────────────────────
void loop() {
    // Estado 1: Portal AP activo → solo atender portal hasta que el usuario configure.
    if (wifiManager.isInAPMode()) {
        wifiManager.handlePortal();
        delay(1);  // Cede al planificador FreeRTOS para que el idleTask alimente el TWDT
        return;
    }

    // Estado 2: Modo STA — verificar conexión y reconectar si cayó.
    if (!wifiManager.checkAndReconnect()) {
        // WiFi caído y reconexión fallida en este intento.
        // Esperar antes del próximo reintento sin entrar al portal AP.
        delay(5000);
        return;
    }

    // Estado 3: Conectado — ciclo normal de lectura y envío.
    unsigned long now = millis();

    // ── Paso 1: Disparar conversión DS18B20 al inicio del intervalo ──────────
    if (dsConvState == DsConvState::IDLE && now - lastReadMs >= READ_INTERVAL_MS) {
        lastReadMs = now;
        ds18b20.requestTemperatures();  // No bloqueante: regresa en <1ms
        dsConvState = DsConvState::WAITING;
    }

    // ── Paso 2: Leer cuando la conversión esté lista (~760ms después) ─────────
    // Yield obligatorio: sin esto el loopTask nunca cede y el idleTask de Core 1
    // muere de hambre, disparando el Task Watchdog Timer (TWDT, timeout = 5s).
    // Con delay(1) el loop corre a ~1000 Hz en reposo: suficiente resolución
    // temporal para la máquina de estados DS18B20 y el portal AP.
    delay(1);

    if (dsConvState == DsConvState::WAITING && ds18b20.isConversionReady()) {
        dsConvState = DsConvState::IDLE;

        // ── DS18B20 ───────────────────────────────────────────────────────
        float dsTemp[4]  = {};
        bool  dsValid[4] = {};
        Serial.println("[Lectura] DS18B20");
        bool anyDsValid = false;
        for (uint8_t i = 0; i < 4; ++i) {
            dsValid[i] = ds18b20.readCelsiusByIndex(i, dsTemp[i]);
            if (dsValid[i]) {
                anyDsValid = true;
                Serial.printf("  DS[%u] (%s) = %.2f C\n", i, DS_SLOT_NAMES[i], dsTemp[i]);
            } else {
                Serial.printf("  DS[%u] (%s) = N/A\n", i, DS_SLOT_NAMES[i]);
            }
        }

        // Recovery automático si todos los sensores fallan N ciclos seguidos
        if (!anyDsValid) {
            if (++dsFailCount >= DS_FAIL_THRESHOLD) {
                ds18b20.recover();
                dsConvState = DsConvState::IDLE;  // Bug #3: resetear state machine
                dsFailCount = 0;
            }
        } else {
            dsFailCount = 0;
        }

        // ── DHT22 ─────────────────────────────────────────────────────────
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

        // ── Monitor de heap ───────────────────────────────────────────────
        if (++heapLogCounter >= HEAP_LOG_EVERY) {
            heapLogCounter = 0;
            uint32_t freeHeap    = ESP.getFreeHeap();
            uint32_t minFreeHeap = ESP.getMinFreeHeap();
            uint32_t maxBlock    = ESP.getMaxAllocHeap();
            Serial.printf("[HEAP] Libre: %lu B | Min historico: %lu B | Bloque max: %lu B\n",
                          freeHeap, minFreeHeap, maxBlock);
            if (freeHeap < HEAP_MIN_SAFE) {
                Serial.println("[HEAP] CRITICO: heap insuficiente. Reiniciando...");
                delay(500);
                ESP.restart();
            }
        }

        // ── Construir campo status ────────────────────────────────────────
        bool dsOk  = true;
        bool dhtOk = true;
        for (uint8_t i = 0; i < 4; ++i) if (!dsValid[i])          dsOk  = false;
        for (uint8_t i = 0; i < 3; ++i) if (!dhtReadings[i].valid) dhtOk = false;

        const char* status;
        if      ( dsOk &&  dhtOk) status = "OK";
        else if (!dsOk &&  dhtOk) status = "DS_ERR";
        else if ( dsOk && !dhtOk) status = "DHT_ERR";
        else                      status = "DS_ERR_DHT_ERR";

        uint32_t uptime_s = millis() / 1000UL;

        // ── Enviar a Google Sheets ────────────────────────────────────────
        sheetsLogger.send(dsTemp, dsValid, dhtReadings, (int8_t)WiFi.RSSI(),
                          status, uptime_s);
    }
}
