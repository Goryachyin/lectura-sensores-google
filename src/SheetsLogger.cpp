#include "SheetsLogger.h"

#include <WiFiClientSecure.h>
#include <HTTPClient.h>

SheetsLogger::SheetsLogger(const char* url)
    : _url(url) {}

bool SheetsLogger::send(const float ds[4], const bool dsValid[4],
                        const SensorDHT22Manager::Reading dht[3], int8_t rssi) {

    // Cliente HTTPS sin verificación de certificado (uso LAN/IoT prototipo)
    WiFiClientSecure client;
    client.setInsecure();

    // ── Construir URL con parámetros GET ─────────────────────────────────────
    String url = String(_url) + "?";

    for (uint8_t i = 0; i < 4; ++i) {
        url += "ds" + String(i) + "=" + (dsValid[i] ? String(ds[i], 2) : "null") + "&";
    }

    for (uint8_t i = 0; i < 3; ++i) {
        url += "dht" + String(i) + "_temp=" + (dht[i].valid ? String(dht[i].temperature, 2) : "null") + "&";
        url += "dht" + String(i) + "_hum="  + (dht[i].valid ? String(dht[i].humidity,    2) : "null") + "&";
    }

    url += "rssi=" + String(rssi);

    Serial.printf("[Sheets] GET -> %s\n", url.c_str());

    // GET sigue redirects sin perder datos (sin body que conservar)
    HTTPClient http;
    http.begin(client, url);
    http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);

    int httpCode = http.GET();
    String response = http.getString();
    http.end();

    if (httpCode == 200) {
        Serial.printf("[Sheets] OK | resp: %s\n", response.c_str());
        return true;
    }

    Serial.printf("[Sheets] Error HTTP %d | resp: %s\n", httpCode, response.c_str());
    return false;
}
