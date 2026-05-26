#include "WiFiManager.h"

// ─── Constantes estáticas ─────────────────────────────────────────────────────
const IPAddress WiFiManager::AP_IP(192, 168, 4, 1);

const char WiFiManager::PAGE_CONFIG[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Configurar WiFi — SensorTemp</title>
  <style>
    body   { font-family: Arial, sans-serif; max-width: 420px; margin: 40px auto; padding: 20px; }
    h2     { color: #333; }
    label  { display:block; margin-top:12px; font-size:.9em; color:#555; }
    input  { width:100%; padding:9px; margin-top:4px; box-sizing:border-box; border:1px solid #ccc; border-radius:4px; }
    button { width:100%; padding:11px; margin-top:18px; background:#2196F3; color:#fff; border:none; border-radius:4px; cursor:pointer; font-size:1em; }
    button:hover { background:#1976D2; }
    .note  { font-size:.8em; color:#888; margin-top:16px; }
  </style>
</head>
<body>
  <h2>&#127755; Configurar WiFi</h2>
  <p>Ingresa las credenciales de tu red WiFi. El dispositivo se reiniciará y se conectará automáticamente.</p>
  <form action="/save" method="POST">
    <label>Nombre de la red (SSID):</label>
    <input type="text" name="ssid" required placeholder="Mi Red WiFi" maxlength="32">
    <label>Contraseña:</label>
    <input type="password" name="pass" placeholder="(dejar vacío si es red abierta)" maxlength="64">
    <button type="submit">Guardar y Conectar</button>
  </form>
  <p class="note">Reconéctate a tu red WiFi normal después del reinicio.</p>
</body>
</html>
)rawliteral";

const char WiFiManager::PAGE_SAVED[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="UTF-8"><title>Guardado</title>
  <style>body{font-family:Arial;max-width:420px;margin:40px auto;padding:20px;text-align:center;}</style>
</head>
<body>
  <h2>&#10003; Credenciales guardadas</h2>
  <p>El dispositivo se reiniciará en 2 segundos.<br>Reconéctate a tu red WiFi normal.</p>
</body>
</html>
)rawliteral";

// ─── Constructor ──────────────────────────────────────────────────────────────
WiFiManager::WiFiManager(const char* apSSID, const char* apPass)
    : _apSSID(apSSID), _apPass(apPass), _connected(false),
      _inAPMode(false), _pendingRestart(false), _restartAt(0),
      _disconnectedSince(0), _server(80) {}

// ─── begin() ─────────────────────────────────────────────────────────────────
bool WiFiManager::begin() {
    _prefs.begin("wifi-cfg", true);
    String savedSSID = _prefs.getString("ssid", "");
    String savedPass = _prefs.getString("pass", "");
    _prefs.end();

    if (savedSSID.length() > 0) {
        _connected = _tryConnect(savedSSID, savedPass);
    }

    if (!_connected) {
        Serial.println("[WiFiManager] Sin credenciales válidas. Iniciando portal AP...");
        _startAP();
    }

    return _connected;
}

// ─── handlePortal() ───────────────────────────────────────────────────────────
void WiFiManager::handlePortal() {
    // Restart diferido: evita delay() bloqueante dentro del callback HTTP
    if (_pendingRestart && millis() >= _restartAt) {
        ESP.restart();
    }
    _dns.processNextRequest();
    _server.handleClient();
}

// ─── isConnected() ────────────────────────────────────────────────────────────
bool WiFiManager::isConnected() const {
    return _connected;
}

// ─── isInAPMode() ─────────────────────────────────────────────────────────────
bool WiFiManager::isInAPMode() const {
    return _inAPMode;
}

// ─── checkAndReconnect() ──────────────────────────────────────────────────────
bool WiFiManager::checkAndReconnect() {
    if (WiFi.status() == WL_CONNECTED) {
        _connected = true;
        _disconnectedSince = 0;  // Resetear debounce: estamos conectados
        return true;
    }

    _connected = false;

    // Primera detección del corte: registrar el momento
    if (_disconnectedSince == 0) {
        _disconnectedSince = millis();
        Serial.println("[WiFiManager] Conexion perdida. Esperando 3s antes de reconectar...");
        return false;
    }

    // Debounce: esperar 3s de corte continuo antes de intentar reconexión
    // agresiva. Cortes breves (<3s) son resueltos por el auto-reconnect
    // interno del ESP32 sin interferencia.
    if (millis() - _disconnectedSince < 3000) {
        return false;
    }

    // Corte confirmado (>3s): intentar reconexión manual
    _disconnectedSince = 0;
    Serial.println("[WiFiManager] Corte confirmado >3s. Reconectando...");

    WiFi.disconnect(true);
    delay(200);

    _prefs.begin("wifi-cfg", true);
    String ssid = _prefs.getString("ssid", "");
    String pass = _prefs.getString("pass", "");
    _prefs.end();

    if (ssid.length() > 0) {
        _connected = _tryConnect(ssid, pass);
    }

    if (!_connected) {
        Serial.println("[WiFiManager] Reconexion fallida. Reintento en proximo ciclo.");
    }
    return _connected;
}

// ─── clearCredentials() ───────────────────────────────────────────────────────
void WiFiManager::clearCredentials() {
    _prefs.begin("wifi-cfg", false);
    _prefs.clear();
    _prefs.end();
    Serial.println("[WiFiManager] Credenciales borradas.");
}

// ─── _tryConnect() ───────────────────────────────────────────────────────────
bool WiFiManager::_tryConnect(const String& ssid, const String& pass) {
    Serial.printf("[WiFiManager] Conectando a: %s\n", ssid.c_str());
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);  // Explícito: permite al stack resolver cortes breves (<3s)
    WiFi.begin(ssid.c_str(), pass.c_str());

    for (int i = 0; i < 20; i++) {        // 10 s de espera máxima
        if (WiFi.status() == WL_CONNECTED) break;
        delay(500);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[WiFiManager] Conectado. IP: %s\n", WiFi.localIP().toString().c_str());
        return true;
    }

    Serial.println("[WiFiManager] Fallo de conexión.");
    return false;
}

// ─── _startAP() ──────────────────────────────────────────────────────────────
void WiFiManager::_startAP() {
    _inAPMode = true;
    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
    WiFi.softAP(_apSSID, _apPass);

    _dns.start(DNS_PORT, "*", AP_IP);
    _registerRoutes();
    _server.begin();

    Serial.printf("[WiFiManager] AP activo | Red: %s | Pass: %s | IP: %s\n",
                  _apSSID, _apPass, AP_IP.toString().c_str());
}

// ─── _registerRoutes() ───────────────────────────────────────────────────────
void WiFiManager::_registerRoutes() {
    _server.on("/", HTTP_GET, [this]() {
        _server.send_P(200, "text/html", PAGE_CONFIG);
    });

    _server.on("/save", HTTP_POST, [this]() {
        String ssid = _server.arg("ssid");
        String pass = _server.arg("pass");

        if (ssid.length() == 0) {
            _server.send(400, "text/plain", "El SSID no puede estar vacío.");
            return;
        }

        _prefs.begin("wifi-cfg", false);
        _prefs.putString("ssid", ssid);
        _prefs.putString("pass", pass);
        _prefs.end();

        _server.send_P(200, "text/html", PAGE_SAVED);
        // Restart diferido: el loop sigue corriendo 2s para que el cliente
        // reciba la respuesta HTTP antes de que el ESP32 se reinicie.
        _pendingRestart = true;
        _restartAt = millis() + 2000;
    });

    _server.onNotFound([this]() {
        _server.sendHeader("Location", "http://192.168.4.1/", true);
        _server.send(302, "text/plain", "Redirigiendo...");
    });
}
