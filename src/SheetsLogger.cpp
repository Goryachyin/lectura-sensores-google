#include "SheetsLogger.h"

#include <WiFiClientSecure.h>
#include <HTTPClient.h>

SheetsLogger::SheetsLogger(const char* url)
    : _url(url) {}

bool SheetsLogger::send(const float ds[4], const bool dsValid[4],
                        const SensorDHT22Manager::Reading dht[3], int8_t rssi,
                        const char* status, uint32_t uptime_s) {

    // Buffer estático: cero allocaciones dinámicas en el heap.
    // Tamaño calculado: URL base (~120) + 4×ds (~60) + 3×dht (~120) + rssi (~12)
    //                   + status (~22) + uptime_s (~22) = ~356
    static char urlBuf[512];
    int pos = snprintf(urlBuf, sizeof(urlBuf), "%s?", _url);

    for (uint8_t i = 0; i < 4 && pos < (int)sizeof(urlBuf) - 32; ++i) {
        if (dsValid[i]) {
            pos += snprintf(urlBuf + pos, sizeof(urlBuf) - pos,
                            "ds%u=%.2f&", i, ds[i]);
        } else {
            pos += snprintf(urlBuf + pos, sizeof(urlBuf) - pos,
                            "ds%u=null&", i);
        }
    }

    for (uint8_t i = 0; i < 3 && pos < (int)sizeof(urlBuf) - 48; ++i) {
        if (dht[i].valid) {
            pos += snprintf(urlBuf + pos, sizeof(urlBuf) - pos,
                            "dht%u_temp=%.2f&dht%u_hum=%.2f&",
                            i, dht[i].temperature, i, dht[i].humidity);
        } else {
            pos += snprintf(urlBuf + pos, sizeof(urlBuf) - pos,
                            "dht%u_temp=null&dht%u_hum=null&", i, i);
        }
    }

    snprintf(urlBuf + pos, sizeof(urlBuf) - pos,
             "rssi=%d&status=%s&uptime_s=%lu", rssi, status, (unsigned long)uptime_s);

    // Solo se loguea la longitud, no la URL completa (contiene el script ID)
    Serial.printf("[Sheets] Enviando %u bytes -> Google Sheets\n", (unsigned)strlen(urlBuf));

    // WiFiClientSecure estático: se construye una sola vez y persiste entre llamadas.
    // Elimina el ciclo alloc/free del contexto mbedTLS (~10-15 KB) cada 30s.
    // http.end() cierra la conexión TCP pero el objeto cliente queda reutilizable.
    static WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.begin(client, urlBuf);
    http.setTimeout(8000);           // 8s máximo total (TCP + respuesta)
    http.setConnectTimeout(4000);    // 4s para establecer la conexión TCP/TLS
    http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);

    int httpCode = http.GET();

    // Leer respuesta con buffer fijo.
    // getSize() devuelve -1 en chunked transfer (Apps Script siempre usa chunked),
    // así que se lee el stream directamente sin depender del Content-Length.
    static char respBuf[128];
    respBuf[0] = '\0';
    WiFiClient* stream = http.getStreamPtr();
    if (stream != nullptr) {
        int len = stream->readBytes(respBuf, sizeof(respBuf) - 1);
        respBuf[len] = '\0';
    }
    http.end();

    if (httpCode == 200) {
        Serial.printf("[Sheets] OK | %.80s\n", respBuf);
        return true;
    }

    Serial.printf("[Sheets] Error HTTP %d | %.80s\n", httpCode, respBuf);
    return false;
}
