#include "SensorDHT22.h"

#include <math.h>

SensorDHT22Manager::SensorDHT22Manager(const uint8_t* pins, uint8_t sensorCount)
    : _sensorCount(sensorCount > MAX_SENSORS ? MAX_SENSORS : sensorCount) {
    for (uint8_t i = 0; i < MAX_SENSORS; ++i) {
        _pins[i] = 0;
        _sensors[i] = nullptr;
    }

    for (uint8_t i = 0; i < _sensorCount; ++i) {
        _pins[i] = pins[i];
    }
}

SensorDHT22Manager::~SensorDHT22Manager() {
    for (uint8_t i = 0; i < _sensorCount; ++i) {
        delete _sensors[i];
        _sensors[i] = nullptr;
    }
}

void SensorDHT22Manager::begin() {
    for (uint8_t i = 0; i < _sensorCount; ++i) {
        // Si ya existía una instancia previa (ej: llamada doble a begin()),
        // se libera antes de reasignar para evitar memory leak.
        if (_sensors[i] != nullptr) {
            delete _sensors[i];
            _sensors[i] = nullptr;
        }
        _sensors[i] = new DHT(_pins[i], DHT22);
        _sensors[i]->begin();
        Serial.printf("[DHT22] Sensor #%u inicializado en GPIO %u\n", i, _pins[i]);
    }
}

bool SensorDHT22Manager::readByIndex(uint8_t index, Reading& reading) const {
    if (index >= _sensorCount || _sensors[index] == nullptr) {
        return false;
    }

    // Hasta 3 intentos. DHT22 necesita mínimo 2s entre lecturas;
    // el primer intento no lleva delay porque el ciclo ya tarda 30s.
    static const uint8_t MAX_RETRIES = 3;
    for (uint8_t attempt = 0; attempt < MAX_RETRIES; ++attempt) {
        if (attempt > 0) {
            delay(2200);  // Espera obligatoria entre lecturas DHT22
        }

        float humidity = _sensors[index]->readHumidity();
        float tempC    = _sensors[index]->readTemperature();

        // Validación: descarta NaN y valores fuera del rango físico del DHT22
        if (!isnan(humidity) && !isnan(tempC) &&
            tempC >= -40.0f && tempC <= 80.0f &&
            humidity >= 0.0f && humidity <= 100.0f) {
            reading.temperature = tempC;
            reading.humidity    = humidity;
            reading.valid       = true;
            return true;
        }

        Serial.printf("[DHT22] Sensor %u intento %u fallido\n", index, attempt + 1);
    }

    reading.valid = false;
    return false;
}

uint8_t SensorDHT22Manager::sensorCount() const {
    return _sensorCount;
}
