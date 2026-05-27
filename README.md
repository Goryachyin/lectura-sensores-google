# SensorTemp ESP32 - Sistema IoT de Monitoreo Termico y Ambiental

Firmware embebido para ESP32 orientado a monitoreo continuo de temperatura superficial y ambiente, con envio de telemetria por HTTPS hacia Google Sheets.

---

## 1. Titulo del proyecto

SensorTemp ESP32 - Plataforma IoT de medicion termica con DS18B20 y DHT22.

---

## 2. Descripcion general

Este proyecto resuelve la necesidad de monitorear de forma remota variables termicas en una instalacion fisica, combinando sensores de contacto (DS18B20) y sensores ambientales (DHT22).

Proposito principal:

- Obtener mediciones periodicas de 4 puntos de temperatura superficial y 3 puntos de temperatura/humedad ambiental.
- Mantener operacion continua aun cuando haya cortes de red.
- Enviar los datos a Google Sheets para trazabilidad, analisis y soporte de tesis/ingenieria.

Contexto IoT del sistema:

- Nodo edge: ESP32 con logica de adquisicion y prevalidacion.
- Capa de conectividad: WiFi STA con reconexion automatica y portal AP de emergencia.
- Capa de nube ligera: Google Apps Script + Google Sheets como almacenamiento historico.

---

## 3. Caracteristicas principales

- Arquitectura modular orientada a objetos.
- Soporte para 4 DS18B20 sobre un solo bus OneWire (GPIO 4).
- Soporte para 3 DHT22 en GPIO independientes.
- Mapeo fijo de DS18B20 por direccion ROM para mantener consistencia fisica-logica.
- Conversion DS18B20 no bloqueante mediante maquina de estados.
- Reconexion WiFi con debounce de corte para evitar reconexiones agresivas innecesarias.
- Portal cautivo de configuración WiFi con persistencia en NVS.
- Envio HTTPS con timeouts y buffers estaticos para reducir fragmentacion de memoria.
- Monitoreo de heap y reinicio controlado en condicion critica.
- Campos de diagnostico en telemetria: status y uptime_s.

---

## 4. Arquitectura general del sistema

### Vista de arquitectura

```mermaid
flowchart LR
      A[DS18B20 x4] --> C[ESP32 Firmware]
      B[DHT22 x3] --> C
      C --> D[WiFi STA/AP]
      D --> E[Google Apps Script]
      E --> F[Google Sheets]
```

### Interaccion entre componentes de firmware

```mermaid
flowchart TB
      M[main.cpp] --> W[WiFiManager]
      M --> S1[SensorDS18B20Manager]
      M --> S2[SensorDHT22Manager]
      M --> L[SheetsLogger]
      W --> NVS[(Preferences NVS)]
      L --> HTTPS[HTTPClient + WiFiClientSecure]
```

### Flujo de comunicacion

1. El ESP32 adquiere y valida sensores.
2. Construye query string con ds0..ds3, dht0..dht2, rssi, status, uptime_s.
3. Realiza GET HTTPS a Apps Script.
4. Apps Script inserta fila en Google Sheets.

---

## 5. Hardware utilizado

| Componente | Funcion | Descripcion |
|---|---|---|
| ESP32 DevKit | Control principal | Ejecuta firmware, conectividad WiFi y logica IoT |
| DS18B20 x4 | Temperatura superficial | Sensores digitales OneWire, mapeados por direccion ROM |
| DHT22 x3 | Temperatura y humedad ambiental | Lectura puntual con reintentos y validacion |
| Resistencia pull-up bus OneWire | Integridad de senal | Requerida entre DATA y VCC en bus DS18B20 |
| Fuente de alimentacion 5V estable | Energia del sistema | Recomendado para operacion continua |

---

## 6. Software y tecnologias

- Lenguaje: C++ (Arduino para ESP32).
- Framework: Arduino framework sobre PlatformIO.
- Plataforma de build: PlatformIO.
- Servicios externos: Google Apps Script y Google Sheets.
- Protocolos:
   - OneWire (DS18B20)
   - Lectura digital DHT22
   - WiFi 2.4 GHz
   - HTTPS (GET)

Librerias declaradas en platformio.ini:

- milesburton/DallasTemperature ^3.11.0
- paulstoffregen/OneWire ^2.3.8
- adafruit/DHT sensor library ^1.4.6
- adafruit/Adafruit Unified Sensor ^1.1.15
- bblanchon/ArduinoJson ^7.0.0

Librerias del core ESP32 usadas en codigo:

- WiFi
- WebServer
- DNSServer
- Preferences
- WiFiClientSecure
- HTTPClient

---

## 7. Estructura del proyecto

```text
sensoresv2/
|- platformio.ini
|- README.md
|- FICHA_TECNICA.md
|- RESUMEN_PROYECTO.md
|- src/
|  |- main.cpp
|  |- WiFiManager.h / WiFiManager.cpp
|  |- SensorDS18B20.h / SensorDS18B20.cpp
|  |- SensorDHT22.h / SensorDHT22.cpp
|  |- SheetsLogger.h / SheetsLogger.cpp
|- include/README
|- lib/README
|- test/README
```

Responsabilidades:

- main.cpp: orquestacion general, maquina de estados y control de ciclo.
- WiFiManager: conexion STA, portal AP, rutas HTTP, persistencia de credenciales.
- SensorDS18B20Manager: deteccion, mapeo logico y lectura robusta de DS18B20.
- SensorDHT22Manager: inicializacion y lectura con reintentos de DHT22.
- SheetsLogger: serializacion de query y envio HTTPS a Google Sheets.

---

## 8. Explicacion del flujo del programa

### Secuencia funcional

1. Encendido del ESP32.
2. setup(): configura Serial, mapeo de direcciones DS18B20 y arranque de sensores.
3. WiFiManager.begin(): intenta conectar con credenciales guardadas en NVS.
4. Si falla la conexion, se activa AP + DNS + WebServer para configurar red.
5. loop() entra en maquina de estados:
    - Estado AP: atiende portal de configuración.
    - Estado reconexion: revisa enlace y reconecta si hubo corte sostenido.
    - Estado conectado: ejecuta ciclo de lectura y envio.
6. No se crean tareas FreeRTOS propias en la aplicacion; se usa el loop de Arduino sobre el scheduler interno del core ESP32.
7. Se dispara conversion no bloqueante DS18B20 al cumplir intervalo.
8. Tras ~760 ms se leen DS18B20 y despues DHT22 (con validaciones).
9. Se calcula status global, uptime y RSSI.
10. Se envia fila a Google Sheets por HTTPS.
11. Se monitorea heap y se aplica recuperacion/reinicio controlado si corresponde.

### Diagrama de flujo del loop

```mermaid
flowchart TD
      A[loop] --> B{AP activo?}
      B -- Si --> C[handlePortal + delay 1]
      C --> A
      B -- No --> D{WiFi conectado?}
      D -- No --> E[checkAndReconnect + delay 5000]
      E --> A
      D -- Si --> F{Intervalo cumplido?}
      F -- Si --> G[requestTemperatures]
      F -- No --> H[delay 1]
      G --> H
      H --> I{Conversion lista?}
      I -- No --> A
      I -- Si --> J[Leer DS18B20 + DHT22]
      J --> K[Validar + status + uptime]
      K --> L[send HTTPS a Sheets]
      L --> M[Heap monitor / recovery]
      M --> A
```

---

## 9. Explicación detallada de cada módulo

### WiFiManager

Proposito:

- Gestion integral de conectividad, configuración y credenciales.

Entradas:

- SSID y password AP (constructor).
- Credenciales guardadas en NVS.

Salidas:

- Estado de conexion.
- Portal web de configuración.

Funciones principales:

- begin(): carga credenciales y decide STA/AP.
- checkAndReconnect(): reconexion con debounce de 3 s.
- handlePortal(): atiende DNS/Web y aplica reinicio diferido.
- clearCredentials(): limpia credenciales en NVS.

Interaccion:

- main.cpp llama en cada iteracion.
- Usa Preferences para persistencia de SSID/password.

### SensorDS18B20Manager

Proposito:

- Administrar el bus OneWire y lecturas de 4 sensores con mapeo fisico estable.

Entradas:

- GPIO de bus.
- Direcciones ROM esperadas (setExpectedAddress).

Salidas:

- Temperaturas validadas por indice logico.
- Estado de mapeo y detección.

Funciones principales:

- begin(): detección y resolución de mapeo manual/automático.
- requestTemperatures(): inicia conversion asincrona.
- isConversionReady(): controla ventana de conversion (760 ms).
- readCelsiusByIndex(): lectura con filtros de valores invalidos.
- recover(): reinicializa bus ante fallos consecutivos.

Interaccion:

- main.cpp dispara conversion, espera disponibilidad y consume lecturas.

### SensorDHT22Manager

Proposito:

- Administrar hasta 3 DHT22 con inicializacion segura y lectura robusta.

Entradas:

- Arreglo de GPIOs.

Salidas:

- Struct Reading con temperatura, humedad y bandera valid.

Funciones principales:

- begin(): crea/recicla instancias DHT sin fugas de memoria.
- readByIndex(): hasta 3 reintentos con espera de 2200 ms entre intentos.
- sensorCount(): numero de sensores configurados.

Interaccion:

- main.cpp itera sensores y decide status global.

### SheetsLogger

Proposito:

- Enviar telemetria consolidada a Google Apps Script por HTTPS.

Entradas:

- Arreglos DS18B20 y DHT22, rssi, status y uptime.

Salidas:

- Resultado booleano de envio y logs seriales de respuesta HTTP.

Funciones principales:

- send(...): construye URL en buffer estatico y ejecuta GET HTTPS con timeout.

Interaccion:

- main.cpp llama al final del ciclo de adquisicion.

---

## 10. Manejo de sensores

### DS18B20

- Bus compartido en GPIO 4.
- Conversor no bloqueante (setWaitForConversion(false)).
- Resolucion configurada en 12 bits.
- Tiempo de conversion controlado por software: 760 ms.
- Filtros de invalidez:
   - DEVICE_DISCONNECTED_C
   - 85.0 C (valor de reset del sensor)
   - fuera de rango fisico (< -55 C o > 125 C)
- Recuperacion automatica si no hay ninguna lectura valida durante 3 ciclos.

### DHT22

- Tres sensores en GPIO 25, 26 y 27.
- Lectura por indice con hasta 3 intentos.
- Espera de 2.2 s entre reintentos para respetar limitaciones del DHT22.
- Validacion de rangos:
   - Temperatura: -40 a 80 C
   - Humedad: 0 a 100 %
- Si falla validacion, se marca valid = false.

---

## 11. Sistema de conectividad

### Estrategia WiFi

- Modo principal: STA (cliente).
- Modo respaldo: AP + portal cautivo si no hay credenciales o falla conexion inicial.
- Credenciales persistidas en NVS (namespace wifi-cfg).
- Reconexion:
   - deteccion de corte
   - debounce de 3 s
   - reconexion manual si persiste la falla
   - soporte de auto-reconnect del stack WiFi

### Operacion offline

- Si no hay conectividad, el firmware no colapsa.
- El sistema reintenta conexion periodicamente.
- No existe buffer persistente de datos offline: las muestras no enviadas se descartan.

### Envio a Google Sheets

- Metodo: HTTPS GET a endpoint de Apps Script.
- Parametros enviados:
   - ds0..ds3
   - dht0_temp, dht0_hum, dht1_temp, dht1_hum, dht2_temp, dht2_hum
   - rssi
   - status (OK, DS_ERR, DHT_ERR, DS_ERR_DHT_ERR)
   - uptime_s
- Timeouts:
   - connectTimeout: 4000 ms
   - timeout total: 8000 ms

---

## 12. Diseño orientado a objetos

El proyecto aplica separacion de responsabilidades por clase para:

- desacoplar hardware, conectividad y transporte de datos
- facilitar pruebas y mantenimiento por modulo
- reducir impacto de cambios (ejemplo: cambiar destino de telemetria sin tocar sensores)
- mejorar legibilidad para asesores, revisores y transferencia de conocimiento

Ventajas observables en el codigo:

- main.cpp solo coordina estados y flujo.
- Cada clase expone interfaz concreta y encapsula detalles internos.
- El mantenimiento se realiza por componente sin romper el resto del sistema.

---

## 13. Flujo completo del sistema

```text
[DS18B20 + DHT22]
            |
            v
[ESP32: adquisicion + validacion + estado]
            |
            v
[WiFiManager: STA/AP + reconexion]
            |
            v
[SheetsLogger: HTTPS GET]
            |
            v
[Google Apps Script]
            |
            v
[Google Sheets]
```

---

## 14. Instalación y configuración

### Requisitos

- VS Code
- Extension PlatformIO IDE
- Tarjeta ESP32 soportada por board esp32dev

### Compilar

```powershell
C:\Users\temo2\.platformio\penv\Scripts\platformio.exe run
```

### Subir firmware

```powershell
C:\Users\temo2\.platformio\penv\Scripts\platformio.exe run --target upload
```

### Monitor serial

```powershell
C:\Users\temo2\.platformio\penv\Scripts\platformio.exe device monitor --baud 115200
```

### Parametros de configuración relevantes

- Intervalo de lectura en main.cpp:
   - pruebas: 30000 ms
   - produccion: 10 minutos (linea comentada)
- Stack de loop task en platformio.ini:
   - ARDUINO_LOOP_STACK_SIZE=16384

---

## 15. Configuración de hardware

Recomendaciones practicas para estabilidad:

- OneWire DS18B20:
   - usar pull-up entre DATA y VCC
   - mantener empalmes firmes y polaridad correcta
- DHT22:
   - evitar ruido electrico en cableado largo
   - asegurar alimentacion estable
- Alimentacion ESP32:
   - preferir fuente 5V regulada y corriente suficiente
   - evitar caidas de tension en picos WiFi
- Conexion fisica:
   - evitar soldaduras frias
   - separar lineas de senal de fuentes de interferencia

---

## 16. Posibles problemas y soluciones

| Problema | Posible causa | Solucion |
|---|---|---|
| DS18B20 reporta N/A | Sensor desconectado, direccion no mapeada o valor invalido | Revisar cableado, confirmar ROM, validar pull-up |
| DHT22 falla lecturas | Restriccion temporal del sensor o ruido | Verificar alimentacion y respetar tiempos de lectura |
| No envia a Sheets | Sin internet o endpoint incorrecto | Validar WiFi, URL Apps Script y estado de despliegue |
| Reinicios esporadicos | Heap bajo o condiciones de red extremas | Revisar logs de heap y consumo de memoria |
| No conecta WiFi al iniciar | Credenciales invalidas | Entrar al AP SensorTemp-Config y reconfigurar |

---

## 17. Mejoras futuras

- Buffer local de datos offline (NVS/FS) para no perder muestras.
- Soporte OTA para actualizaciones remotas.
- Endurecimiento TLS (validacion de certificado en lugar de setInsecure).
- Integracion MQTT para telemetria en tiempo real.
- Pruebas unitarias automatizadas en carpeta test.
- Endpoint local HTTP/JSON para dashboard embebido.

---

## 18. Autores y creditos

- Autor: Cuauhtémoc Mojica Gutiérrez
- Librerias open source: DallasTemperature, OneWire, Adafruit DHT, ArduinoJson y core ESP32.
