#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>

class WiFiManager {
public:
    WiFiManager(const char* apSSID, const char* apPass);

    // Intenta conectar con credenciales guardadas; si falla, levanta el portal AP.
    // Devuelve true si quedó conectado a una red STA.
    bool begin();

    // Debe llamarse en cada iteración del loop() mientras !isConnected()
    void handlePortal();

    // Verifica el estado real del WiFi y reconecta si es necesario.
    // Llamar en cada ciclo del loop cuando isConnected() == true.
    bool checkAndReconnect();

    bool isConnected() const;

    // Devuelve true cuando el portal AP está activo (modo configuración).
    // Distinto de !isConnected(): un dispositivo puede haber perdido WiFi
    // sin estar en modo AP.
    bool isInAPMode() const;

    // Borra las credenciales guardadas en NVS (útil para forzar reconfiguración)
    void clearCredentials();

private:
    // ── Config AP ────────────────────────────────────────────────────────────
    const char*     _apSSID;
    const char*     _apPass;
    static const byte      DNS_PORT  = 53;
    static const IPAddress AP_IP;

    // ── Estado ───────────────────────────────────────────────────────────────
    bool        _connected;
    bool        _inAPMode;       // true solo cuando el portal AP está activo
    bool        _pendingRestart;
    unsigned long _restartAt;
    unsigned long _disconnectedSince; // millis() cuando se detectó el primer corte; 0 = conectado
    DNSServer   _dns;
    WebServer   _server;
    Preferences _prefs;

    // ── Métodos internos ─────────────────────────────────────────────────────
    bool _tryConnect(const String& ssid, const String& pass);
    void _startAP();
    void _registerRoutes();

    // ── Páginas HTML (almacenadas en flash) ──────────────────────────────────
    static const char PAGE_CONFIG[] PROGMEM;
    static const char PAGE_SAVED[]  PROGMEM;
};
