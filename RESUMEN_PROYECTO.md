# Resumen de Proyecto: SensoTemperatura ESP32 (19/mayo/2026)

## Arquitectura y Hardware
- ESP32 dev module (240MHz, 320KB RAM, 4MB Flash)
- 4 sensores DS18B20 (OneWire, GPIO 4, pull-up 4.7kΩ)
- 3 sensores DHT22 (GPIO 16, 17, 18)
- Alimentación y comunicación vía WiFi (AP + STA)

## Software y Librerías
- PlatformIO, framework Arduino
- Librerías: DallasTemperature, OneWire, DHT sensor library, Adafruit Unified Sensor
- POO: Clases WiFiManager, SensorDS18B20Manager, SensorDHT22Manager
- WiFiManager: Portal cautivo, credenciales persistentes en NVS
- SensorDS18B20Manager: Mapeo por ID único, robusto ante cambios físicos
- SensorDHT22Manager: Soporte hasta 3 sensores, lectura de temp/hum

## Estado Actual
- Firmware funcional, IDs reales de DS18B20 mapeados a slots físicos:
  - superior_frente: 28CD8C87001D49C1
  - superior_trasera: 28BAEC8700535708
  - inferior_frente: 2817308700A019F4
  - inferior_trasera: 28C15487003A2D77
- DHT22 conectados y listos para pruebas
- WiFi portal funcional
- Documentación y README completos

## Dashboard Web
- Dashboard HTML moderno subido a /data/dashboard.html
- Visualiza 4 DS18B20, 3 DHT22 y monitor serial
- CSS externo soportado (usa clases originales)
- Pendiente: Subir style.css y dashboard.js a /data
- El ESP32 debe servir el HTML y exponer /api/sensor con datos en JSON:
  - Ejemplo JSON:
    {
      "ds18b20": [23.5, 24.1, 22.9, 23.0],
      "dht22": [ {"temp":25.1,"hum":60.2}, ... ],
      "serial": "..."
    }

## Próximos pasos sugeridos
1. Subir style.css y dashboard.js a /data
2. Implementar servidor web en ESP32 (servir archivos + endpoint /api/sensor)
3. Responder /api/sensor con datos actuales de sensores
4. Validar dashboard en navegador local

## Notas
- Para continuar en otro dispositivo: copia este archivo y el dashboard.html a tu nuevo entorno.
- Si necesitas el historial detallado, copia también el resumen de conversación.

---

Cualquier avance, duda o integración (MQTT, logging, etc.) puede retomarse desde aquí.