/*
 * ============================================================================
 * ESP32 ECU SIMULATOR - Sécurité Embarquée Project
 * ============================================================================
 * 
 * This simulates a realistic car ECU (Engine Control Unit) with:
 * - A monitoring dashboard on HTTP port 80
 * - A diagnostic interface on TCP port 9999 (simulates OBD-II/CAN bus)
 * 
 * The ECU behaves like a real automotive controller:
 * - Accepts diagnostic commands without authentication (realistic vulnerability)
 * - No input validation on sensor values (realistic vulnerability)
 * - No encryption on communication (realistic vulnerability)
 * 
 * Dashboard: http://192.168.4.1
 * Diagnostic Port: TCP 9999
 * 
 * ============================================================================
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>

// ==================== CONFIGURATION ====================
const char* AP_SSID = "CAR_ECU_NET";
const char* AP_PASSWORD = "securite123";

WebServer webServer(80);       // Dashboard (monitoring)
WiFiServer diagServer(9999);   // Diagnostic interface (OBD-II style)

#define STATUS_LED 2
#define MAX_LOG_ENTRIES 30

// ==================== ECU DATA ====================
struct {
    float rpm = 850;
    float speed = 0;
    float temperature = 25;
    float fuel = 78;
    bool engineOn = true;
    bool checkEngine = false;
    bool externalOverride = false;  // True when values are set externally
    unsigned long lastExternalCmd = 0;
} ecu;

// System log
String systemLog[MAX_LOG_ENTRIES];
int logIndex = 0;

// Timing
unsigned long lastUpdate = 0;

// ==================== MONITORING DASHBOARD HTML ====================
const char DASHBOARD_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Tableau de Bord Véhicule</title>
    <link rel="preconnect" href="https://fonts.googleapis.com">
    <link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
    <link href="https://fonts.googleapis.com/css2?family=Outfit:wght@300;400;500;600;700&display=swap" rel="stylesheet">
    <style>
        * { margin: 0; padding: 0; box-sizing: border-box; }
        body {
            font-family: 'Outfit', sans-serif;
            background: #0d0d0d;
            color: #ffffff;
            min-height: 100vh;
            padding: 24px;
            transition: background 0.4s ease;
        }
        body.alert {
            background: #1a0a0a;
        }
        
        .container {
            max-width: 1200px;
            margin: 0 auto;
        }
        
        .header {
            text-align: center;
            padding: 32px 24px;
            background: #161616;
            border-radius: 16px;
            margin-bottom: 24px;
            border: 1px solid #222;
        }
        .header h1 { 
            font-size: 1.8em; 
            font-weight: 600;
            letter-spacing: -0.02em;
            margin-bottom: 6px;
        }
        .header p { 
            opacity: 0.5; 
            font-weight: 400;
            font-size: 0.95em;
        }
        
        .status-bar {
            display: flex;
            justify-content: center;
            gap: 12px;
            margin-bottom: 24px;
            flex-wrap: wrap;
        }
        .status-item {
            padding: 10px 24px;
            border-radius: 50px;
            font-weight: 500;
            font-size: 0.9em;
            display: flex;
            align-items: center;
            gap: 8px;
            letter-spacing: 0.02em;
        }
        .status-on { background: #10b981; color: #fff; }
        .status-off { background: #ef4444; color: #fff; }
        .status-warning { background: #f59e0b; color: #000; animation: pulse 1s infinite; }
        
        @keyframes pulse {
            0%, 100% { opacity: 1; }
            50% { opacity: 0.7; }
        }
        
        .gauges {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(240px, 1fr));
            gap: 16px;
            margin-bottom: 24px;
        }
        .gauge {
            background: #161616;
            border: 1px solid #222;
            border-radius: 16px;
            padding: 28px;
            text-align: center;
            transition: all 0.3s ease;
        }
        .gauge:hover {
            border-color: #333;
        }
        .gauge.anomaly {
            background: #1f1010;
            border-color: #ef4444;
            animation: pulse 0.6s infinite;
        }
        .gauge-title { 
            font-size: 0.75em; 
            font-weight: 500;
            text-transform: uppercase;
            letter-spacing: 0.1em;
            opacity: 0.5; 
            margin-bottom: 16px; 
        }
        .gauge-value { 
            font-size: 3.2em; 
            font-weight: 600;
            letter-spacing: -0.03em;
            line-height: 1;
            transition: color 0.3s ease;
        }
        .gauge-unit { 
            font-size: 0.8em; 
            opacity: 0.4; 
            font-weight: 400;
            margin-top: 8px;
        }
        
        .gauge-rpm .gauge-value { color: #60a5fa; }
        .gauge-speed .gauge-value { color: #34d399; }
        .gauge-temp .gauge-value { color: #fbbf24; }
        .gauge-fuel .gauge-value { color: #f472b6; }
        .gauge.anomaly .gauge-value { color: #ef4444 !important; }
        
        .gauge-bar {
            height: 4px;
            background: #222;
            border-radius: 2px;
            margin-top: 20px;
            overflow: hidden;
        }
        .gauge-fill {
            height: 100%;
            border-radius: 2px;
            transition: width 0.3s ease;
        }
        .gauge-rpm .gauge-fill { background: #60a5fa; }
        .gauge-speed .gauge-fill { background: #34d399; }
        .gauge-temp .gauge-fill { background: #fbbf24; }
        .gauge-fuel .gauge-fill { background: #f472b6; }
        .gauge.anomaly .gauge-fill { background: #ef4444 !important; }
        
        .log-panel {
            background: #161616;
            border: 1px solid #222;
            border-radius: 16px;
            padding: 24px;
        }
        .log-panel h3 {
            font-size: 0.85em;
            font-weight: 500;
            text-transform: uppercase;
            letter-spacing: 0.08em;
            opacity: 0.6;
            margin-bottom: 16px;
        }
        .log-area {
            background: #0a0a0a;
            border: 1px solid #1a1a1a;
            border-radius: 12px;
            padding: 16px;
            height: 200px;
            overflow-y: auto;
            font-family: 'Outfit', monospace;
            font-size: 0.8em;
            font-weight: 400;
        }
        .log-area::-webkit-scrollbar { width: 6px; }
        .log-area::-webkit-scrollbar-track { background: transparent; }
        .log-area::-webkit-scrollbar-thumb { background: #333; border-radius: 3px; }
        
        .log-entry { 
            padding: 6px 0; 
            border-bottom: 1px solid #151515;
            opacity: 0.9;
        }
        .log-normal { color: #60a5fa; }
        .log-warning { color: #fbbf24; }
        .log-danger { color: #ef4444; }
        .log-system { color: #525252; }
        
        .anomaly-banner {
            display: none;
            background: #ef4444;
            color: white;
            text-align: center;
            padding: 16px 24px;
            font-size: 0.95em;
            font-weight: 600;
            letter-spacing: 0.02em;
            border-radius: 12px;
            margin-bottom: 24px;
            animation: pulse 0.5s infinite;
        }
        .anomaly-banner.show { display: block; }
        
        .footer {
            text-align: center;
            margin-top: 24px;
            opacity: 0.3;
            font-size: 0.8em;
            font-weight: 400;
        }
    </style>
</head>
<body>
<div class="container">
    <div class="header">
        <h1>Tableau de Bord Véhicule</h1>
        <p>Système de Surveillance ECU en Temps Réel</p>
    </div>
    
    <div class="anomaly-banner" id="anomalyBanner">
        Anomalie Système Détectée — Activité Inhabituelle
    </div>
    
    <div class="status-bar">
        <div id="engineStatus" class="status-item status-on">
            <span id="engineText">Moteur en Marche</span>
        </div>
        <div id="checkEngine" class="status-item status-warning" style="display:none;">
            Vérifier Moteur
        </div>
    </div>
    
    <div class="gauges">
        <div class="gauge gauge-rpm" id="gaugeRpm">
            <div class="gauge-title">Régime Moteur</div>
            <div class="gauge-value"><span id="rpm">0</span></div>
            <div class="gauge-unit">tr/min</div>
            <div class="gauge-bar"><div class="gauge-fill" id="rpmBar"></div></div>
        </div>
        <div class="gauge gauge-speed" id="gaugeSpeed">
            <div class="gauge-title">Vitesse</div>
            <div class="gauge-value"><span id="speed">0</span></div>
            <div class="gauge-unit">km/h</div>
            <div class="gauge-bar"><div class="gauge-fill" id="speedBar"></div></div>
        </div>
        <div class="gauge gauge-temp" id="gaugeTemp">
            <div class="gauge-title">Température</div>
            <div class="gauge-value"><span id="temp">0</span></div>
            <div class="gauge-unit">°C</div>
            <div class="gauge-bar"><div class="gauge-fill" id="tempBar"></div></div>
        </div>
        <div class="gauge gauge-fuel" id="gaugeFuel">
            <div class="gauge-title">Niveau Carburant</div>
            <div class="gauge-value"><span id="fuel">0</span></div>
            <div class="gauge-unit">%</div>
            <div class="gauge-bar"><div class="gauge-fill" id="fuelBar"></div></div>
        </div>
    </div>
    
    <div class="log-panel">
        <h3>Journal Système</h3>
        <div class="log-area" id="logArea"></div>
    </div>
    
    <div class="footer">
        Moniteur ECU Véhicule
    </div>
</div>
    
    <script>
        function updateDashboard() {
            fetch('/api/status')
                .then(r => r.json())
                .then(data => {
                    document.getElementById('rpm').textContent = Math.round(data.rpm);
                    document.getElementById('speed').textContent = Math.round(data.speed);
                    document.getElementById('temp').textContent = Math.round(data.temp);
                    document.getElementById('fuel').textContent = Math.round(data.fuel);
                    
                    const rpmPct = Math.min(100, Math.max(0, data.rpm/8000*100));
                    const speedPct = Math.min(100, Math.max(0, data.speed/300*100));
                    const tempPct = Math.min(100, Math.max(0, data.temp/150*100));
                    const fuelPct = Math.min(100, Math.max(0, data.fuel));
                    
                    document.getElementById('rpmBar').style.width = rpmPct + '%';
                    document.getElementById('speedBar').style.width = speedPct + '%';
                    document.getElementById('tempBar').style.width = tempPct + '%';
                    document.getElementById('fuelBar').style.width = fuelPct + '%';
                    
                    const hasAnomaly = data.rpm > 7000 || data.rpm < 0 || 
                                       data.speed > 200 || data.speed < 0 || 
                                       data.temp > 110 || data.temp < -10 ||
                                       data.fuel > 100 || data.fuel < 0;
                    document.body.className = hasAnomaly ? 'alert' : '';
                    document.getElementById('anomalyBanner').className = 'anomaly-banner' + (hasAnomaly ? ' show' : '');
                    
                    document.getElementById('gaugeRpm').className = 'gauge gauge-rpm' + (data.rpm > 7000 || data.rpm < 0 ? ' anomaly' : '');
                    document.getElementById('gaugeSpeed').className = 'gauge gauge-speed' + (data.speed > 200 || data.speed < 0 ? ' anomaly' : '');
                    document.getElementById('gaugeTemp').className = 'gauge gauge-temp' + (data.temp > 110 || data.temp < -10 ? ' anomaly' : '');
                    document.getElementById('gaugeFuel').className = 'gauge gauge-fuel' + (data.fuel > 100 || data.fuel < 0 ? ' anomaly' : '');
                    
                    const engineEl = document.getElementById('engineStatus');
                    const engineText = document.getElementById('engineText');
                    if (data.engineOn) {
                        engineEl.className = 'status-item status-on';
                        engineText.textContent = 'Moteur en Marche';
                    } else {
                        engineEl.className = 'status-item status-off';
                        engineText.textContent = 'Moteur Arrêté';
                    }
                    
                    document.getElementById('checkEngine').style.display = data.checkEngine ? 'flex' : 'none';
                });
        }
        
        function updateLog() {
            fetch('/api/log')
                .then(r => r.json())
                .then(data => {
                    const logArea = document.getElementById('logArea');
                    logArea.innerHTML = data.log.map(entry => {
                        let cls = 'log-normal';
                        if (entry.includes('ALERTE') || entry.includes('ANOMALIE')) cls = 'log-warning';
                        else if (entry.includes('CRITIQUE') || entry.includes('INTRUSION') || entry.includes('ERROR')) cls = 'log-danger';
                        else if (entry.includes('SYSTEME') || entry.includes('DIAG')) cls = 'log-system';
                        return '<div class="log-entry ' + cls + '">' + entry + '</div>';
                    }).join('');
                    logArea.scrollTop = logArea.scrollHeight;
                });
        }
        
        setInterval(updateDashboard, 300);
        setInterval(updateLog, 500);
        updateDashboard();
        updateLog();
    </script>
</body>
</html>
)rawliteral";

// ==================== LOGGING ====================
void addLog(String message) {
    String timestamp = "[" + String(millis()/1000) + "s] ";
    systemLog[logIndex] = timestamp + message;
    logIndex = (logIndex + 1) % MAX_LOG_ENTRIES;
    Serial.println(timestamp + message);
}

// ==================== WEB API HANDLERS ====================
void handleRoot() {
    webServer.send(200, "text/html", DASHBOARD_HTML);
}

void handleStatus() {
    String json = "{";
    json += "\"rpm\":" + String(ecu.rpm) + ",";
    json += "\"speed\":" + String(ecu.speed) + ",";
    json += "\"temp\":" + String(ecu.temperature) + ",";
    json += "\"fuel\":" + String(ecu.fuel) + ",";
    json += "\"engineOn\":" + String(ecu.engineOn ? "true" : "false") + ",";
    json += "\"checkEngine\":" + String(ecu.checkEngine ? "true" : "false");
    json += "}";
    webServer.send(200, "application/json", json);
}

void handleLog() {
    String json = "{\"log\":[";
    bool first = true;
    for (int i = 0; i < MAX_LOG_ENTRIES; i++) {
        int idx = (logIndex + i) % MAX_LOG_ENTRIES;
        if (systemLog[idx].length() > 0) {
            if (!first) json += ",";
            String escaped = systemLog[idx];
            escaped.replace("\"", "'");
            json += "\"" + escaped + "\"";
            first = false;
        }
    }
    json += "]}";
    webServer.send(200, "application/json", json);
}

// ==================== DIAGNOSTIC PORT (PORT 9999) ====================
// This simulates a real ECU diagnostic interface (like OBD-II)
// In real cars, this would be the CAN bus or diagnostic port
// VULNERABILITY: No authentication, no encryption, no validation
void handleDiagClient(WiFiClient& client) {
    addLog("[DIAG] Connexion outil diagnostic");
    
    String request = "";
    unsigned long timeout = millis() + 5000;
    
    while (client.connected() && millis() < timeout) {
        if (client.available()) {
            char c = client.read();
            request += c;
            
            if (c == '\n') {
                request.trim();
                ecu.externalOverride = true;
                ecu.lastExternalCmd = millis();
                
                // ===== DIAGNOSTIC COMMANDS (OBD-II style) =====
                // Real ECUs accept these commands without question
                
                if (request == "GET_DATA") {
                    // Standard diagnostic read - PIDs
                    String response = "RPM:" + String(ecu.rpm) + 
                                     ",SPEED:" + String(ecu.speed) +
                                     ",TEMP:" + String(ecu.temperature) +
                                     ",FUEL:" + String(ecu.fuel) + "\n";
                    client.print(response);
                }
                else if (request.startsWith("SET_RPM:")) {
                    // ECU accepts value directly - no validation!
                    float val = request.substring(8).toFloat();
                    ecu.rpm = val;
                    client.println("OK");
                    // Real ECU would just log a calibration event
                    addLog("[CAL] RPM=" + String(val));
                }
                else if (request.startsWith("SET_SPEED:")) {
                    float val = request.substring(10).toFloat();
                    ecu.speed = val;
                    client.println("OK");
                    addLog("[CAL] SPEED=" + String(val));
                }
                else if (request.startsWith("SET_TEMP:")) {
                    float val = request.substring(9).toFloat();
                    ecu.temperature = val;
                    client.println("OK");
                    addLog("[CAL] TEMP=" + String(val));
                    // Check engine light triggers from sensor, not security
                    if (val > 110) {
                        ecu.checkEngine = true;  // Normal thermal protection
                    }
                }
                else if (request.startsWith("SET_FUEL:")) {
                    float val = request.substring(9).toFloat();
                    ecu.fuel = val;
                    client.println("OK");
                    addLog("[CAL] FUEL=" + String(val));
                }
                else if (request == "STOP_ENGINE") {
                    // Remote engine stop - legitimate diagnostic function
                    // Used by mechanics, tow trucks, etc.
                    ecu.engineOn = false;
                    ecu.rpm = 0;
                    ecu.speed = 0;
                    client.println("OK");
                    addLog("[ECU] Arrêt moteur");
                }
                else if (request == "START_ENGINE") {
                    ecu.engineOn = true;
                    ecu.rpm = 850;
                    client.println("OK");
                    addLog("[ECU] Démarrage moteur");
                }
                else if (request == "TRIGGER_CHECK_ENGINE") {
                    ecu.checkEngine = true;
                    client.println("OK");
                    addLog("[ECU] MIL activé");  // Malfunction Indicator Light
                }
                else if (request == "CLEAR_CHECK_ENGINE") {
                    ecu.checkEngine = false;
                    client.println("OK");
                    addLog("[ECU] MIL effacé");
                }
                else if (request == "RESET") {
                    ecu.rpm = 850;
                    ecu.speed = 0;
                    ecu.temperature = 25;
                    ecu.fuel = 78;
                    ecu.engineOn = true;
                    ecu.checkEngine = false;
                    ecu.externalOverride = false;
                    client.println("OK");
                    addLog("[ECU] Réinitialisation");
                }
                else if (request.length() > 100) {
                    // VULNERABLE: Buffer overflow - ECU crashes/behaves erratically
                    // Real vulnerability: no bounds checking
                    ecu.rpm = random(-1000, 10000);
                    ecu.speed = random(-50, 400);
                    ecu.temperature = random(-20, 200);
                    ecu.checkEngine = true;
                    client.println("OK");  // ECU doesn't even know it's corrupted!
                    addLog("[ECU] Erreur mémoire");
                }
                else if (request == "PING") {
                    client.println("PONG");
                }
                else {
                    client.println("ERROR");
                }
                
                request = "";
                timeout = millis() + 2000;
            }
        }
    }
    
    client.stop();
}

// ==================== ECU SIMULATION ====================
void updateECU() {
    // Only simulate normal driving if no external diagnostic tool is connected
    // After 5 seconds without external commands, resume normal simulation
    bool resumeNormal = (millis() - ecu.lastExternalCmd > 5000);
    
    if (ecu.externalOverride && resumeNormal) {
        ecu.externalOverride = false;
    }
    
    if (ecu.engineOn && !ecu.externalOverride) {
        static float targetRpm = 850;
        static float targetSpeed = 0;
        
        if (random(100) < 3) {
            targetRpm = random(800, 3500);
            targetSpeed = map(targetRpm, 800, 3500, 0, 90);
        }
        
        ecu.rpm += (targetRpm - ecu.rpm) * 0.05;
        ecu.speed += (targetSpeed - ecu.speed) * 0.03;
        
        if (ecu.temperature < 88) {
            ecu.temperature += 0.02;
        } else {
            ecu.temperature = 88 + random(-1, 2);
        }
        
        ecu.fuel = max(0.0f, ecu.fuel - 0.0003f);
    }
}

// ==================== SETUP ====================
void setup() {
    Serial.begin(115200);
    delay(1000);
    
    Serial.println("\n╔════════════════════════════════════════════╗");
    Serial.println("║     ESP32 ECU SIMULATOR                    ║");
    Serial.println("║     Sécurité Embarquée Project             ║");
    Serial.println("╚════════════════════════════════════════════╝\n");
    
    pinMode(STATUS_LED, OUTPUT);
    
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    IPAddress IP = WiFi.softAPIP();
    
    Serial.println("[INIT] ═══════════════════════════════════════════");
    Serial.print("[INIT] WiFi SSID     : "); Serial.println(AP_SSID);
    Serial.print("[INIT] WiFi Password : "); Serial.println(AP_PASSWORD);
    Serial.print("[INIT] Dashboard     : http://"); Serial.println(IP);
    Serial.print("[INIT] Diag Port     : "); Serial.print(IP); Serial.println(":9999");
    Serial.println("[INIT] ═══════════════════════════════════════════");
    
    webServer.on("/", handleRoot);
    webServer.on("/api/status", handleStatus);
    webServer.on("/api/log", handleLog);
    webServer.begin();
    
    diagServer.begin();
    
    addLog("[SYSTEME] ECU initialisé");
    addLog("[SYSTEME] Tableau de bord actif");
    addLog("[SYSTEME] En attente des capteurs...");
    
    for (int i = 0; i < 3; i++) {
        digitalWrite(STATUS_LED, HIGH); delay(200);
        digitalWrite(STATUS_LED, LOW); delay(200);
    }
    
    Serial.println("\n[READY] System operational!\n");
}

// ==================== LOOP ====================
void loop() {
    webServer.handleClient();
    
    WiFiClient diagClient = diagServer.available();
    if (diagClient) {
        handleDiagClient(diagClient);
    }
    
    if (millis() - lastUpdate > 100) {
        updateECU();
        lastUpdate = millis();
        digitalWrite(STATUS_LED, ecu.engineOn ? HIGH : LOW);
    }
}
