/*
  ============================================================================
  MOTO-LAUNCH PRO (SET 1) — LOCAL READ-ONLY DIAGNOSTIC BRIDGE
  ----------------------------------------------------------------------------
  Derived from the original "MotoLaunchPro_Bench.ino" (v3 bench-test firmware),
  preserving its project identity, Wi-Fi AP configuration, GPIO input assignments,
  PC817 RPM measurement, and compatible /status JSON endpoint.

  This sketch serves the modern racing-style website from ESP32 LittleFS at
  http://192.168.4.1 so the new dashboard can display REAL RPM from /status.

  SAFETY / SCOPE:
  - READ-ONLY DIAGNOSTIC BRIDGE ONLY.
  - Relay outputs (GPIO 16/17) are forced OFF at boot and NEVER energized.
  - No ignition control, no shift cut, no 2-step launch logic, no tuning writes.
  - No /save, /test, /launch_test, /safe, /stop, or /audible endpoints exist.
  - The original v3 firmware is preserved UNCHANGED in
    firmware/legacy/original-firmware/MotoLaunchPro_Bench.ino.

  Board:  ESP32 Dev Module (Arduino IDE, ESP32 Arduino core by Espressif)
  AP:     QuickShifter_Pro / 12345678  ->  192.168.4.1
  Read:   GET /status  (v3-compatible) and GET /api/status (extended)
  Site:   GET /        (LittleFS data/ folder)
  Portal: Captive portal — phones auto-open http://192.168.4.1 on joining Wi-Fi
  ============================================================================
*/

#if !defined(ESP32)
#error "This sketch requires an ESP32 board. Select Tools > Board > ESP32 Dev Module."
#endif

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <LittleFS.h>

// ---------------------------------------------------------------------------
// Preserved identity & Wi-Fi configuration (from original v3 firmware)
// ---------------------------------------------------------------------------
static const char* DEVICE_NAME  = "Moto-Launch Pro";
static const char* DEVICE_SET   = "Set 1";
static const char* FIRMWARE_VER = "1.0.0-local-bridge";

static const char* AP_SSID      = "QuickShifter_Pro";
static const char* AP_PASSWORD  = "12345678";

static const IPAddress AP_IP(192, 168, 4, 1);
static const IPAddress AP_GATEWAY(192, 168, 4, 1);
static const IPAddress AP_SUBNET(255, 255, 255, 0);

// ---------------------------------------------------------------------------
// Preserved GPIO assignments (unchanged from original v3 firmware)
// Outputs are forced OFF at boot and never activated by this sketch.
// ---------------------------------------------------------------------------
#define PIN_RELAY_CUT   16   // Primary relay — forced OFF only
#define PIN_RELAY_AUX   17   // Secondary relay — forced OFF only
#define PIN_SHIFT_SW    26   // Shift pedal switch (INPUT_PULLUP, active LOW, read-only)
#define PIN_LAUNCH_SW   25   // 2-Step button (INPUT_PULLUP, active LOW, read-only)
#define PIN_PULSER      27   // PC817 optocoupler OUT (RPM pulse, FALLING ISR)

#define RELAY_ACTIVE_HIGH true
#define PULSE_MIN_DT_US     3500UL
#define DEBOUNCE_MS         20UL

// ---------------------------------------------------------------------------
// Runtime state (read-only measurements)
// ---------------------------------------------------------------------------
WebServer server(80);
DNSServer dnsServer;

volatile unsigned long lastPulseUs     = 0;
volatile unsigned long pulseIntervalUs = 0;
unsigned int currentRpm                = 0;

int  lastLaunchState = HIGH;
int  launchStable    = HIGH;
unsigned long bootTimeMs = 0;

// ---------------------------------------------------------------------------
// ISR: PC817 optocoupler pulse counter (identical to original v3)
// ---------------------------------------------------------------------------
void IRAM_ATTR onPulserPulse() {
  unsigned long now = micros();
  unsigned long dt  = now - lastPulseUs;
  if (dt > PULSE_MIN_DT_US) {
    pulseIntervalUs = dt;
  }
  lastPulseUs = now;
}

// ---------------------------------------------------------------------------
// Static website serving from LittleFS
// ---------------------------------------------------------------------------
const char* contentTypeFor(const String& path) {
  if (path.endsWith(".html") || path == "/") return "text/html";
  if (path.endsWith(".css"))  return "text/css";
  if (path.endsWith(".js"))   return "application/javascript";
  if (path.endsWith(".png"))  return "image/png";
  if (path.endsWith(".jpg") || path.endsWith(".jpeg")) return "image/jpeg";
  if (path.endsWith(".svg"))  return "image/svg+xml";
  if (path.endsWith(".ico"))  return "image/x-icon";
  if (path.endsWith(".json")) return "application/json";
  if (path.endsWith(".txt"))  return "text/plain";
  return "application/octet-stream";
}

void serveStatic(const String& uri) {
  String path = (uri == "/") ? "/index.html" : uri;

  // Basic sanitization against path traversal
  if (path.length() > 128 || path.indexOf("..") >= 0 || path[0] != '/') {
    server.send(400, "text/plain", "Bad request");
    return;
  }

  if (!LittleFS.exists(path)) {
    server.send(404, "text/plain", "Not found — upload the website files to LittleFS (data/ folder)");
    return;
  }

  File file = LittleFS.open(path, "r");
  if (!file) {
    server.send(500, "text/plain", "Unable to open file");
    return;
  }
  server.streamFile(file, contentTypeFor(path));
  file.close();
}

// ---------------------------------------------------------------------------
// Read-only diagnostic endpoints
// ---------------------------------------------------------------------------
void handleStatus() {
  // Compatible with the original v3 firmware /status JSON schema
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json",
    "{\"rpm\":" + String(currentRpm) +
    ",\"cutting\":0" +
    ",\"armed\":0" +
    ",\"safe\":1" +
    ",\"launchBtn\":" + String(launchStable == LOW ? 1 : 0) + "}");
}

void handleApiStatus() {
  server.sendHeader("Cache-Control", "no-store");
  unsigned long uptimeSec = (millis() - bootTimeMs) / 1000;

  String json;
  json.reserve(460);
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
  json += F("},\"dataSource\":\"DEVICE (PC817)\",\"simulated\":{\"rpm\":0},");
  json += F("\"sensors\":{\"batteryVoltage\":\"--\",\"temperature\":\"--\"},");
  json += F("\"uptimeSeconds\":");
  json += String(uptimeSec);
  json += F("}");

  server.send(200, "application/json", json);
}

void redirectToPortal() {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("Location", "http://192.168.4.1/");
  server.send(302, "text/plain", "Redirect to Moto-Launch Pro dashboard");
}

void handleNotFound() {
  if (server.method() != HTTP_GET) {
    server.sendHeader("Cache-Control", "no-store");
    server.send(405, "application/json",
                F("{\"error\":\"READ-ONLY: no control or tuning commands accepted\"}"));
    return;
  }

  const String& uri = server.uri();
  // Missing website assets must stay 404 (never redirect HTML into CSS/JS/image requests)
  if (uri.startsWith("/css/") || uri.startsWith("/js/") ||
      uri.startsWith("/assets/") || uri == "/favicon.ico") {
    server.send(404, "text/plain", "Not found");
    return;
  }

  // Captive-portal redirect: any other unknown host/path opens the dashboard
  redirectToPortal();
}

// ---------------------------------------------------------------------------
// Setup
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(300);
  bootTimeMs = millis();

  // Force both relays OFF (active HIGH) — never energized by this sketch
  pinMode(PIN_RELAY_CUT, OUTPUT);
  pinMode(PIN_RELAY_AUX, OUTPUT);
  digitalWrite(PIN_RELAY_CUT, RELAY_ACTIVE_HIGH ? LOW : HIGH);
  digitalWrite(PIN_RELAY_AUX, RELAY_ACTIVE_HIGH ? LOW : HIGH);

  // Read-only inputs, preserved from original v3
  pinMode(PIN_SHIFT_SW,  INPUT_PULLUP);
  pinMode(PIN_LAUNCH_SW, INPUT_PULLUP);
  pinMode(PIN_PULSER,    INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_PULSER), onPulserPulse, FALLING);

  bool fsOk = LittleFS.begin(false);
  if (!fsOk) {
    Serial.println(F("[WARN] LittleFS mount failed — upload website via Tools > ESP32 LittleFS Uploader"));
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_SUBNET);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  // Captive portal: catch-all DNS -> AP IP + DHCP portal URL advertisement
  dnsServer.setTTL(5);
  bool dnsOk = dnsServer.start(53, "*", AP_IP);
  WiFi.AP.enableDhcpCaptivePortal();

  server.on("/status", HTTP_GET, handleStatus);
  server.on("/api/status", HTTP_GET, handleApiStatus);

  // OS captive-portal detection probes -> redirect to the dashboard
  server.on("/generate_204", HTTP_GET, redirectToPortal);   // Android / Chrome
  server.on("/gen_204", HTTP_GET, redirectToPortal);        // Android
  server.on("/hotspot-detect.html", HTTP_GET, redirectToPortal); // Apple
  server.on("/library/test/success.html", HTTP_GET, redirectToPortal); // Apple
  server.on("/ncsi.txt", HTTP_GET, redirectToPortal);       // Windows
  server.on("/connecttest.txt", HTTP_GET, redirectToPortal);// Windows
  server.on("/redirect", HTTP_GET, redirectToPortal);

  server.onNotFound(handleNotFound);
  server.begin();

  Serial.println(F("=== Moto-Launch Pro Set 1 | Local Read-Only Bridge ==="));
  Serial.print(F("AP:      ")); Serial.println(AP_SSID);
  Serial.print(F("IP:      ")); Serial.println(WiFi.softAPIP());
  Serial.print(F("Website: http://192.168.4.1  (LittleFS: "));
  Serial.print(fsOk ? F("OK") : F("MISSING"));
  Serial.println(F(")"));
  Serial.print(F("Portal:  ")); Serial.println(dnsOk ? F("ACTIVE (auto-open)") : F("FAILED"));
  Serial.println(F("Status:  http://192.168.4.1/status"));
  Serial.println(F("READ-ONLY — relays forced OFF, no ignition or launch control"));
}

// ---------------------------------------------------------------------------
// Loop
// ---------------------------------------------------------------------------
void loop() {
  server.handleClient();

  // Real RPM from PC817 pulser (identical validity check to original v3)
  noInterrupts();
  unsigned long interval = pulseIntervalUs;
  unsigned long ageUs    = micros() - lastPulseUs;
  interrupts();
  currentRpm = (interval == 0 || ageUs > 500000UL) ? 0 : (60000000UL / interval);

  // Debounced read-only 2-step button status for /status.launchBtn
  unsigned long now = millis();
  static unsigned long launchChangeMs = 0;
  int launchReading = digitalRead(PIN_LAUNCH_SW);
  if (launchReading != lastLaunchState) {
    launchChangeMs  = now;
    lastLaunchState = launchReading;
  }
  if ((now - launchChangeMs) > DEBOUNCE_MS && launchStable != lastLaunchState) {
    launchStable = lastLaunchState;
  }
}
