# ARQ-SensoTemperatura ESP32

Proyecto de monitoreo termico para ventana con ESP32, integrando:

- 4 sensores DS18B20 (temperatura superficial, frente/trasera en dos secciones)
- 3 sensores DHT22 (temperatura y humedad ambiental)
- Configuracion WiFi por captive portal (AP + DNS + WebServer)

## Estado actual

Implementado y compilando correctamente:

- Conexion WiFi con guardado de credenciales en NVS
- Captive portal de configuracion de red
- Lectura de DS18B20
- Lectura de DHT22
- Salida periodica por Serial cada 5 segundos

## Arquitectura de firmware (POO)

El firmware esta dividido por responsabilidades:

- `WiFiManager`: conexion STA, AP de respaldo, DNS y portal web para configurar credenciales
- `SensorDS18B20Manager`: gestion del bus OneWire y lectura de hasta 4 DS18B20
- `SensorDHT22Manager`: gestion de hasta 3 DHT22
- `main.cpp`: orquestacion general del sistema

### Flujo de arranque

1. Arranca el ESP32
2. `WiFiManager` intenta conectar con credenciales guardadas
3. Si falla, activa AP (`SensorTemp-Config`) y portal de configuracion
4. Si conecta, inicia sensores
5. En `loop()`, ejecuta lecturas periodicas

## Pines utilizados

| Dispositivo | GPIO | Nota |
|---|---:|---|
| DS18B20 (bus de datos compartido) | 4 | Requiere pull-up 4.7k a 3.3V |
| DHT22 #0 | 16 | Ambiente (definir etiqueta fisica) |
| DHT22 #1 | 17 | Ambiente (definir etiqueta fisica) |
| DHT22 #2 | 18 | Ambiente (definir etiqueta fisica) |

## Configuracion WiFi actual

- AP SSID: `SensorTemp-Config`
- AP password: `sensor1234`

> Recomendacion: cambiar passwords antes de despliegue final.

## Dependencias (PlatformIO)

Definidas en `platformio.ini`:

- `milesburton/DallasTemperature`
- `paulstoffregen/OneWire`
- `adafruit/DHT sensor library`
- `adafruit/Adafruit Unified Sensor`

Ademas se usan librerias del core ESP32:

- WiFi
- WebServer
- DNSServer
- Preferences

## Estructura del proyecto

```text
src/
  main.cpp
  WiFiManager.h
  WiFiManager.cpp
  SensorDS18B20.h
  SensorDS18B20.cpp
  SensorDHT22.h
  SensorDHT22.cpp
platformio.ini
```

## Compilacion

Con PlatformIO:

```powershell
& "C:\Users\temo2\.platformio\penv\Scripts\platformio.exe" run
```

## Salida esperada en monitor serial

- Inicio de sistema y estado WiFi
- Bloque de lectura DS18B20
- Bloque de lectura DHT22

## Pendientes recomendados

1. Mapear DS18B20 por direccion unica a nombres fisicos fijos:
   - superior_frente
   - superior_trasera
   - inferior_frente
   - inferior_trasera
2. Etiquetar DHT22 por ubicacion:
   - superior_sol
   - inferior_sombra
   - referencia
3. Integrar MQTT para publicar telemetria
4. Integrar dashboard (Node-RED/Grafana o equivalente)
