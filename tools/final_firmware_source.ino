/*
 * ============================================================================
 * MOTO-LAUNCH PRO (SET 1) — ESP32-WROOM-32E DUAL RELAY FIRMWARE
 * ============================================================================
 * UI: Full Virtual Cockpit + Live Ignition & RPM Oscilloscope (100% offline)
 * Hardware: ESP32-WROOM-32E Dual Relay + PC817 Optocoupler
 * ============================================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

#define PIN_RELAY_CUT   16   // Primary blue relay (Spark Cut)
#define PIN_RELAY_AUX   17   // Secondary blue relay (Launch Cut in dual mode)
#define PIN_SHIFT_SW    26   // Shift pedal pull switch (Active LOW to GND)
#define PIN_LAUNCH_SW   25   // Handlebar 2-Step momentary button (Active LOW)
#define PIN_PULSER      27   // PC817 Optocoupler OUT (RPM signal)

#define RELAY_ACTIVE_HIGH true
#define LAUNCH_BOUNCE_MS 60UL

WebServer server(80);
Preferences prefs;

// Tunable Parameters (Saved in ESP32 Flash)
String bikeModel   = "250cc Motorcycle";
int    bikeCc      = 250;
String bikeIgn     = "AC-CDI"; // "AC-CDI" or "DC-CDI"
String bikeSetup   = "street";
int    idleRpm     = 1350;
int    shiftRpm    = 5500;
int    maxRpm      = 12000;

int    cutMs       = 65;
int    launchRpm   = 6500;
float  maxHoldSec  = 4.0;
int    lockoutMs   = 300;
bool   dualRelayLaunch = true;

// Runtime RPM & Timing State
volatile unsigned long lastPulseUs     = 0;
volatile unsigned long pulseIntervalUs = 0;
unsigned int currentRpm = 0;

bool          cuttingShift   = false;
unsigned long cutEndMs       = 0;
unsigned long lockoutEndMs   = 0;
int           lastShiftState = HIGH;

bool          launchArmed     = false;
unsigned long launchStartMs   = 0;
int           lastLaunchState = HIGH;
bool          benchLaunchTest = false;
unsigned long benchLaunchEndMs = 0;

bool          benchSafeMode     = true;
bool          audibleVerifyMode = false;
unsigned long lastRelayToggleMs = 0;
bool          latchedAuxState   = false;

static inline uint8_t relayLevel(bool engaged) {
  if (RELAY_ACTIVE_HIGH) return engaged ? HIGH : LOW;
  return engaged ? LOW : HIGH;
}

void IRAM_ATTR onPulserPulse() {
  unsigned long now = micros();
  unsigned long dt  = now - lastPulseUs;
  if (dt > 3500) {
    pulseIntervalUs = dt;
    lastPulseUs     = now;
  }
}

void applyRelays(bool cutRelayOn, bool auxRelayOn) {
  unsigned long now = millis();
  if (!dualRelayLaunch) {
    bool combined = cutRelayOn || auxRelayOn;
    if (combined && (now - lastRelayToggleMs) < 15UL) {
      combined = false;
    } else if (combined) {
      lastRelayToggleMs = now;
    }
    digitalWrite(PIN_RELAY_AUX, relayLevel(false));
    digitalWrite(PIN_RELAY_CUT, relayLevel(combined));
    return;
  }
  digitalWrite(PIN_RELAY_CUT, relayLevel(cutRelayOn));
  digitalWrite(PIN_RELAY_AUX, relayLevel(auxRelayOn));
}

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>Moto-Launch Pro</title>
<style>
  :root{
    --bg:#060b16;
    --card:#0b1326;
    --card-2:#0f1930;
    --line:#1b4f8c;
    --line-dim:#1c3152;
    --txt:#f1f5f9;
    --muted:#8aa0bf;
    --org:#f59e0b;
    --org2:#fb923c;
    --cyan:#38bdf8;
    --grn:#10b981;
    --pur:#a855f7;
    --red:#ef4444;
  }
  *{box-sizing:border-box;-webkit-tap-highlight-color:transparent;user-select:none}
  body{
    margin:0;
    background:radial-gradient(circle at 70% 10%,#0d2244 0%,#060b16 55%);
    color:var(--txt);
    font-family:'Segoe UI',Roboto,Helvetica,Arial,sans-serif;
    min-height:100vh;
    padding:10px;
    position:relative;
    overflow-x:hidden;
  }
  .bg-logo{
    position:fixed;
    inset:0;
    display:flex;
    align-items:center;
    justify-content:center;
    pointer-events:none;
    z-index:0;
    opacity:0.065;
  }
  .bg-logo svg{
    width:min(82vw,680px);
    height:auto;
    filter:saturate(1.1);
  }
  .bg-logo img{
    width:min(82vw,680px);
    height:auto;
    object-fit:contain;
    filter:saturate(1.1);
  }
  .brand-logo-img{
    width:96px;
    height:54px;
    object-fit:contain;
    border-radius:6px;
  }
  .mono{font-family:ui-monospace,SFMono-Regular,Consolas,monospace;font-variant-numeric:tabular-nums}
  .wrap{max-width:1180px;margin:0 auto;display:flex;flex-direction:column;gap:12px;position:relative;z-index:1}

  /* Header */
  header{
    display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:10px;
    padding:10px 16px;
    background:linear-gradient(90deg,#081124,#0d1b36,#081124);
    border:1px solid var(--line);
    border-radius:12px;
    box-shadow:0 0 18px rgba(56,189,248,.12);
  }
  .brand{display:flex;align-items:center;gap:12px}
  .brand h1{margin:0;font-size:21px;font-weight:900;font-style:italic;letter-spacing:.03em;line-height:1}
  .brand h1 span{color:var(--org2)}
  .brand small{display:block;font-size:10px;color:var(--muted);letter-spacing:.12em;margin-top:3px}
  .pills{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
  .pill{
    display:inline-flex;align-items:center;gap:6px;
    padding:5px 11px;border-radius:999px;font-size:10px;font-weight:800;letter-spacing:.06em;
    background:#071225;border:1px solid var(--line-dim);
  }
  .pill .dot{width:8px;height:8px;border-radius:50%}
  .pill.g{border-color:#10b98188;color:#6ee7b7}.pill.g .dot{background:var(--grn)}
  .pill.b{border-color:#38bdf888;color:#7dd3fc}.pill.b .dot{background:var(--cyan)}
  .pill.p{border-color:#a855f788;color:#d8b4fe}.pill.p .dot{background:var(--pur)}
  .stripes{display:flex;gap:6px;margin-left:6px}
  .stripes i{display:block;width:12px;height:20px;transform:skewX(-24deg);border-radius:2px}

  /* Grid Layout */
  .grid{display:grid;grid-template-columns:360px 1fr;gap:12px;align-items:start}
  @media(max-width:920px){.grid{grid-template-columns:1fr}}
  .col{display:flex;flex-direction:column;gap:12px}

  /* Cards */
  .card{
    background:linear-gradient(180deg,#0c172e 0%,#081020 100%);
    border:1px solid var(--line);
    border-radius:12px;
    padding:14px;
    box-shadow:0 0 16px rgba(14,165,233,.08),inset 0 0 0 1px rgba(56,189,248,.08);
  }
  .card-hd{display:flex;align-items:center;justify-content:space-between;gap:8px;margin-bottom:10px}
  .card-hd h2{margin:0;font-size:13px;font-weight:700;color:#e2e8f0;display:flex;align-items:center;gap:8px}
  .badge-on{padding:3px 10px;border-radius:6px;font-size:10px;font-weight:800;background:#052e23;color:#34d399;border:1px solid #10b98188}
  .badge-bl{padding:3px 10px;border-radius:6px;font-size:10px;font-weight:800;background:#0b2547;color:#7dd3fc;border:1px solid #38bdf888}

  /* Status mini grid */
  .hw-grid{
    display:grid;grid-template-columns:1fr 1fr 1fr;gap:0;
    border-top:1px solid var(--line-dim);border-bottom:1px solid var(--line-dim);
    padding:10px 0;margin-bottom:10px;text-align:center;
  }
  .hw-grid>div{border-right:1px solid var(--line-dim);padding:0 6px}
  .hw-grid>div:last-child{border-right:0}
  .hw-grid small{display:block;font-size:9px;color:var(--muted);margin-bottom:4px;letter-spacing:.05em}
  .hw-grid b{font-size:11px;font-weight:800}
  .auto-row{display:flex;align-items:center;justify-content:space-between;font-size:11px;margin-bottom:12px}

  /* OLED Preview */
  .oled{
    background:#020612;
    border:1px solid #1d4ed8;
    border-radius:8px;
    padding:10px 12px;
    box-shadow:inset 0 0 18px rgba(56,189,248,.18);
  }
  .oled-row{display:flex;justify-content:space-between;align-items:center;font-size:11px;margin-bottom:8px}
  .oled-row:last-child{margin-bottom:0}
  .oled-big{font-size:17px;font-weight:900}

  /* Sliders */
  .sl-grp{margin-bottom:14px}
  .sl-top{display:flex;justify-content:space-between;font-size:12px;font-weight:700;margin-bottom:6px}
  input[type=range].s{
    -webkit-appearance:none;width:100%;height:7px;border-radius:999px;background:#1e293b;outline:none;border:1px solid #334155;
  }
  input[type=range].s::-webkit-slider-thumb{
    -webkit-appearance:none;width:18px;height:18px;border-radius:50%;cursor:pointer;border:2px solid #fff;
  }
  input[type=range].s.org::-webkit-slider-thumb{background:var(--org);box-shadow:0 0 8px var(--org)}
  input[type=range].s.cyn::-webkit-slider-thumb{background:var(--cyan);box-shadow:0 0 8px var(--cyan)}
  input[type=range].s.pur::-webkit-slider-thumb{background:var(--pur);box-shadow:0 0 8px var(--pur)}
  input[type=range].s.wht::-webkit-slider-thumb{background:#f8fafc;width:22px;height:22px;box-shadow:0 0 10px #fff}
  .sl-sub{display:flex;justify-content:space-between;font-size:10px;color:var(--muted);margin-top:4px}

  /* Bottom CDI Toggle Row */
  .tune-bot{display:grid;grid-template-columns:1fr 1fr;gap:12px;align-items:end}
  .cdi-box{display:grid;grid-template-columns:1fr 1fr;gap:6px;margin-top:5px}
  .cdi-btn{
    padding:7px 4px;border-radius:6px;font-size:11px;font-weight:800;cursor:pointer;
    background:#0f172a;color:#94a3b8;border:1px solid #334155;
  }
  .cdi-btn.active{background:#10b981;color:#022c22;border-color:#34d399;box-shadow:0 0 10px rgba(16,185,129,.4)}

  /* Right Cockpit */
  .cockpit-top{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:10px;margin-bottom:8px}
  .stats{display:flex;gap:8px}
  .stat{
    min-width:68px;padding:6px 10px;border-radius:8px;text-align:center;
    background:#071225;border:1px solid var(--line-dim);
  }
  .stat small{display:block;font-size:9px;color:var(--muted);letter-spacing:.08em}
  .stat b{font-size:18px;font-weight:900}
  .stat.gear{border-color:#f59e0b88}.stat.gear b{color:var(--org2)}

  .rpm-line{display:flex;justify-content:space-between;align-items:baseline;margin:4px 0 8px}
  .rpm-num{font-size:48px;font-weight:900;letter-spacing:-.02em;line-height:1;color:#fff}
  .rpm-num span{font-size:18px;color:#cbd5e1;font-weight:700;margin-left:6px}
  .rpm-max{font-size:12px;color:#cbd5e1;font-weight:700}

  .rpm-bar-bg{
    position:relative;height:18px;border-radius:6px;overflow:hidden;
    background:#040914;border:1px solid #1e3a5f;
  }
  .rpm-fill{
    height:100%;width:12%;
    background:linear-gradient(90deg,#22c55e 0%,#eab308 55%,#f97316 80%,#ef4444 100%);
    transition:width .06s linear;
  }
  .rpm-mark{
    position:absolute;top:0;bottom:0;width:2px;background:#38bdf8;box-shadow:0 0 8px #38bdf8;z-index:2;
  }
  .rpm-mark-lbl{
    position:absolute;top:1px;transform:translateX(6px);font-size:10px;font-weight:800;color:#7dd3fc;z-index:3;
  }
  .rpm-ticks{display:flex;justify-content:space-between;font-size:10px;color:#94a3b8;margin-top:5px}

  /* Twist Grip */
  .grip-box{
    margin-top:12px;padding:12px;border-radius:10px;
    background:#071225;border:1px solid var(--line-dim);
  }
  .grip-hd{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:8px;margin-bottom:10px}
  .grip-btns{display:flex;gap:8px;align-items:center}
  .grip-vis{display:grid;grid-template-columns:1.6fr 1fr;gap:10px;align-items:center;margin-bottom:10px}
  @media(max-width:600px){.grip-vis{grid-template-columns:1fr}}
  .knurl{
    position:relative;height:36px;border-radius:8px;overflow:hidden;
    background:repeating-linear-gradient(90deg,#111827 0,#111827 5px,#1e293b 5px,#1e293b 7px);
    border:1px solid #334155;display:flex;align-items:center;padding:0 10px;justify-content:space-between;
  }
  .knurl-bar{
    position:absolute;top:0;bottom:0;left:0;width:0%;
    background:linear-gradient(90deg,rgba(245,158,11,.15),rgba(245,158,11,.45));
    border-right:3px solid #fbbf24;pointer-events:none;
  }
  .carb-box{
    background:#040914;border:1px solid #1e293b;border-radius:8px;padding:6px 10px;
  }
  .carb-bg{height:6px;border-radius:99px;background:#1e293b;overflow:hidden;margin-top:5px}
  .carb-fill{height:100%;width:0%;background:linear-gradient(90deg,#38bdf8,#10b981);transition:width .06s linear}
  .btn-sm{
    padding:6px 12px;border-radius:6px;font-size:11px;font-weight:800;cursor:pointer;
    background:#0f2342;color:#7dd3fc;border:1px solid #38bdf888;
  }
  .btn-sm.wot{background:#451a03;color:#fdba74;border-color:#f59e0b}
  .btn-sm.wot:active{background:#f59e0b;color:#000}

  /* Big Action Cards */
  .big-btns{display:grid;grid-template-columns:1fr 1fr 1fr;gap:10px;margin-top:12px}
  @media(max-width:600px){.big-btns{grid-template-columns:1fr}}
  .big-btn{
    padding:12px;border-radius:10px;cursor:pointer;text-align:left;color:#fff;
    border:1px solid var(--line-dim);background:#071225;transition:transform .08s,border-color .15s;
  }
  .big-btn:active{transform:scale(.98)}
  .big-btn .bt-hd{display:flex;align-items:center;justify-content:space-between;gap:6px;margin-bottom:6px}
  .big-btn strong{font-size:12px;font-weight:900;letter-spacing:.04em}
  .big-btn .key{font-size:9px;font-weight:800;padding:2px 6px;border-radius:4px;background:rgba(255,255,255,.08);border:1px solid rgba(255,255,255,.15);color:#cbd5e1}
  .big-btn small{display:block;font-size:10.5px;color:#94a3b8;line-height:1.35}
  .big-btn.play{background:linear-gradient(180deg,#08203a,#061426);border-color:#0284c7}
  .big-btn.play strong{color:#7dd3fc}
  .big-btn.play.armed{border-color:#38bdf8;box-shadow:0 0 14px rgba(56,189,248,.28)}
  .big-btn.gear{background:linear-gradient(180deg,#2c1606,#170c04);border-color:#d97706}
  .big-btn.gear strong{color:#fdba74}
  .big-btn.reset{background:linear-gradient(180deg,#111a2c,#090f1d);border-color:#334155}
  .scope-legend{display:flex;gap:12px;font-size:10px;font-weight:700}
  .scope-legend i{display:inline-block;width:10px;height:10px;border-radius:2px;margin-right:4px;vertical-align:middle}
  canvas#scope{width:100%;height:150px;display:block;border-radius:8px;background:#040914;border:1px solid #1e293b;margin-top:8px}
  .statusbar{
    display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:8px;
    padding:9px 14px;border-radius:10px;background:#081124;border:1px solid var(--line-dim);font-size:11px;
  }
  .toast{
    position:fixed;bottom:18px;left:50%;transform:translateX(-50%) translateY(10px);
    background:#10b981;color:#022c22;font-weight:900;font-size:12px;padding:9px 18px;border-radius:999px;
    opacity:0;pointer-events:none;transition:all .2s;z-index:50;
  }
  .toast.show{opacity:1;transform:translateX(-50%) translateY(0)}
</style>
</head>
<body>
<div class="bg-logo" aria-hidden="true">
<img src="/logo.png" alt="Moto Launch Pro Logo" style="max-width: 250px; height: auto;">
</div>
<div class="wrap">
  <header>
    <div class="brand">
      <img class="brand-logo-img" src="/logo.png" alt="Moto-Launch Pro">
      <div>
        <h1>MOTO-LAUNCH <span>PRO</span></h1>
        <small>SET 1 • PERFORMANCE MANAGEMENT</small>
      </div>
    </div>
    <div class="pills">
      <span class="pill g"><i class="dot"></i>ESP32: ONLINE</span>
      <span id="modePill" class="pill b"><i class="dot"></i>MODE: SIMULATION</span>
      <span class="pill p"><i class="dot"></i>INPUT: VIRTUAL</span>
      <div class="stripes">
        <i style="background:#1e3a5f"></i>
        <i style="background:#ea580c"></i>
        <i style="background:#f97316"></i>
      </div>
    </div>
  </header>

  <div class="grid">
    <!-- LEFT COLUMN -->
    <div class="col">
      <!-- Hardware & OLED Card -->
      <section class="card">
        <div class="card-hd">
          <div>
            <span class="badge-bl mono" style="margin-bottom:5px;display:inline-block">SET 1 • PRO KIT (~₱550–₱700)</span>
            <h2>ESP32-WROOM DC 5-60V Relay + PC817</h2>
          </div>
          <span class="mono" style="font-size:10px;color:#64748b;display:flex;align-items:center;gap:5px"><i id="ssrDot" style="width:8px;height:8px;border-radius:50%;background:#334155;display:inline-block"></i>SSR OUT</span>
        </div>
        <div class="hw-grid mono">
          <div><small>RELAY MODE</small><b id="relayModeLbl" style="color:#34d399">NO / AC-KILL</b></div>
          <div><small>2-STEP TIMER</small><b id="stepTimerLbl" style="color:#e2e8f0">STANDBY</b></div>
          <div><small>PULSER IN</small><b style="color:#fbbf24">PC817 ACTIVE</b></div>
        </div>
        <div class="auto-row mono">
          <span>Auto-Off Limit: <b id="autoLimitTxt" style="color:#38bdf8">%HOLD%s</b></span>
          <span class="badge-on">READY</span>
        </div>

        <div class="card-hd" style="margin-bottom:6px">
          <h2 style="font-size:12px">Optional 0.96" I2C OLED Display</h2>
          <span class="badge-bl">OLED: ON</span>
        </div>
        <div class="oled mono">
          <div class="oled-row">
            <span style="color:#94a3b8">QS CUT: <b id="oledCut" style="color:#fff">%CUT%ms</b></span>
            <span style="color:#7dd3fc">MAX HOLD: <b id="oledHold">%HOLD%s</b></span>
          </div>
          <div class="oled-row">
            <div><small style="color:#94a3b8;display:block">2-STEP TARGET</small><span id="oledTarget" class="oled-big" style="color:#fb923c">%RPM% RPM</span></div>
            <div style="text-align:right"><small style="color:#94a3b8;display:block">LIVE RPM</small><span id="oledRpm" class="oled-big" style="color:#34d399">%IDLE%</span></div>
          </div>
        </div>
      </section>

      <!-- Wi-Fi Tuning Card -->
      <section class="card">
        <div class="card-hd">
          <h2>Wi-Fi: QuickShifter_Pro <small class="mono" style="color:var(--muted);font-weight:500">192.168.4.1</small></h2>
          <span class="badge-on">CONNECTED</span>
        </div>

        <div class="sl-grp">
          <div class="sl-top"><span>Quick Shift Cut Time</span><span id="valCut" class="mono" style="color:#fb923c">%CUT% ms</span></div>
          <input id="sCut" class="s org" type="range" min="30" max="150" step="5" value="%CUT%">
          <div class="sl-sub mono"><span>30ms (Race)</span><span>80ms (Street)</span><span>150ms</span></div>
        </div>

        <div class="sl-grp">
          <div class="sl-top"><span>2-Step Launch Rev Limit</span><span id="valRpm" class="mono" style="color:#38bdf8">%RPM% RPM</span></div>
          <input id="sRpm" class="s cyn" type="range" min="3000" max="10000" step="250" value="%RPM%">
          <div class="sl-sub mono"><span>3000 RPM</span><span>6500 RPM</span><span>10000 RPM</span></div>
        </div>

        <div class="sl-grp">
          <div class="sl-top"><span>2-Step Auto-Off Timer</span><span id="valHold" class="mono" style="color:#38bdf8">%HOLD%s</span></div>
          <input id="sHold" class="s pur" type="range" min="0" max="10" step="0.5" value="%HOLD%">
          <div class="sl-sub mono"><span>0 s (Hold)</span><span>4.0s (Safe)</span><span>10.0s</span></div>
        </div>

        <div class="tune-bot">
          <div>
            <div class="sl-top" style="margin-bottom:4px"><span>Lockout</span><span id="valLock" class="mono" style="color:#c084fc">%LOCK%ms</span></div>
            <input id="sLock" class="s pur" type="range" min="150" max="600" step="50" value="%LOCK%">
          </div>
          <div>
            <div style="font-size:11px;font-weight:700;color:#cbd5e1">CDI Ignition Type</div>
            <div class="cdi-box">
              <button id="btnAc" class="cdi-btn">AC GND</button>
              <button id="btnDc" class="cdi-btn">DC 12V</button>
            </div>
          </div>
        </div>

        <button id="saveBtn" class="btn-sm" style="width:100%;margin-top:12px;padding:10px;background:#0ea5e9;color:#02182b;border:0;font-size:12px">
          SAVE SETTINGS TO ESP32 FLASH
        </button>
      </section>
    </div>

    <!-- RIGHT COLUMN -->
    <div class="col">
      <!-- Virtual Cockpit -->
      <section class="card">
        <div class="cockpit-top">
          <h2 style="margin:0;font-size:15px">%MODEL% — Virtual Cockpit</h2>
          <div class="stats mono">
            <div class="stat"><small>LOAD</small><b id="statLoad" style="color:#38bdf8">5%</b></div>
            <div class="stat"><small>SPEED</small><b id="statSpd">0</b></div>
            <div class="stat gear"><small>GEAR</small><b id="statGear">1</b></div>
          </div>
        </div>

        <div class="rpm-line mono">
          <div id="rpmBig" class="rpm-num">1,350<span>RPM</span></div>
          <div class="rpm-max">MAX: %MAX%</div>
        </div>

        <div class="rpm-bar-bg">
          <div id="rpmFill" class="rpm-fill"></div>
          <div id="rpmMark" class="rpm-mark" style="left:54%"></div>
          <div id="rpmMarkLbl" class="rpm-mark-lbl mono" style="left:54%">2-STEP</div>
        </div>
        <div class="rpm-ticks mono"><span>0</span><span>2k</span><span>4k</span><span>6k</span><span>8k</span><span>10k</span><span style="color:#f87171">12k</span></div>

        <!-- Right-hand Twist Grip -->
        <div class="grip-box">
          <div class="grip-hd">
            <span class="mono" style="font-size:12px;font-weight:700">RIGHT-HAND TWIST GRIP: <b id="gripPct" style="color:#fb923c">0%</b> <small style="color:var(--muted)">(<span id="gripDeg">0</span>° / 65°)</small></span>
            <div class="grip-btns">
              <button id="blipBtn" class="btn-sm">Blip Tap</button>
              <button id="wotBtn" class="btn-sm wot">Hold WOT (100%) [W]</button>
            </div>
          </div>
          <div class="grip-vis">
            <div class="knurl">
              <div id="knurlBar" class="knurl-bar"></div>
              <span class="mono" style="font-size:10px;color:#94a3b8;position:relative;z-index:1">GRIP</span>
              <span class="mono" style="font-size:10px;color:#e2e8f0;font-weight:800;position:relative;z-index:1">TWIST</span>
            </div>
            <div class="carb-box mono">
              <div style="display:flex;justify-content:space-between;font-size:10px;color:#94a3b8"><span>CARB SLIDE</span><b id="carbPct" style="color:#34d399">0%</b></div>
              <div class="carb-bg"><div id="carbFill" class="carb-fill"></div></div>
            </div>
          </div>
          <input id="gasSlider" class="s wht" type="range" min="0" max="100" value="0">
          <div class="sl-sub mono"><span>0% Idle / Return Spring</span><span>35% Cruise</span><span>75% Mid-Range</span><span>100% Wide Open</span></div>
        </div>

        <!-- Big Actions -->
        <div class="big-btns">
          <button id="launchCardBtn" class="big-btn play">
            <div class="bt-hd"><strong id="launchCardTitle">2-STEP LAUNCH</strong><span class="key mono">TAP [L]</span></div>
            <small>1 tap arms at <b id="launchCardRpm" style="color:#e2e8f0">%RPM%</b> RPM (<b id="launchCardHold">%HOLD%s</b> max). Auto-off on Shift Up.</small>
          </button>
          <button id="gearUpBtn" class="big-btn gear">
            <div class="bt-hd"><strong>SHIFT UP ▲</strong><span class="key mono">TAP [↑]</span></div>
            <small>Triggers <b id="shiftCardCut" style="color:#fdba74">%CUT%ms</b> spark cut.</small>
          </button>
          <button id="gearDownBtn" class="big-btn reset">
            <div class="bt-hd"><strong>SHIFT DOWN ▼</strong><span class="key mono">TAP [↓]</span></div>
            <small>Step down gear (6 → 1) to test upshifts again.</small>
          </button>
        </div>
      </section>

      <!-- Live Ignition & RPM Oscilloscope -->
      <section class="card">
        <div class="card-hd" style="margin-bottom:2px">
          <div>
            <h2 style="font-size:13px">LIVE IGNITION &amp; RPM OSCILLOSCOPE</h2>
            <small style="color:var(--muted);font-size:10px">Comparing quick-shift cut pulses vs. 2-step launch bounce</small>
          </div>
          <div class="scope-legend">
            <span style="color:#34d399"><i style="background:#34d399"></i>Spark</span>
            <span style="color:#fb923c"><i style="background:#fb923c"></i>RPM</span>
            <span style="color:#38bdf8"><i style="background:#38bdf8"></i>Trigger</span>
          </div>
        </div>
        <canvas id="scope" width="760" height="150"></canvas>
      </section>

      <div class="statusbar mono">
        <span>STATUS: <b id="statusTxt" style="color:#34d399">● System Ready</b></span>
        <span style="color:var(--muted)">SET 1 active. Ready for shift or 2-step launch.</span>
      </div>
    </div>
  </div>
</div>
<div id="toast" class="toast">Saved to ESP32</div>

<script>
const sCut=document.getElementById('sCut'),sRpm=document.getElementById('sRpm'),
      sHold=document.getElementById('sHold'),sLock=document.getElementById('sLock'),
      gasSlider=document.getElementById('gasSlider'),btnAc=document.getElementById('btnAc'),btnDc=document.getElementById('btnDc');

let ignMode='%IGN%',maxRpm=%MAX%,idleRpm=%IDLE%,running=false;
const bike={rpm:idleRpm,gear:1,gas:0,speed:0,spark:true,trig:false,cutting:false,cutEnd:0,lockEnd:0,launchArmed:false,launchStart:0,lastBounce:0};
const gearRatios=[0,2.75,1.98,1.54,1.26,1.07,0.94];
const histLen=160;
const hRpm=new Array(histLen).fill(idleRpm),hSpk=new Array(histLen).fill(1),hTrg=new Array(histLen).fill(0);

function toast(m){const t=document.getElementById('toast');t.textContent=m;t.classList.add('show');setTimeout(()=>t.classList.remove('show'),1800);}
function setIgn(m){
  ignMode=m;
  btnAc.classList.toggle('active',m==='AC-CDI');
  btnDc.classList.toggle('active',m==='DC-CDI');
  document.getElementById('relayModeLbl').textContent=m==='AC-CDI'?'NO / AC-KILL':'NC / DC-12V';
}
function syncUI(){
  const cut=Number(sCut.value),rpm=Number(sRpm.value),hold=Number(sHold.value),lock=Number(sLock.value);
  document.getElementById('valCut').textContent=cut+' ms';
  document.getElementById('oledCut').textContent=cut+'ms';
  document.getElementById('valRpm').textContent=rpm+' RPM';
  document.getElementById('oledTarget').textContent=rpm+' RPM';
  document.getElementById('valHold').textContent=hold===0?'0 s':hold.toFixed(1)+'s';
  document.getElementById('oledHold').textContent=hold===0?'OFF':hold.toFixed(1)+'s';
  document.getElementById('autoLimitTxt').textContent=hold===0?'OFF':hold.toFixed(1)+'s';
  document.getElementById('valLock').textContent=lock+'ms';
  document.getElementById('launchCardRpm').textContent=rpm;
  document.getElementById('launchCardHold').textContent=hold===0?'HOLD':hold.toFixed(1)+'s';
  document.getElementById('shiftCardCut').textContent=cut+'ms';
  const pct=Math.min(96,(rpm/maxRpm)*100);
  document.getElementById('rpmMark').style.left=pct+'%';
  document.getElementById('rpmMarkLbl').style.left=pct+'%';
  setIgn(ignMode);
}
function setGas(v){
  bike.gas=Number(v);gasSlider.value=bike.gas;
  document.getElementById('gripPct').textContent=bike.gas+'%';
  document.getElementById('gripDeg').textContent=Math.round((bike.gas/100)*65);
  document.getElementById('statLoad').textContent=Math.max(5,bike.gas)+'%';
  document.getElementById('knurlBar').style.width=bike.gas+'%';
  document.getElementById('carbPct').textContent=bike.gas+'%';
  document.getElementById('carbFill').style.width=bike.gas+'%';
}
const cvs=document.getElementById('scope'),ctx=cvs.getContext('2d');
function drawScope(){
  const w=cvs.width,h=cvs.height;
  ctx.clearRect(0,0,w,h);
  ctx.strokeStyle='#13233d';ctx.lineWidth=1;
  for(let i=0;i<=6;i++){const y=(h/6)*i;ctx.beginPath();ctx.moveTo(0,y);ctx.lineTo(w,y);ctx.stroke();}
  for(let i=0;i<=10;i++){const x=(w/10)*i;ctx.beginPath();ctx.moveTo(x,0);ctx.lineTo(x,h);ctx.stroke();}
  const plot=(arr,col,scaleFn)=>{
    ctx.strokeStyle=col;ctx.lineWidth=2;ctx.beginPath();
    for(let i=0;i<arr.length;i++){
      const x=(i/(arr.length-1))*w,y=scaleFn(arr[i]);
      if(i===0)ctx.moveTo(x,y);else ctx.lineTo(x,y);
    }
    ctx.stroke();
  };
  plot(hRpm,'#fb923c',v=>h-12-((v/maxRpm)*(h-24)));
  plot(hSpk,'#34d399',v=>v?18:h-18);
  plot(hTrg,'#38bdf8',v=>v?h-38:h-10);
}
let lastTs=performance.now();
function loop(now){
  const dt=Math.min(0.05,(now-lastTs)/1000);lastTs=now;
  if(bike.cutting&&now>=bike.cutEnd){bike.cutting=false;bike.spark=true;bike.trig=false;}
  const tgt=idleRpm+(bike.gas/100)*(maxRpm-idleRpm);
  if(running||bike.gas>0||bike.cutting){
    if(!bike.spark)bike.rpm-=2600*dt;
    else if(bike.gas>2)bike.rpm+=(tgt-bike.rpm)*Math.min(1,dt*(5.2/(1+(bike.gear-1)*0.14)));
    else bike.rpm+=(idleRpm-bike.rpm)*Math.min(1,dt*4.0);
  }
  const hl=Number(sHold.value),lt=Number(sRpm.value);
  if(bike.launchArmed&&!bike.cutting){
    if(hl>0&&(now-bike.launchStart)/1000>=hl){bike.launchArmed=false;bike.spark=true;}
    else if(bike.rpm>=lt){if(now-bike.lastBounce>55){bike.lastBounce=now;bike.spark=!bike.spark;bike.trig=!bike.spark;}}
    else{bike.spark=true;bike.trig=false;}
  }else if(!bike.cutting&&bike.rpm>=maxRpm){bike.spark=false;bike.rpm=maxRpm-150;}
  else if(!bike.cutting){bike.spark=true;bike.trig=false;}
  bike.rpm=Math.max(idleRpm,Math.min(maxRpm,bike.rpm));
  bike.speed+=((bike.rpm/1000)*(bike.gear*2.4)-bike.speed)*Math.min(1,dt*4);

  document.getElementById('rpmBig').innerHTML=Math.round(bike.rpm).toLocaleString()+'<span>RPM</span>';
  document.getElementById('oledRpm').textContent=Math.round(bike.rpm);
  document.getElementById('statGear').textContent=bike.gear;
  document.getElementById('statSpd').textContent=Math.round(bike.speed);
  document.getElementById('rpmFill').style.width=Math.min(100,(bike.rpm/maxRpm)*100)+'%';
  document.getElementById('stepTimerLbl').textContent=bike.launchArmed?'ARMED':'STANDBY';
  document.getElementById('launchCardBtn').classList.toggle('armed',bike.launchArmed);
  document.getElementById('ssrDot').style.background=bike.spark?'#334155':'#ef4444';

  hRpm.shift();hRpm.push(bike.rpm);
  hSpk.shift();hSpk.push(bike.spark?1:0);
  hTrg.shift();hTrg.push(bike.trig?1:0);
  drawScope();
  requestAnimationFrame(loop);
}

[sCut,sRpm,sHold,sLock].forEach(e=>e.addEventListener('input',syncUI));
btnAc.addEventListener('click',()=>setIgn('AC-CDI'));
btnDc.addEventListener('click',()=>setIgn('DC-CDI'));
gasSlider.addEventListener('input',e=>setGas(e.target.value));
function toggleLaunch(){
  bike.launchArmed=!bike.launchArmed;
  if(bike.launchArmed){bike.launchStart=performance.now();document.getElementById('statusTxt').textContent='● 2-Step ARMED at '+sRpm.value+' RPM';}
  else{document.getElementById('statusTxt').textContent='● 2-Step STANDBY';}
}
function doShiftUp(){
  const now=performance.now();if(now<bike.lockEnd||bike.gear>=6)return;
  bike.launchArmed=false;bike.cutting=true;bike.spark=false;bike.trig=true;
  bike.cutEnd=now+Number(sCut.value);bike.lockEnd=now+Number(sCut.value)+Number(sLock.value);
  fetch('/test').catch(()=>{});
  const o=gearRatios[bike.gear];bike.gear++;
  bike.rpm=Math.max(idleRpm,bike.rpm*(gearRatios[bike.gear]/o));
  document.getElementById('statusTxt').textContent='● Quick Shift Cut ('+sCut.value+'ms)';
}
function doShiftDown(){
  if(bike.gear>1){const o=gearRatios[bike.gear];bike.gear--;bike.rpm=Math.min(maxRpm,bike.rpm*(gearRatios[bike.gear]/o));}
  document.getElementById('statusTxt').textContent='● Downshifted to Gear '+bike.gear;
}
document.getElementById('launchCardBtn').addEventListener('click',toggleLaunch);
document.getElementById('gearUpBtn').addEventListener('click',doShiftUp);
document.getElementById('gearDownBtn').addEventListener('click',doShiftDown);
window.addEventListener('keydown',e=>{
  if(e.target.tagName==='INPUT')return;
  if(e.key==='l'||e.key==='L')toggleLaunch();
  else if(e.key==='ArrowUp')doShiftUp();
  else if(e.key==='ArrowDown')doShiftDown();
  else if(e.key==='w'||e.key==='W')setGas(100);
});
window.addEventListener('keyup',e=>{if(e.key==='w'||e.key==='W')setGas(0);});
document.getElementById('saveBtn').addEventListener('click',async()=>{
  const q=`/save?cut=${sCut.value}&rpm=${sRpm.value}&hold=${sHold.value}&lock=${sLock.value}&ign=${encodeURIComponent(ignMode)}`;
  try{const r=await fetch(q);if(!r.ok)throw 0;toast('Saved to ESP32 Flash');}catch(_){toast('Save failed');}
});
syncUI();requestAnimationFrame(loop);
</script>
</body>
</html>
)rawliteral";

void handleRoot() {
  String page = FPSTR(INDEX_HTML);
  page.replace("%MODEL%", bikeModel);
  page.replace("%IDLE%",  String(idleRpm));
  page.replace("%MAX%",   String(maxRpm));
  page.replace("%CUT%",   String(cutMs));
  page.replace("%RPM%",   String(launchRpm));
  page.replace("%HOLD%",  String(maxHoldSec, 1));
  page.replace("%LOCK%",  String(lockoutMs));
  page.replace("%IGN%",   bikeIgn);
  server.send(200, "text/html", page);
}

void handleSave() {
  if (server.hasArg("cut"))   cutMs      = constrain(server.arg("cut").toInt(), 30, 150);
  if (server.hasArg("rpm"))   launchRpm  = constrain(server.arg("rpm").toInt(), 3000, 10000);
  if (server.hasArg("hold"))  maxHoldSec = constrain(server.arg("hold").toFloat(), 0.0f, 10.0f);
  if (server.hasArg("lock"))  lockoutMs  = constrain(server.arg("lock").toInt(), 150, 600);
  if (server.hasArg("ign"))   bikeIgn    = server.arg("ign");

  prefs.putInt("cut", cutMs);
  prefs.putInt("rpm", launchRpm);
  prefs.putFloat("hold", maxHoldSec);
  prefs.putInt("lock", lockoutMs);
  prefs.putString("ign", bikeIgn);
  server.send(200, "text/plain", "OK");
}

void handleTest() {
  unsigned long now = millis();
  launchArmed  = false;
  cuttingShift = true;
  cutEndMs     = now + (unsigned long)cutMs;
  lockoutEndMs = now + (unsigned long)cutMs + (unsigned long)lockoutMs;
  applyRelays(true, false);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleStopAll() {
  cuttingShift = false;
  launchArmed = false;
  benchLaunchTest = false;
  latchedAuxState = false;
  applyRelays(false, false);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "{\"ok\":true}");
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_RELAY_CUT, OUTPUT);
  pinMode(PIN_RELAY_AUX, OUTPUT);
  applyRelays(false, false);

  pinMode(PIN_SHIFT_SW,  INPUT_PULLUP);
  pinMode(PIN_LAUNCH_SW, INPUT_PULLUP);
  pinMode(PIN_PULSER,    INPUT_PULLUP);

  prefs.begin("motolaunch", false);
  cutMs      = prefs.getInt("cut", 65);
  launchRpm  = prefs.getInt("rpm", 6500);
  maxHoldSec = prefs.getFloat("hold", 4.0f);
  lockoutMs  = prefs.getInt("lock", 300);
  bikeIgn    = prefs.getString("ign", "AC-CDI");

  attachInterrupt(digitalPinToInterrupt(PIN_PULSER), onPulserPulse, FALLING);

  WiFi.softAP("QuickShifter_Pro", "12345678");
  server.on("/", handleRoot);
  server.on("/save", handleSave);
  server.on("/test", handleTest);
  server.on("/stop", handleStopAll);
  server.begin();
}

void loop() {
  server.handleClient();
  unsigned long now = millis();

  noInterrupts();
  unsigned long interval = pulseIntervalUs;
  unsigned long ageUs    = micros() - lastPulseUs;
  interrupts();
  currentRpm = (interval == 0 || ageUs > 500000UL) ? 0 : (60000000UL / interval);

  int shiftState = digitalRead(PIN_SHIFT_SW);
  if (lastShiftState == HIGH && shiftState == LOW && now > lockoutEndMs) {
    launchArmed  = false;
    cuttingShift = true;
    cutEndMs     = now + (unsigned long)cutMs;
    lockoutEndMs = now + (unsigned long)cutMs + (unsigned long)lockoutMs;
  }
  lastShiftState = shiftState;

  if (cuttingShift && now >= cutEndMs) cuttingShift = false;

  int launchState = digitalRead(PIN_LAUNCH_SW);
  if (lastLaunchState == HIGH && launchState == LOW) {
    launchArmed = !launchArmed;
    if (launchArmed) launchStartMs = now;
  }
  lastLaunchState = launchState;

  if (launchArmed && maxHoldSec > 0.0f) {
    if ((now - launchStartMs) >= (unsigned long)(maxHoldSec * 1000.0f)) launchArmed = false;
  }

  bool rpmReady = (currentRpm >= (unsigned int)launchRpm && currentRpm > 0);
  bool cutRelayOn = cuttingShift;
  bool auxRelayOn = false;

  if (!cuttingShift && launchArmed && rpmReady) {
    if ((now - lastRelayToggleMs) >= LAUNCH_BOUNCE_MS) {
      latchedAuxState = !latchedAuxState;
      lastRelayToggleMs = now;
    }
    auxRelayOn = latchedAuxState;
  } else {
    latchedAuxState = false;
  }

  applyRelays(cutRelayOn, auxRelayOn);
}
