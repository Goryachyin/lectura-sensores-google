#pragma once

#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>

class SensorDS18B20Manager {
public:
    static const uint8_t MAX_SENSORS = 4;
    static const uint8_t ADDRESS_LENGTH = 8;

    SensorDS18B20Manager(uint8_t dataPin, uint8_t expectedSensors);

    void begin();
    void recover();   // Reinicializa el bus si todos los sensores fallan
    void requestTemperatures();
    bool isConversionReady() const;
    bool readCelsiusByIndex(uint8_t index, float& temperature);
    bool setExpectedAddress(uint8_t logicalIndex, const uint8_t address[ADDRESS_LENGTH]);
    bool isMapped(uint8_t logicalIndex) const;
    uint8_t detectedCount() const;
    String addressToString(uint8_t index) const;
    String detectedAddressToString(uint8_t detectedIndex) const;

private:
    uint8_t _dataPin;
    uint8_t _expectedSensors;
    uint8_t _detectedSensors;

    OneWire _oneWire;
    DallasTemperature _sensors;
    DeviceAddress _detectedAddresses[MAX_SENSORS];
    bool _detectedValid[MAX_SENSORS];

    DeviceAddress _addresses[MAX_SENSORS];
    bool _addressValid[MAX_SENSORS];

    // Conversión asíncrona: evita bloquear el loop 750ms
    unsigned long _conversionRequestedAt;
    bool _conversionPending;
    static const uint16_t CONVERSION_TIME_MS = 760;

    bool _sameAddress(const DeviceAddress a, const DeviceAddress b) const;
    String _addressToString(const DeviceAddress address) const;
};
