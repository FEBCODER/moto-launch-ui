/*
  ============================================================================
  Moto-Launch Pro — Set 1 | ESP32 Diagnostic Firmware
  ----------------------------------------------------------------------------
  Basic read-only diagnostic Wi-Fi dashboard connection demo.

  SAFETY / SCOPE:
  - READ-ONLY DIAGNOSTIC DEMO ONLY.
  - No GPIO outputs are configured.
  - No ignition control, relay switching, fuel/spark commands, or motorcycle
    launch-control logic is implemented.
  - All telemetry values are SIMULATED in software. No motorcycle sensors
    are read. Unavailable readings are reported as "--".

  Compatible with Arduino IDE + "ESP32 Dev Module" board package
  (ESP32 Arduino core by Espressif Systems).

  Default Access Point:
    SSID:     MotoLaunch-Pro-Set1
    Password: moto12345
    URL:      http://192.168.4.1
    JSON API: http://192.168.4.1/api/status
  ============================================================================
*/

#if !defined(ESP32)
#error "This sketch requires an ESP32 board. Select Tools > Board > ESP32 Dev Module."
#endif

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>

// ---------------------------------------------------------------------------
// Configuration — change the AP credentials before real-world use
// ---------------------------------------------------------------------------
static const char* DEVICE_NAME  = "Moto-Launch Pro";
static const char* DEVICE_SET   = "Set 1";
static const char* FIRMWARE_VER = "1.0.0-diagnostic";

static const char* AP_SSID      = "MotoLaunch-Pro-Set1";
static const char* AP_PASSWORD  = "moto12345";   // WPA2 requires 8+ characters

static const IPAddress AP_IP(192, 168, 4, 1);
static const IPAddress AP_GATEWAY(192, 168, 4, 1);
static const IPAddress AP_SUBNET(255, 255, 255, 0);

static const uint16_t HTTP_PORT = 80;

// ---------------------------------------------------------------------------
// Simulated data state (no hardware reads, no hardware writes)
// ---------------------------------------------------------------------------
static const unsigned long SIM_INTERVAL_MS = 100;   // 10 Hz
static const int SIM_IDLE_RPM              = 850;
static const int SIM_MAX_RPM               = 10000;

unsigned long bootTimeMs        = 0;
unsigned long lastSimUpdateMs   = 0;
int           simulatedRpm      = SIM_IDLE_RPM;
int           targetRpm         = SIM_IDLE_RPM;
int           maxObservedRpm    = SIM_IDLE_RPM;
unsigned long sampleCount       = 0;

WebServer server(HTTP_PORT);

// ---------------------------------------------------------------------------
// Read-only HTML dashboard (stored in flash via PROGMEM)
// ---------------------------------------------------------------------------
static const char DASHBOARD_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#08090c">
<title>Moto-Launch Pro | ESP32 Diagnostic</title>
<style>
  :root{--bg:#08090c;--panel:#10141c;--border:#344156;--red:#ff2638;--txt:#fff;--muted:#a5b4c9;--dim:#64748b}
  *{box-sizing:border-box;margin:0;padding:0}
  body{background:var(--bg);color:var(--txt);font-family:system-ui,sans-serif;min-height:100vh;padding:20px}
  .wrap{max-width:680px;margin:0 auto}
  header{display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap;border-bottom:1px solid var(--border);padding-bottom:14px;margin-bottom:20px}
  h1{font-size:1.3rem;letter-spacing:.03em}
  h1 em{color:var(--red);font-style:normal}
  .tag{font-size:.72rem;color:var(--muted);letter-spacing:.12em;text-transform:uppercase}
  .pill{font-size:.72rem;color:var(--muted);border:1px solid var(--border);border-radius:999px;padding:4px 10px;background:var(--panel)}
  .pill b{color:#00e676}
  .card{background:var(--panel);border:1px solid var(--border);border-radius:10px;padding:20px;margin-bottom:14px}
  .label{font-size:.72rem;color:var(--dim);text-transform:uppercase;letter-spacing:.1em;margin-bottom:4px}
  .rpm{font-family:monospace;font-size:clamp(3rem,16vw,5rem);font-weight:700;line-height:1;color:var(--txt)}
  .unit{font-size:.8rem;color:var(--muted);letter-spacing:.14em;text-transform:uppercase;margin-top:6px}
  .sim{font-size:.72rem;color:var(--red);margin-top:10px;letter-spacing:.08em}
  .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:12px}
  .kv{background:#151c29;border:1px solid var(--border);border-radius:8px;padding:12px}
  .kv .val{font-family:monospace;font-size:1rem;word-break:break-word}
  footer{font-size:.72rem;color:var(--dim);text-align:center;margin-top:20px;line-height:1.6}
  a{color:#268bff}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div>
      <h1>Moto-Launch <em>Pro</em></h1>
      <div class="tag">SET 1 &bull; ESP32 DIAGNOSTIC</div>
    </div>
    <div class="pill"><b>&#9679;</b> ONLINE (READ-ONLY)</div>
  </header>

  <div class="card">
    <div class="label">Simulated RPM</div>
    <div class="rpm" id="rpm">0</div>
    <div class="unit">rpm</div>
    <div class="sim">SIMULATED DATA &mdash; NO HARDWARE SENSORS</div>
  </div>

  <div class="grid">
    <div class="kv"><div class="label">Device</div><div class="val" id="device">--</div></div>
    <div class="kv"><div class="label">Set</div><div class="val" id="set">--</div></div>
    <div class="kv"><div class="label">Firmware</div><div class="val" id="fw">--</div></div>
    <div class="kv"><div class="label">IP address</div><div class="val" id="ip">--</div></div>
    <div class="kv"><div class="label">Wi-Fi clients</div><div class="val" id="clients">--</div></div>
    <div class="kv"><div class="label">Uptime</div><div class="val" id="uptime">--</div></div>
    <div class="kv"><div class="label">Battery voltage</div><div class="val">--</div></div>
    <div class="kv"><div class="label">Temperature</div><div class="val">--</div></div>
  </div>

  <footer>
    Read-only diagnostic demonstration. No ignition control, relay switching, or launch-control commands.<br>
    JSON endpoint: <a href="/api/status">/api/status</a>
  </footer>
</div>
<script>
async function refresh(){
  try{
    const r=await fetch('/api/status',{cache:'no-store'});
    if(!r.ok) return;
    const d=await r.json();
    document.getElementById('rpm').textContent=d.simulated.rpm.toLocaleString();
    document.getElementById('device').textContent=d.device;
    document.getElementById('set').textContent=d.set;
    document.getElementById('fw').textContent=d.firmware;
    document.getElementById('ip').textContent=d.wifi.ip;
    document.getElementById('clients').textContent=d.wifi.clients;
    document.getElementById('uptime').textContent=d.uptimeSeconds+' s';
  }catch(e){}
}
refresh();
setInterval(refresh,1000);
</script>
</body>
</html>
)rawliteral";

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
void updateSimulation() {
  unsigned long now = millis();
  if (now - lastSimUpdateMs < SIM_INTERVAL_MS) {
    return;
  }
  lastSimUpdateMs = now;

  // Occasional new rev target, then ease toward it with a little noise
  if (random(100) < 2) {
    targetRpm = random(SIM_IDLE_RPM, SIM_MAX_RPM + 1);
  }
  int delta = static_cast<int>((targetRpm - simulatedRpm) * 0.15) + random(-220, 221);
  simulatedRpm += delta;
  if (simulatedRpm < SIM_IDLE_RPM) simulatedRpm = SIM_IDLE_RPM;
  if (simulatedRpm > SIM_MAX_RPM)  simulatedRpm = SIM_MAX_RPM;

  if (simulatedRpm > maxObservedRpm) maxObservedRpm = simulatedRpm;
  sampleCount++;
}

// ---------------------------------------------------------------------------
// HTTP handlers — GET only, strictly read-only
// ---------------------------------------------------------------------------
void handleRoot() {
  server.send_P(200, "text/html", DASHBOARD_HTML);
}

void handleStatus() {
  updateSimulation();

  unsigned long uptimeSec = (millis() - bootTimeMs) / 1000;
  String json;
  json.reserve(420);
  json += F("{\"device\":\"");
  json += DEVICE_NAME;
  json += F("\",\"set\":\"");
  json += DEVICE_SET;
  json += F("\",\"firmware\":\"");
  json += FIRMWARE_VER;
  json += F("\",\"connection\":\"ONLINE\",\"readOnly\":true,\"controlsEnabled\":false,");
  json += F("\"wifi\":{\"mode\":\"AP\",\"ssid\":\"");
  json += AP_SSID;
  json += F("\",\"ip\":\"");
  json += WiFi.softAPIP().toString();
  json += F("\",\"clients\":");
  json += String(WiFi.softAPgetStationNum());
  json += F("},\"dataSource\":\"SIMULATED\",\"simulated\":{\"rpm\":");
  json += String(simulatedRpm);
  json += F(",\"maxRpm\":");
  json += String(maxObservedRpm);
  json += F(",\"samples\":");
  json += String(sampleCount);
  json += F("},\"sensors\":{\"batteryVoltage\":\"--\",\"temperature\":\"--\"},");
  json += F("\"uptimeSeconds\":");
  json += String(uptimeSec);
  json += F("}");

  server.send(200, "application/json", json);
}

void handleNotFound() {
  if (server.method() != HTTP_GET) {
    server.send(405, "application/json",
                F("{\"error\":\"READ-ONLY: no write or control commands accepted\"}"));
    return;
  }
  server.send(404, "application/json", F("{\"error\":\"Not found\"}"));
}

// ---------------------------------------------------------------------------
// Arduino setup / loop
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(200);

  randomSeed(esp_random());
  bootTimeMs = millis();
  lastSimUpdateMs = millis();

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_SUBNET);
  bool apStarted = WiFi.softAP(AP_SSID, AP_PASSWORD);

  Serial.println(F("=== Moto-Launch Pro | Set 1 | ESP32 Diagnostic Firmware ==="));
  Serial.print(F("Access Point: "));
  Serial.println(apStarted ? AP_SSID : "FAILED TO START");
  Serial.print(F("IP address:   "));
  Serial.println(WiFi.softAPIP());
  Serial.println(F("Dashboard:    http://192.168.4.1"));
  Serial.println(F("Status JSON:  http://192.168.4.1/api/status"));
  Serial.println(F("READ-ONLY DIAGNOSTIC MODE — NO HARDWARE CONTROL"));

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.onNotFound(handleNotFound);
  server.begin();
}

void loop() {
  server.handleClient();
  updateSimulation();
}
