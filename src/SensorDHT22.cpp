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
        _sensors[i] = new DHT(_pins[i], DHT22);
        _sensors[i]->begin();
        Serial.printf("[DHT22] Sensor #%u inicializado en GPIO %u\n", i, _pins[i]);
    }
}

bool SensorDHT22Manager::readByIndex(uint8_t index, Reading& reading) const {
    if (index >= _sensorCount || _sensors[index] == nullptr) {
        return false;
    }

    float humidity = _sensors[index]->readHumidity();
    float tempC = _sensors[index]->readTemperature();

    if (isnan(humidity) || isnan(tempC)) {
        reading.valid = false;
        return false;
    }

    reading.temperature = tempC;
    reading.humidity = humidity;
    reading.valid = true;
    return true;
}

uint8_t SensorDHT22Manager::sensorCount() const {
    return _sensorCount;
}
