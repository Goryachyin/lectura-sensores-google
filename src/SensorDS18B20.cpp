#include "SensorDS18B20.h"

SensorDS18B20Manager::SensorDS18B20Manager(uint8_t dataPin, uint8_t expectedSensors)
    : _dataPin(dataPin),
      _expectedSensors(expectedSensors > MAX_SENSORS ? MAX_SENSORS : expectedSensors),
      _detectedSensors(0),
      _oneWire(_dataPin),
      _sensors(&_oneWire),
      _conversionRequestedAt(0),
      _conversionPending(false) {
    for (uint8_t i = 0; i < MAX_SENSORS; ++i) {
        _detectedValid[i] = false;
        _addressValid[i] = false;
    }
}

void SensorDS18B20Manager::begin() {
    for (uint8_t i = 0; i < MAX_SENSORS; ++i) {
        _detectedValid[i] = false;
        // _addressValid[] NO se resetea aquí: puede haber sido configurado via
        // setExpectedAddress() antes de llamar a begin(). Solo se limpia en el constructor.
    }

    _sensors.begin();
    _sensors.setWaitForConversion(false);  // No bloqueante: el loop no se congela 750ms
    _detectedSensors = _sensors.getDeviceCount();

    Serial.printf("[DS18B20] Detectados: %u\n", _detectedSensors);
    if (_detectedSensors == 0) {
        Serial.println("[DS18B20] No se encontraron sensores en el bus 1-Wire.");
        return;
    }

    uint8_t toRegister = _detectedSensors < _expectedSensors ? _detectedSensors : _expectedSensors;
    for (uint8_t i = 0; i < toRegister; ++i) {
        if (_sensors.getAddress(_detectedAddresses[i], i)) {
            _detectedValid[i] = true;
            _sensors.setResolution(_detectedAddresses[i], 12);
            Serial.printf("[DS18B20] Detectado[%u] addr: %s\n", i, detectedAddressToString(i).c_str());
        }
    }

    // Si no hay mapeo predefinido, asigna por orden detectado para no romper compatibilidad.
    bool hasManualMapping = false;
    for (uint8_t i = 0; i < _expectedSensors; ++i) {
        if (_addressValid[i]) {
            hasManualMapping = true;
            break;
        }
    }

    if (!hasManualMapping) {
        for (uint8_t i = 0; i < toRegister; ++i) {
            if (_detectedValid[i]) {
                memcpy(_addresses[i], _detectedAddresses[i], ADDRESS_LENGTH);
                _addressValid[i] = true;
                Serial.printf("[DS18B20] Mapeo automatico slot[%u] -> %s\n", i, addressToString(i).c_str());
            }
        }
    } else {
        for (uint8_t logical = 0; logical < _expectedSensors; ++logical) {
            if (!_addressValid[logical]) {
                continue;
            }

            bool found = false;
            for (uint8_t detected = 0; detected < _detectedSensors && detected < MAX_SENSORS; ++detected) {
                if (_detectedValid[detected] && _sameAddress(_addresses[logical], _detectedAddresses[detected])) {
                    found = true;
                    break;
                }
            }

            if (found) {
                Serial.printf("[DS18B20] Slot[%u] confirmado en bus: %s\n", logical, addressToString(logical).c_str());
            } else {
                Serial.printf("[DS18B20] Slot[%u] NO encontrado en bus: %s\n", logical, addressToString(logical).c_str());
            }
        }
    }

    if (_detectedSensors < _expectedSensors) {
        Serial.printf("[DS18B20] Advertencia: esperados=%u, detectados=%u\n", _expectedSensors, _detectedSensors);
    }
}

void SensorDS18B20Manager::requestTemperatures() {
    _sensors.requestTemperatures();
    _conversionRequestedAt = millis();
    _conversionPending = true;
}

void SensorDS18B20Manager::recover() {
    Serial.println("[DS18B20] Iniciando recovery del bus OneWire...");
    for (uint8_t i = 0; i < MAX_SENSORS; ++i) {
        _detectedValid[i] = false;
    }
    _detectedSensors = 0;
    _conversionPending = false;

    _sensors.begin();
    _detectedSensors = _sensors.getDeviceCount();

    if (_detectedSensors == 0) {
        Serial.println("[DS18B20] Recovery: bus vacio, sin sensores.");
        return;
    }

    uint8_t toRegister = _detectedSensors < _expectedSensors ? _detectedSensors : _expectedSensors;
    for (uint8_t i = 0; i < toRegister; ++i) {
        if (_sensors.getAddress(_detectedAddresses[i], i)) {
            _detectedValid[i] = true;
        }
    }

    // Restaurar configuración que begin() dejó establecida originalmente
    _sensors.setWaitForConversion(false);
    for (uint8_t i = 0; i < toRegister; ++i) {
        if (_detectedValid[i]) {
            _sensors.setResolution(_detectedAddresses[i], 12);
        }
    }

    Serial.printf("[DS18B20] Recovery OK: %u sensores detectados.\n", _detectedSensors);
}

bool SensorDS18B20Manager::isConversionReady() const {
    if (!_conversionPending) return false;
    return (millis() - _conversionRequestedAt) >= CONVERSION_TIME_MS;
}

bool SensorDS18B20Manager::readCelsiusByIndex(uint8_t index, float& temperature) {
    if (index >= _expectedSensors) {
        return false;
    }

    float value = DEVICE_DISCONNECTED_C;
    if (_addressValid[index] && isMapped(index)) {
        value = _sensors.getTempC(_addresses[index]);
    } else if (index < _detectedSensors) {
        value = _sensors.getTempCByIndex(index);
    }

    if (value == DEVICE_DISCONNECTED_C) {
        return false;
    }
    // 85.0°C es el valor de power-on reset del DS18B20: no es temperatura real.
    // Fuera de rango físico del sensor (-55°C a 125°C) también se descarta.
    if (value == 85.0f || value < -55.0f || value > 125.0f) {
        return false;
    }

    temperature = value;
    return true;
}

bool SensorDS18B20Manager::setExpectedAddress(uint8_t logicalIndex, const uint8_t address[ADDRESS_LENGTH]) {
    if (logicalIndex >= _expectedSensors || address == nullptr) {
        return false;
    }

    memcpy(_addresses[logicalIndex], address, ADDRESS_LENGTH);
    _addressValid[logicalIndex] = true;
    return true;
}

bool SensorDS18B20Manager::isMapped(uint8_t logicalIndex) const {
    if (logicalIndex >= _expectedSensors || !_addressValid[logicalIndex]) {
        return false;
    }

    for (uint8_t detected = 0; detected < _detectedSensors && detected < MAX_SENSORS; ++detected) {
        if (_detectedValid[detected] && _sameAddress(_addresses[logicalIndex], _detectedAddresses[detected])) {
            return true;
        }
    }
    return false;
}

uint8_t SensorDS18B20Manager::detectedCount() const {
    return _detectedSensors;
}

String SensorDS18B20Manager::addressToString(uint8_t index) const {
    if (index >= _expectedSensors || !_addressValid[index]) {
        return "N/A";
    }

    return _addressToString(_addresses[index]);
}

String SensorDS18B20Manager::detectedAddressToString(uint8_t detectedIndex) const {
    if (detectedIndex >= _detectedSensors || detectedIndex >= MAX_SENSORS || !_detectedValid[detectedIndex]) {
        return "N/A";
    }

    return _addressToString(_detectedAddresses[detectedIndex]);
}

bool SensorDS18B20Manager::_sameAddress(const DeviceAddress a, const DeviceAddress b) const {
    for (uint8_t i = 0; i < ADDRESS_LENGTH; ++i) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

String SensorDS18B20Manager::_addressToString(const DeviceAddress address) const {
    char buffer[24] = {0};
    snprintf(buffer,
             sizeof(buffer),
             "%02X%02X%02X%02X%02X%02X%02X%02X",
             address[0],
             address[1],
             address[2],
             address[3],
             address[4],
             address[5],
             address[6],
             address[7]);
    return String(buffer);
}
