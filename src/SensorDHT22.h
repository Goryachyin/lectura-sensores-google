#pragma once

#include <Arduino.h>
#include <DHT.h>

class SensorDHT22Manager {
public:
    static const uint8_t MAX_SENSORS = 3;

    struct Reading {
        float temperature;
        float humidity;
        bool valid;
    };

    SensorDHT22Manager(const uint8_t* pins, uint8_t sensorCount);
    ~SensorDHT22Manager();

    void begin();
    bool readByIndex(uint8_t index, Reading& reading) const;
    uint8_t sensorCount() const;

private:
    uint8_t _pins[MAX_SENSORS];
    uint8_t _sensorCount;
    DHT* _sensors[MAX_SENSORS];
};
