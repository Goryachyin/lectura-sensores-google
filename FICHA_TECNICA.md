# Ficha Técnica — SensorTemp ESP32

**Versión de firmware:** 2.0  
**Repositorio:** `Goryachyin/lectura-sensores-google`  
**Rama:** `main`  
**Fecha:** Mayo 2026

---

## 1. Identificación del Sistema

| Campo | Valor |
|---|---|
| Nombre del sistema | SensorTemp ESP32 |
| Propósito | Monitoreo ambiental de temperatura y humedad con registro remoto en Google Sheets |
| Tipo de operación | Continua 24/7 |
| Plataforma de desarrollo | PlatformIO + Arduino Framework |
| Repositorio | `Goryachyin/lectura-sensores-google` |

---

## 2. Hardware

### Microcontrolador

| Parámetro | Valor |
|---|---|
| MCU | ESP32 (Xtensa LX6 dual-core, 240 MHz) |
| Board target | `esp32dev` |
| RAM disponible (en uso) | 327.680 bytes total — 14,8 % utilizada (48.644 bytes) |
| Flash disponible (en uso) | 1.310.720 bytes total — 73,9 % utilizada (968.669 bytes) |
| Loop task stack | 16.384 bytes (ampliado desde 8.192 por defecto) |
| Umbral mínimo de heap seguro | 20.000 bytes (reinicio controlado si cae por debajo) |

### Sensores conectados

| Sensor | Tipo | GPIO | Cantidad | Alimentación |
|---|---|---|---|---|
| DS18B20 | Temperatura (OneWire) | GPIO 4 | 4 | 3,3V / 5V |
| DHT22 | Temperatura + Humedad | GPIO 25, 26, 27 | 3 (uno por pin) | 3,3V / 5V |

### Cableado DS18B20

| Parámetro | Valor |
|---|---|
| Resistencia pull-up | 2 kΩ (entre DATA y VCC) |
| Longitud estimada de cable | ~4 metros |
| Resolución configurada | 12 bits (0,0625 °C) |
| Tiempo de conversión | 760 ms |

### Entradas de alimentación (placa de expansión)

| Puerto | Tensión | Uso recomendado |
|---|---|---|
| USB-C | 5V | Cargador estándar 5V 2A (recomendado para 24/7) |
| Micro-USB | 5V | Alternativa 24/7 |
| Barrel jack | 7–12V | Eliminador externo (testing); riesgo térmico en operación continua con 9V |

---

## 3. Software y Firmware

### Arquitectura

| Aspecto | Detalle |
|---|---|
| Paradigma | Orientado a Objetos — una clase por módulo |
| Estructura de archivos | `src/` con un `.h` y `.cpp` por clase |
| Patrón de ejecución | Máquina de estados en `loop()` de un solo hilo (Arduino loop task) |
| FreeRTOS explícito | No — el planificador RTOS subyacente corre pero no se crean tasks adicionales |

### Módulos / Clases

| Clase | Archivo | Responsabilidad |
|---|---|---|
| `WiFiManager` | `WiFiManager.h/.cpp` | Conexión STA, portal AP captive, NVS, reconexión |
| `SensorDS18B20Manager` | `SensorDS18B20.h/.cpp` | Bus OneWire, 4× DS18B20, mapeo lógico de slots |
| `SensorDHT22Manager` | `SensorDHT22.h/.cpp` | 3× DHT22 con reintentos y validación de rango |
| `SheetsLogger` | `SheetsLogger.h/.cpp` | HTTPS GET a Google Apps Script |

### Dependencias (bibliotecas)

| Biblioteca | Versión | Función |
|---|---|---|
| `milesburton/DallasTemperature` | ^3.11.0 | Driver DS18B20 |
| `paulstoffregen/OneWire` | ^2.3.8 | Bus 1-Wire |
| `adafruit/DHT sensor library` | ^1.4.6 | Driver DHT22 |
| `adafruit/Adafruit Unified Sensor` | ^1.1.15 | Capa de abstracción de sensor Adafruit |
| `bblanchon/ArduinoJson` | ^7.0.0 | Serialización JSON |
| `WiFi`, `WebServer`, `DNSServer`, `Preferences`, `WiFiClientSecure`, `HTTPClient` | ESP32 core | Conectividad y almacenamiento NVS |

---

## 4. Comunicación y Conectividad

### WiFi

| Parámetro | Valor |
|---|---|
| Modo STA | Conexión a red existente con credenciales guardadas en NVS (flash no volátil) |
| Modo AP (configuración) | SSID: `SensorTemp-Config` · Pass: `sensor1234` |
| IP del portal AP | 192.168.4.1 |
| Debounce de reconexión | 3.000 ms — cortes breves los maneja el stack WiFi automáticamente |
| Tiempo máximo de reconexión | 20 intentos × 500 ms = 10 s |
| `WiFi.setAutoReconnect` | Habilitado explícitamente |

### Envío de datos

| Parámetro | Valor |
|---|---|
| Destino | Google Apps Script (endpoint HTTPS) |
| Método HTTP | GET con parámetros en query string |
| Protocolo | HTTPS (TLS, certificado no verificado — `setInsecure()`) |
| Timeout de conexión | 4.000 ms |
| Timeout de respuesta | 8.000 ms |
| Redirecciones | Seguimiento forzado (`HTTPC_FORCE_FOLLOW_REDIRECTS`) |
| Buffer URL | `static char urlBuf[512]` — sin asignación heap dinámica |
| `WiFiClientSecure` | `static` — reutilizado entre envíos para evitar alloc/free de mbedTLS |

---

## 5. Parámetros de Operación

| Parámetro | Producción | Pruebas |
|---|---|---|
| Intervalo de lectura/envío | 10 minutos | 30 segundos |
| Registro de heap | Cada 3 ciclos (≈ 30 min) | Cada 3 ciclos (≈ 90 s) |
| Umbral de fallos DS18B20 consecutivos | 3 ciclos | 3 ciclos |
| Tiempo de conversión DS18B20 | 760 ms (no bloqueante) | 760 ms |
| Retries por lectura DHT22 | 3 intentos | 3 intentos |
| Pausa entre retries DHT22 | 2.200 ms | 2.200 ms |

---

## 6. Slots Lógicos DS18B20

| Índice (slot) | Nombre lógico | Descripción de ubicación |
|---|---|---|
| 0 | `superior_frente` | Zona superior delantera |
| 1 | `superior_trasera` | Zona superior trasera |
| 2 | `inferior_frente` | Zona inferior delantera |
| 3 | `inferior_trasera` | Zona inferior trasera |

---

## 7. Validación de Lecturas

### DS18B20

| Condición descartada | Razón |
|---|---|
| `DEVICE_DISCONNECTED_C` | Sensor desconectado físicamente |
| `85,0 °C` exacto | Valor de power-on reset del sensor |
| `< −55 °C` | Fuera de especificación del sensor |
| `> 125 °C` | Fuera de especificación del sensor |

### DHT22

| Parámetro | Rango válido |
|---|---|
| Temperatura | −40 °C a 80 °C |
| Humedad relativa | 0 % a 100 % |
| Resultado NaN | Descartado |

---

## 8. Mecanismos de Estabilidad y Recuperación

| Mecanismo | Descripción |
|---|---|
| Task Watchdog (TWDT) | `delay(1)` en todos los paths del loop para ceder al idle task de Core 1 |
| Monitor de heap | Log periódico de `getFreeHeap` / `getMinFreeHeap` / `getMaxAllocHeap`; reinicio si heap < 20 KB |
| Recovery DS18B20 | Tras 3 ciclos sin lectura válida: `_sensors.begin()` + re-mapeo + restaurar resolución 12-bit + estado IDLE |
| Reconexión WiFi | Debounce 3 s; `WiFi.disconnect(true)` + `_tryConnect()` con credenciales NVS |
| Restart diferido | POST `/save` del portal no llama `delay()` en el callback; reinicio ocurre 2 s después en `handlePortal()` |
| Loop stack ampliado | `ARDUINO_LOOP_STACK_SIZE=16384` — evita stack overflow durante negociación TLS |

---

## 9. Monitor Serie

| Parámetro | Valor |
|---|---|
| Velocidad | 115.200 baud |
| Etiquetas de log | `[Boot]`, `[DS18B20]`, `[DHT22]`, `[Sheets]`, `[WiFi]`, `[Heap]`, `[OK]` |

---

## 10. Estado del Build

| Métrica | Valor |
|---|---|
| Resultado | **SUCCESS** (Exit Code 0) |
| Warnings críticos | Ninguno |
| Flash utilizada | 73,9 % |
| RAM utilizada | 14,8 % |
| Plataforma PlatformIO | `espressif32 @ 7.0.1` |
