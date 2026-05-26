#pragma once

#include <Arduino.h>
#include "SensorDHT22.h"

class SheetsLogger {
public:
    SheetsLogger(const char* url);

    // Envía una fila completa a Google Sheets vía Apps Script.
    // ds[4]      : temperaturas DS18B20 en °C
    // dsValid[4] : true si la lectura es válida
    // dht[3]     : lecturas DHT22 (temp, hum, valid)
    // rssi       : señal WiFi en dBm
    // status     : "OK", "DS_ERR", "DHT_ERR" o "DS_ERR_DHT_ERR"
    // uptime_s   : segundos desde el último boot (millis()/1000)
    // Retorna true si el servidor respondió 200.
    bool send(const float ds[4], const bool dsValid[4],
              const SensorDHT22Manager::Reading dht[3], int8_t rssi,
              const char* status, uint32_t uptime_s);

private:
    const char* _url;
};
