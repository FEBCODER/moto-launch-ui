/*
 * ============================================================================
 * MOTO-LAUNCH PRO (SET 1) â€” BENCH-TEST FIRMWARE v3
 * ============================================================================
 * Test-safe version with debounced inputs, boot-up safety delay, flash
 * corruption guard, and verbose serial debug so you can verify everything
 * before connecting to a live motorcycle.
 *
 * Fixes from v2:
 *   1. Debounced shift/launch switches â€” eliminates multi-trigger from bounce
 *   2. 3-second boot-up safety delay (SAFE_MODE_WAIT_MS) before live mode
 *   3. Flash NVS corruption guard: validates ranges on startup
 *   4. Serial debug output for bench testing without phone
 *   5. Removed single/dual relay mode â€” both relays always driven directly
 *      (a saved dual=0 profile could silently kill the aux/launch relay)
 *   6. RPM ready check uses lastPulseUs age, not just currentRpm delta
 *   7. BENCH/LIVE mode toggle persisted to NVS â€” BENCH = relays test, no
 *      RPM gate, test buttons enabled; LIVE = real buttons/switch, RPM gated
 * ============================================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

// ============================================================================
// PIN ASSIGNMENTS â€” Dual 5V Relay Board (Songle SRD-05VDC-SL-C)
// ============================================================================
#define PIN_RELAY_CUT   16   // Primary blue relay (Spark Cut)      -> NC + COM in series with +12V CDI wire
#define PIN_RELAY_AUX   17   // Secondary blue relay (Launch Cut in dual mode) -> Aux for 2-step
#define PIN_SHIFT_SW    26   // Shift pedal pull switch (Active LOW to GND)
#define PIN_LAUNCH_SW   25   // Handlebar 2-Step momentary button (Active LOW)
#define PIN_PULSER      27   // PC817 Optocoupler OUT (RPM signal)

// Set to false if your relay board turns ON when driven LOW
#define RELAY_ACTIVE_HIGH true

// ============================================================================
// TIMING CONSTANTS
// ============================================================================
#define LAUNCH_BOUNCE_MS       60UL   // Half-period for 2-step bounce (mechanical relay guard)
#define SAFE_MODE_WAIT_MS     3000UL  // Seconds to wait after boot before live mode
#define DEBOUNCE_MS           20UL    // Input debounce window
#define PULSE_MIN_DT_US     3500UL    // Minimum valid pulse interval (rejects ghost pulls)

// ============================================================================
// WEB SERVER & PREFERENCES
// ============================================================================
WebServer server(80);
Preferences prefs;

// ============================================================================
// TUNABLE PARAMETERS (Saved in ESP32 Flash via NVS)
// Defaults match your 250cc Fito 7100 config
// ============================================================================
String bikeModel   = "250cc Fito 7100";
int    bikeCc      = 250;
String bikeIgn     = "DC-CDI";
String bikeSetup   = "street";
int    idleRpm     = 1500;
int    shiftRpm    = 5500;
int    maxRpm      = 14000;

int    cutMs       = 75;       // Ignition cut duration (ms)
int    launchRpm   = 4000;   // 2-Step target RPM
float  maxHoldSec  = 4.0;    // Auto-off timer (seconds)
int    lockoutMs   = 300;    // Lockout cooldown after shift cut (ms)

// ============================================================================
// RUNTIME STATE â€” RPM & Timing
// ============================================================================
volatile unsigned long lastPulseUs     = 0;   // Last PC817 rising-edge timestamp
volatile unsigned long pulseIntervalUs = 0;   // Interval between two latest pulses
unsigned int currentRpm = 0;                  // Derived RPM from interval

bool          cuttingShift   = false;  // Shift cut in progress
unsigned long cutEndMs       = 0;      // When cut ends
unsigned long lockoutEndMs   = 0;      // Lockout expires at
int           lastShiftState = HIGH;   // Last shift-switch reading (for debounce)

bool          launchArmed     = false; // 2-Step armed flag
unsigned long launchStartMs   = 0;   // When armed started
int           lastLaunchState = HIGH;  // Last launch-switch reading (for debounce)
int           launchStable    = HIGH;  // Debounced launch button level (LOW = pressed)
bool          benchLaunchTest = false; // Bench test mode (flash / API)
unsigned long benchLaunchEndMs = 0;  // When bench test ends

// Safety interlock â€” true = BENCH (relays test, no RPM gate), false = LIVE (engine)
bool          benchSafeMode   = true;
bool          audibleVerifyMode = false; // Slower ~3.3Hz cadence for hearing clicks
unsigned long lastRelayToggleMs = 0; // Debounce guard for relay toggling
bool          latchedAuxState   = false; // Latched state for aux relay

// ----------------------------------------------------------------------------
// Single arbiter: Shift Cut and Launch Cut never overwrite each other.
// Enforces a brief minimum off/on guard so mechanical contacts don't chatter.
// ----------------------------------------------------------------------------
static inline uint8_t relayLevel(bool engaged) {
  if (RELAY_ACTIVE_HIGH) return engaged ? HIGH : LOW;
  return engaged ? LOW : HIGH;
}

void applyRelays(bool cutRelayOn, bool auxRelayOn) {
  digitalWrite(PIN_RELAY_CUT, relayLevel(cutRelayOn));
  digitalWrite(PIN_RELAY_AUX, relayLevel(auxRelayOn));
}

// ============================================================================
// ISR: PC817 Optocoupler Pulse Counter
// Trigger on FALLING edge (optocoupler OUT goes LOW when coil pulses)
// ============================================================================
void IRAM_ATTR onPulserPulse() {
  unsigned long now = micros();
  unsigned long dt  = now - lastPulseUs;
  // Reject implausibly short intervals (debounce / ghost pulls)
  if (dt > PULSE_MIN_DT_US) {
    pulseIntervalUs = dt;
  }
  lastPulseUs = now;
}

// ============================================================================
// HELPERS: constrain + human-readable
// ============================================================================
// ----------------------------------------------------------------------------
// Write-protected flash guard: if any NVS value is out of safe range, reset
// to defaults so the bike won't start with garbage tuning parameters.
// ----------------------------------------------------------------------------
static void validateAndFixDefaults() {
  bool changed = false;

  if (cutMs < 30  || cutMs > 150) { cutMs = 75; changed = true; }
  if (launchRpm < 3000 || launchRpm > 10000) { launchRpm = 4000; changed = true; }
  if (maxHoldSec < 0.0f || maxHoldSec > 10.0f) { maxHoldSec = 4.0f; changed = true; }
  if (lockoutMs < 150 || lockoutMs > 600) { lockoutMs = 300; changed = true; }
  if (idleRpm < 900 || idleRpm > 3000) { idleRpm = 1500; changed = true; }
  if (shiftRpm < 3000 || shiftRpm > 13000) { shiftRpm = 5500; changed = true; }
  if (maxRpm < 7000 || maxRpm > 16000) { maxRpm = 14000; changed = true; }

  if (changed) {
    Serial.println("[WARN] NVS corruption detected â€” auto-reset to safe defaults");
  }
}

// ----------------------------------------------------------------------------
// Read preferences from NVS with corruption guard
// ----------------------------------------------------------------------------
static void loadPreferences() {
  prefs.begin("motolaunch", false);

  cutMs      = prefs.getInt("cut", 75);
  launchRpm  = prefs.getInt("rpm", 4000);
  maxHoldSec = prefs.getFloat("hold", 4.0f);
  lockoutMs  = prefs.getInt("lock", 300);
  benchSafeMode = prefs.getBool("mode", true); // BENCH=true / LIVE=false, persisted
  bikeModel  = prefs.getString("model", "250cc Fito 7100");
  bikeCc     = prefs.getInt("cc", 250);
  bikeIgn    = prefs.getString("ign", "DC-CDI");
  bikeSetup  = prefs.getString("setup", "street");
  idleRpm    = prefs.getInt("idle", 1500);
  shiftRpm   = prefs.getInt("shift", 5500);
  maxRpm     = prefs.getInt("max", 14000);

  prefs.end();

  // Validate and auto-fix any out-of-range values
  validateAndFixDefaults();
}

// ============================================================================
// WEBSERVER ENDPOINTS
// ============================================================================

// ----- Root HTML page -------------------------------------------------------
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<meta name="theme-color" content="#090d16">
<title>Moto-Launch Pro</title>
<style>
  *{box-sizing:border-box;-webkit-tap-highlight-color:transparent;user-select:none}
  body{margin:0;font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;background:#050811;color:#f1f5f9;display:flex;justify-content:center}
  .mono{font-family:ui-monospace,SFMono-Regular,Menlo,monospace}
  .shell{width:100%;max-width:440px;min-height:100vh;background:#0b1120;border-left:1px solid #1e293b;border-right:1px solid #1e293b;padding-bottom:84px;position:relative}
  header{padding:12px 14px;background:rgba(15,23,42,.95);border-bottom:1px solid #1e293b;position:sticky;top:0;z-index:20;display:flex;align-items:center;justify-content:space-between}
  .brand{display:flex;align-items:center;gap:10px}
  .logo{width:34px;height:34px;border-radius:10px;background:linear-gradient(135deg,#ef4444,#f59e0b);display:flex;align-items:center;justify-content:center;font-weight:900;font-size:13px;color:#fff}
  h1{margin:0;font-size:14px;font-weight:800;letter-spacing:-.02em}
  .sub{margin:1px 0 0;font-size:10px;color:#94a3b8}
  .sfx-btn{display:flex;align-items:center;gap:4px;padding:6px 10px;border-radius:99px;background:#1e293b;border:1px solid #334155;color:#e2e8f0;font-size:10px;font-weight:700;cursor:pointer}
  main{padding:14px;display:flex;flex-direction:column;gap:14px}
  .card{background:rgba(15,23,42,.92);border:1px solid #1e293b;border-radius:16px;padding:13px}
  .card-hdr{display:flex;align-items:center;justify-content:space-between;margin-bottom:10px}
  .sec-title{font-size:11px;font-weight:700;text-transform:uppercase;letter-spacing:.06em;color:#cbd5e1}
  .badge{font-size:9px;font-weight:700;padding:3px 7px;border-radius:6px;background:rgba(14,165,233,.18);color:#7dd3fc;border:1px solid rgba(56,189,248,.3)}
  .badge.on{background:rgba(16,185,129,.18);color:#6ee7b7;border-color:rgba(16,185,129,.35)}
  .badge.cut{background:rgba(239,68,68,.2);color:#f87171;border-color:rgba(239,68,68,.4)}
  .g2{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-bottom:8px}
  .g3{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;margin-bottom:8px}
  .g3-2{display:grid;grid-template-columns:2fr 1fr;gap:8px;margin-bottom:8px}
  label{display:block;font-size:10px;color:#94a3b8;margin-bottom:3px}
  input[type=text],input[type=number],select{width:100%;padding:7px 8px;border-radius:10px;background:#020617;border:1px solid #334155;color:#f8fafc;font-size:12px;outline:none}
  .amber-txt{color:#fcd34d}.red-txt{color:#f87171}.sky-txt{color:#38bdf8}.em-txt{color:#34d399}.pur-txt{color:#c084fc}
  .auto-btn{width:100%;padding:10px;border-radius:12px;border:1px solid rgba(56,189,248,.4);background:linear-gradient(90deg,rgba(245,158,11,.2),rgba(14,165,233,.2));color:#bae6fd;font-size:12px;font-weight:700;cursor:pointer;margin-top:2px}
  .dyno-box{background:#020617;border:1px solid #1e293b;border-radius:12px;padding:10px;margin-bottom:10px}
  .dyno-top{display:flex;justify-content:space-between;font-size:10px;color:#94a3b8;margin-bottom:6px}
  .gauges{display:grid;grid-template-columns:1fr 1fr 1fr;gap:6px;text-align:center;margin-bottom:8px}
  .g-lbl{font-size:9px;color:#64748b}.g-val{font-size:17px;font-weight:900}
  .bar-wrap{position:relative;height:13px;background:#0f172a;border-radius:99px;overflow:hidden;border:1px solid #1e293b}
  .bar-fill{height:100%;background:linear-gradient(90deg,#10b981,#f59e0b,#dc2626);width:11%;transition:width .07s}
  .marker{position:absolute;top:0;bottom:0;width:3px;background:#38bdf8;z-index:2;left:28%}
  .gas-row{display:flex;align-items:center;gap:8px;margin-bottom:10px}
  .wot-btn{padding:6px 10px;border-radius:8px;border:1px solid rgba(245,158,11,.45);background:rgba(245,158,11,.18);color:#fcd34d;font-size:10px;font-weight:800;cursor:pointer}
  .act-grid{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px}
  .act-btn{padding:10px 6px;border-radius:12px;font-size:11px;font-weight:700;cursor:pointer;border:1px solid #334155;background:#1e293b;color:#e2e8f0;line-height:1.25}
  .act-btn.l{background:rgba(8,47,73,.75);border-color:rgba(56,189,248,.5);color:#7dd3fc}
  .act-btn.s{background:rgba(69,26,3,.75);border-color:rgba(245,158,11,.6);color:#fcd34d}
  .act-sub{display:block;font-size:9px;color:#cbd5e1;margin-top:2px}
  .sl-grp{margin-bottom:12px}.sl-hdr{display:flex;justify-content:space-between;font-size:12px;font-weight:600;margin-bottom:4px}
  input[type=range]{-webkit-appearance:none;width:100%;height:8px;border-radius:99px;background:#1e293b;outline:none}
  input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:22px;height:22px;border-radius:50%;background:#38bdf8;border:3px solid #f8fafc;cursor:pointer}
  input[type=range].am::-webkit-slider-thumb{background:#f59e0b}
  input[type=range].em::-webkit-slider-thumb{background:#10b981}
  input[type=range].pu::-webkit-slider-thumb{background:#a855f7}
  footer{position:fixed;bottom:0;left:50%;transform:translateX(-50%);width:100%;max-width:440px;padding:12px 14px;background:rgba(2,6,23,.92);border-top:1px solid #1e293b;z-index:30}
  .save-btn{width:100%;padding:13px;border:none;border-radius:14x;background:linear-gradient(90deg,#0ea5e9,#2563eb);color:#fff;font-size:13px;font-weight:800;letter-spacing:.03em;cursor:pointer}
  .toast{position:fixed;top:62px;left:50%;transform:translateX(-50%);padding:8px 16px;border-radius:99px;background:#059669;color:#fff;font-size:11px;font-weight:700;opacity:0;pointer-events:none;transition:opacity .25s;z-index:50;white-space:nowrap}
  .toast.show{opacity:1}
  #popBadge{opacity:0;color:#fb923c;font-weight:800}
  #popBadge.flash{opacity:1}
</style>
</head>
<body>
<div class="shell">
  <header>
    <div class="brand">
      <div class="logo">ML</div>
      <div>
        <h1>MOTO-LAUNCH <span style="color:#ef4444">PRO</span></h1>
        <p class="sub mono">SET 1 â€¢ 192.168.4.1</p>
      </div>
    </div>
    <button id="audioToggleBtn" class="sfx-btn mono"><span id="audioIcon">ðŸ”‡</span><span id="audioText">SFX</span></button>
  </header>

  <main>
    <section class="card">
      <div class="card-hdr">
        <span class="sec-title">1. Enter Your Bike Info</span>
        <span id="presetCdiBadge" class="badge mono">DC-CDI 12V CUT</span>
      </div>
      <div class="g3-2">
        <div><label class="mono">Motorcycle Model</label><input id="inputModel" type="text" value="%MODEL%"></div>
        <div><label class="mono">Engine CC</label><input id="inputCc" type="number" min="50" max="1200" step="25" value="%CC%" class="mono amber-txt"></div>
      </div>
      <div class="g2">
        <div>
          <label class="mono">Ignition System</label>
          <select id="inputIgnition">
            <option value="DC-CDI" %IGN_DC%>DC-CDI (Battery 12V)</option>
            <option value="AC-CDI" %IGN_AC%>AC-CDI (Magneto)</option>
            <option value="EFI-TCI" %IGN_EFI%>EFI / TCI (Coil Cut)</option>
          </select>
        </div>
        <div>
          <label class="mono">Riding Setup</label>
          <select id="inputSetup">
            <option value="street" %SET_STR%>Stock / Daily Street</option>
            <option value="carb" %SET_CRB%>Modified Carb / Pipe</option>
            <option value="race" %SET_RAC%>Street Race / High RPM</option>
          </select>
        </div>
      </div>
      <div class="g3">
        <div><label class="mono">Idle RPM</label><input id="inputIdle" type="number" min="900" max="3000" step="100" value="%IDLE%" class="mono"></div>
        <div><label class="mono">Shift RPM</label><input id="inputShiftRpm" type="number" min="3000" max="13000" step="250" value="%SHIFT%" class="mono amber-txt"></div>
        <div><label class="mono">CDI Limit</label><input id="inputMaxRpm" type="number" min="7000" max="16000" step="500" value="%MAX%" class="mono red-txt"></div>
      </div>
      <div class="g2">
        <div><label class="mono">Wi-Fi AP</label><input type="text" value="QuickShifter_Pro" readonly class="mono"></div>
      </div>
      <button id="autoTuneBtn" class="auto-btn">âš¡ Auto-Calculate Safe Tune for My Bike</button>
    </section>

    <section class="card">
      <div class="card-hdr">
        <span class="sec-title">2. Virtual Test Bench</span>
        <span id="dynoSparkBadge" class="badge on mono">SPARK ON</span>
      </div>
      <div class="dyno-box">
        <div class="dyno-top mono">
          <span id="dynoBikeLabel" style="color:#fff;font-weight:700">%MODEL%</span>
          <span id="popBadge">ðŸ”¥ POP/CUT</span>
        </div>
        <div class="gauges mono">
          <div><div class="g-lbl">RPM</div><div id="dynoRpm" class="g-val">1,500</div></div>
          <div><div class="g-lbl">GEAR</div><div id="dynoGear" class="g-val amber-txt">1</div></div>
          <div><div class="g-lbl">SPEED</div><div class="g-val sky-txt"><span id="dynoSpeed">0</span><span style="font-size:9px;color:#64748b">kph</span></div></div>
        </div>
        <div class="bar-wrap">
          <div id="dynoLaunchMarker" class="marker"></div>
          <div id="dynoRpmBar" class="bar-fill"></div>
        </div>
      </div>
      <div class="gas-row">
        <span class="mono" style="font-size:10px;color:#94a3b8;width:54px">GAS <strong id="gasPct" class="amber-txt">0%</strong></span>
        <input id="gasSlider" type="range" min="0" max="100" value="0" class="am" style="flex:1">
        <button id="wotBtn" class="wot-btn">WOT</button>
      </div>
      <div class="act-grid">
        <button id="vLaunchBtn" class="act-btn l">2-Step<span id="vLaunchSub" class="act-sub mono">STANDBY</span></button>
        <button id="vShiftUpBtn" class="act-btn s">Shift Up â–²<span id="vShiftSub" class="act-sub mono">%CUT%ms cut</span></button>
        <button id="vDownBtn" class="act-btn">Down â–¼<span id="vDownSub" class="act-sub mono">6 â†’ 1</span></button>
      </div>
      <div style="margin-top:8px">
        <button id="vLaunchTestBtn" class="act-btn l" style="width:100%">âš¡ Test 2-Step Relay (1.2s Bench Pulse)</button>
      </div>
      <div style="margin-top:8px;display:flex;align-items:center;gap:8px">
        <span id="launchBtnState" class="mono" style="flex:1;text-align:center;padding:8px;border-radius:8px;background:#1e293b;border:1px solid #334155">2-Step Button: <span class="red-txt">RELEASED</span></span>
      </div>
      <div style="margin-top:8px;display:flex;gap:8px">
        <button id="audibleBtn" class="act-btn" style="flex:1">CLICK RATE: <span id="audibleLbl" class="sky-txt">FAST</span></button>
        <button id="safeModeBtn" class="act-btn" style="flex:1">MODE: <span id="safeModeLbl" class="em-txt">BENCH</span></button>
        <button id="allOffBtn" class="act-btn" style="flex:1">ALL RELAYS OFF</button>
      </div>
    </section>

    <section class="card">
      <div class="card-hdr">
        <span class="sec-title">3. Fine-Tune ESP32 Settings</span>
        <span class="badge mono">FLASH NVS</span>
      </div>
      <div class="sl-grp">
        <div class="sl-hdr"><span>Quick Shift Cut Time</span><span id="valCut" class="mono amber-txt">%CUT% ms</span></div>
        <input id="sliderCut" type="range" min="30" max="150" step="5" value="%CUT%" class="am">
      </div>
      <div class="sl-grp">
        <div class="sl-hdr"><span>2-Step Launch RPM</span><span id="valRpm" class="mono sky-txt">%RPM% RPM</span></div>
        <input id="sliderRpm" type="range" min="3000" max="10000" step="250" value="%RPM%">
      </div>
      <div class="sl-grp">
        <div class="sl-hdr"><span>2-Step Auto-Off Timer</span><span id="valHold" class="mono em-txt">%HOLD%s</span></div>
        <input id="sliderHold" type="range" min="0" max="10" step="0.5" value="%HOLD%" class="em">
      </div>
      <div class="sl-grp" style="margin-bottom:0">
        <div class="sl-hdr"><span>Lockout Cooldown</span><span id="valLock" class="mono pur-txt">%LOCK% ms</span></div>
        <input id="sliderLock" type="range" min="150" max="600" step="50" value="%LOCK%" class="pu">
      </div>
    </section>
  </main>

  <footer>
    <button id="saveBtn" class="save-btn">âœ“ SAVE PROFILE TO ESP32</button>
  </footer>
  <div id="toast" class="toast">âœ“ Saved!</div>
</div>

<script>
const inModel=document.getElementById('inputModel'),inCc=document.getElementById('inputCc'),
      inIgn=document.getElementById('inputIgnition'),inSetup=document.getElementById('inputSetup'),
      inIdle=document.getElementById('inputIdle'),inShiftRpm=document.getElementById('inputShiftRpm'),
      inMaxRpm=document.getElementById('inputMaxRpm'),
      sCut=document.getElementById('sliderCut'),sRpm=document.getElementById('sliderRpm'),
      sHold=document.getElementById('sliderHold'),sLock=document.getElementById('sliderLock');

const bike={rpm:1500,idleRpm:1500,maxRpm:14000,gear:1,gas:0,speed:0,spark:true,cutting:false,cutEnd:0,lockEnd:0,launchArmed:false,launchStart:0,lastBounce:0};
const gearRatios=[0,2.75,1.98,1.54,1.26,1.07,0.94];

let audioCtx=null,audioOn=false,engOsc=null,engSub=null,engFilter=null,engGain=null;
function ensureAudio(){
  const C=window.AudioContext||window.webkitAudioContext;
  if(!C)return false;
  if(!audioCtx){
    audioCtx=new C();
    engOsc=audioCtx.createOscillator();engSub=audioCtx.createOscillator();
    engFilter=audioCtx.createBiquadFilter();engGain=audioCtx.createGain();
    engOsc.type='sawtooth';engSub.type='triangle';
    engFilter.type='lowpass';engFilter.frequency.value=480;engFilter.Q.value=3.5;
    engGain.gain.value=0.0001;
    engOsc.connect(engFilter);engSub.connect(engFilter);
    engFilter.connect(engGain);engGain.connect(audioCtx.destination);
    engOsc.start();engSub.start();
  }
  return true;
}
function playPop(){
  if(!audioOn||!audioCtx)return;
  try{
    if(audioCtx.state==='suspended')audioCtx.resume();
    const len=Math.floor(audioCtx.sampleRate*0.07);
    const buf=audioCtx.createBuffer(1,len,audioCtx.sampleRate);
    const d=buf.getChannelData(0);
    for(let i=0;i<len;i++)d[i]=(Math.random()*2-1)*Math.exp(-i/(len*0.35));
    const src=audioCtx.createBufferSource();src.buffer=buf;
    const bp=audioCtx.createBiquadFilter();bp.type='bandpass';bp.frequency.value=520+Math.random()*200;
    const g=audioCtx.createGain();g.gain.setValueAtTime(0.45,audioCtx.currentTime);
    g.gain.exponentialRampToValueAtTime(0.001,audioCtx.currentTime+0.065);
    src.connect(bp);bp.connect(g);g.connect(audioCtx.destination);src.start();
  }catch(_){}
}
function showToast(m){
  const t=document.getElementById('toast');t.textContent=m;t.classList.add('show');
  setTimeout(()=>t.classList.remove('show'),2000);
}
function syncUI(){
  const cut=Number(sCut.value),rpm=Number(sRpm.value),hold=Number(sHold.value),lock=Number(sLock.value);
  document.getElementById('valCut').textContent=cut+' ms';
  document.getElementById('vShiftSub').textContent=cut+'ms cut';
  document.getElementById('valRpm').textContent=rpm.toLocaleString()+' RPM';
  document.getElementById('valHold').textContent=hold===0?'OFF':hold.toFixed(1)+'s';
  document.getElementById('valLock').textContent=lock+' ms';
  bike.idleRpm=Math.max(900,Number(inIdle.value)||1500);
  bike.maxRpm=Math.max(7000,Number(inMaxRpm.value)||14000);
  document.getElementById('dynoBikeLabel').textContent=(inModel.value||'Custom')+' ('+(inCc.value||150)+'cc)';
  document.getElementById('dynoLaunchMarker').style.left=Math.min(100,(rpm/bike.maxRpm)*100)+'%';
  const ign=inIgn.value;
  document.getElementById('presetCdiBadge').textContent=ign==='AC-CDI'?'AC-CDI GND KILL':(ign==='EFI-TCI'?'EFI COIL +12V CUT':'DC-CDI 12V CUT');
}
function autoCalc(){
  const cc=Number(inCc.value)||150,ign=inIgn.value,setup=inSetup.value,sr=Number(inShiftRpm.value)||5500;
  let cut=ign==='AC-CDI'?85:(ign==='EFI-TCI'?65:75);
  if(cc>=250)cut-=5;if(setup==='carb')cut-=5;if(setup==='race')cut-=10;
  cut=Math.max(55,Math.min(95,Math.round(cut/5)*5));
  let launch=Math.round((sr*(setup==='race'?0.9:0.75))/250)*250;
  launch=Math.max(3000,Math.min(10000,launch));
  sCut.value=cut;sRpm.value=launch;sHold.value=setup==='race'?3.0:4.0;
  sLock.value=setup==='race'?250:(ign==='AC-CDI'?350:300);
  syncUI();showToast('âš¡ Tuned: '+cut+'ms â€¢ '+launch.toLocaleString()+' RPM');
}
function triggerPop(){
  const p=document.getElementById('popBadge');p.classList.add('flash');
  setTimeout(()=>p.classList.remove('flash'),150);playPop();
}
let lastTs=performance.now();
let lastStatusPoll = 0;
function loop(now){
  const dt=Math.min(0.05,(now-lastTs)/1000);lastTs=now;
  if(bike.cutting&&now>=bike.cutEnd){bike.cutting=false;bike.spark=true;}

  // Poll /status every 200ms for real hardware button state
  if (now - lastStatusPoll > 200) {
    lastStatusPoll = now;
    fetch('/status').then(r=>r.json()).then(j=>{
      if (j.launchBtn !== undefined) {
        const el = document.getElementById('launchBtnState');
        if (el) el.innerHTML = '2-Step Button: <span class="' + (j.launchBtn ? 'em-txt' : 'red-txt') + '">' + (j.launchBtn ? 'PRESSED' : 'RELEASED') + '</span>';
      }
      if (j.safe !== undefined) {
        safeModeOn = !!j.safe;
        document.getElementById('safeModeLbl').textContent = safeModeOn ? 'BENCH' : 'LIVE';
        document.getElementById('safeModeLbl').className = safeModeOn ? 'em-txt' : 'red-txt';
      }
    }).catch(()=>{});
  }
  const tgt=bike.idleRpm+(bike.gas/100)*(bike.maxRpm-bike.idleRpm);
  if(!bike.spark)bike.rpm-=2400*dt;
  else if(bike.gas>2)bike.rpm+=(tgt-bike.rpm)*Math.min(1,dt*(5.2/(1+(bike.gear-1)*0.14)));
  else bike.rpm+=(bike.idleRpm-bike.rpm)*Math.min(1,dt*4.0);
  const hl=Number(sHold.value),lt=Number(sRpm.value);
  if(bike.launchArmed&&!bike.cutting){
    if(hl>0&&(now-bike.launchStart)/1000>=hl){bike.launchArmed=false;bike.spark=true;showToast('2-Step Auto-Off reached');}
    else if(bike.rpm>=lt){if(now-bike.lastBounce>45){bike.lastBounce=now;bike.spark=!bike.spark;if(!bike.spark){bike.rpm-=160;triggerPop();}}}
    else bike.spark=true;
  }else if(!bike.cutting&&bike.rpm>=bike.maxRpm){bike.spark=false;bike.rpm=bike.maxRpm-150;}
  else if(!bike.cutting)bike.spark=true;
  bike.rpm=Math.max(bike.idleRpm,Math.min(bike.maxRpm,bike.rpm));
  bike.speed+=((bike.rpm/1000)*(bike.gear*2.5)-bike.speed)*Math.min(1,dt*4);
  if(audioOn&&audioCtx&&engOsc){
    const hz=Math.max(55,(bike.rpm/60)*1.15);
    engOsc.frequency.setTargetAtTime(hz,audioCtx.currentTime,0.025);
    engSub.frequency.setTargetAtTime(hz*2,audioCtx.currentTime,0.025);
    engFilter.frequency.setTargetAtTime(420+(bike.rpm/bike.maxRpm)*1500,audioCtx.currentTime,0.04);
    engGain.gain.setTargetAtTime(bike.spark?(0.14+(bike.gas/100)*0.16):0.02,audioCtx.currentTime,0.02);
  }
  document.getElementById('dynoRpm').textContent=Math.round(bike.rpm).toLocaleString();
  document.getElementById('dynoGear').textContent=bike.gear;
  document.getElementById('dynoSpeed').textContent=Math.round(bike.speed);
  document.getElementById('dynoRpmBar').style.width=Math.min(100,(bike.rpm/bike.maxRpm)*100)+'%';
  const sb=document.getElementById('dynoSparkBadge');
  sb.textContent=bike.spark?'SPARK ON':'SPARK CUT';
  sb.className=bike.spark?'badge on mono':'badge cut mono';
  const ls=document.getElementById('vLaunchSub');
  if(bike.launchArmed){
    const rem=hl>0?Math.max(0,hl-(now-bike.launchStart)/1000).toFixed(1)+'s':'ON';
    ls.textContent='ARMED ('+rem+')';
  }else ls.textContent='STANDBY';
  requestAnimationFrame(loop);
}
[inModel,inCc,inIgn,inSetup,inIdle,inShiftRpm,inMaxRpm,sCut,sRpm,sHold,sLock].forEach(e=>{e.addEventListener('input',syncUI);e.addEventListener('change',syncUI);});
document.getElementById('autoTuneBtn').addEventListener('click',autoCalc);
document.getElementById('audioToggleBtn').addEventListener('click',async()=>{
  if(!ensureAudio()){showToast('No audio support');return;}
  try{if(audioCtx.state==='suspended')await audioCtx.resume();}catch(_){}
  audioOn=!audioOn;
  document.getElementById('audioIcon').textContent=audioOn?'ðŸ”Š':'ðŸ”‡';
  document.getElementById('audioText').textContent=audioOn?'ON':'SFX';
  if(audioOn){engGain.gain.setTargetAtTime(0.16,audioCtx.currentTime,0.02);playPop();showToast('ðŸ”Š Sound ON');}
  else engGain.gain.setTargetAtTime(0.0001,audioCtx.currentTime,0.03);
});
const gs=document.getElementById('gasSlider');
const setGas=v=>{bike.gas=Number(v);gs.value=bike.gas;document.getElementById('gasPct').textContent=bike.gas+'%';};
gs.addEventListener('input',e=>setGas(e.target.value));
const wot=document.getElementById('wotBtn');
wot.addEventListener('mousedown',()=>setGas(100));wot.addEventListener('mouseup',()=>setGas(0));
wot.addEventListener('mouseleave',()=>setGas(0));
wot.addEventListener('touchstart',e=>{e.preventDefault();setGas(100);});
wot.addEventListener('touchend',e=>{e.preventDefault();setGas(0);});
document.getElementById('vLaunchBtn').addEventListener('click',()=>{
  bike.launchArmed=!bike.launchArmed;if(bike.launchArmed)bike.launchStart=performance.now();
});
document.getElementById('vLaunchTestBtn').addEventListener('click',()=>{
  if(!safeModeOn){showToast('Switch to BENCH mode for bench pulse');return;}
  bike.launchArmed=true;bike.launchStart=performance.now();
  fetch('/launch_test?audible='+(audibleOn?1:0)).catch(()=>{});
  showToast(audibleOn?'ðŸ”Š Audible Relay Verify (2.0s)...':'âš¡ Testing 2-Step Relay...');
});
let audibleOn=false;
document.getElementById('audibleBtn').addEventListener('click',async()=>{
  const next=!audibleOn;
  try{
    const r=await fetch('/audible?enable='+(next?1:0));
    if(!r.ok)throw 0;
    const j=await r.json();
    audibleOn=!!j.audible;
    document.getElementById('audibleLbl').textContent=audibleOn?'HEAR':'FAST';
    document.getElementById('audibleLbl').className=audibleOn?'am-txt':'sky-txt';
    showToast(audibleOn?'Audible Verify ON (150ms clicks)':'Fast Bounce ON (60ms)');
  }catch(_){showToast('Click-rate toggle failed');}
});
let safeModeOn=true;
document.getElementById('safeModeBtn').addEventListener('click',async()=>{
  const next=!safeModeOn;
  try{
    const r=await fetch('/safe?enable='+(next?1:0));
    if(!r.ok)throw 0;
    const j=await r.json();
    safeModeOn=!!j.safe;
    document.getElementById('safeModeLbl').textContent=safeModeOn?'BENCH':'LIVE';
    document.getElementById('safeModeLbl').className=safeModeOn?'em-txt':'red-txt';
    showToast(safeModeOn?'BENCH Mode (relays test, no RPM gate)':'LIVE Mode (real buttons, RPM gated)');
  }catch(_){showToast('Safe mode toggle failed');}
});
document.getElementById('allOffBtn').addEventListener('click',()=>{
  bike.launchArmed=false;bike.cutting=false;bike.spark=true;
  fetch('/stop').catch(()=>{});
  showToast('Relays forced OFF');
});
document.getElementById('vShiftUpBtn').addEventListener('click',()=>{
  const now=performance.now();if(now<bike.lockEnd||bike.gear>=6)return;
  bike.launchArmed=false;bike.cutting=true;bike.spark=false;
  bike.cutEnd=now+Number(sCut.value);bike.lockEnd=now+Number(sCut.value)+Number(sLock.value);
  triggerPop();
  fetch('/test').catch(()=>{});
  const o=gearRatios[bike.gear];bike.gear+=1;
  bike.rpm=Math.max(bike.idleRpm,bike.rpm*(gearRatios[bike.gear]/o));
});
document.getElementById('vDownBtn').addEventListener('click',()=>{
  if(bike.gear>1){const o=gearRatios[bike.gear];bike.gear-=1;bike.rpm=Math.min(bike.maxRpm,bike.rpm*(gearRatios[bike.gear]/o));}
});
document.getElementById('saveBtn').addEventListener('click',async()=>{
  const q=`/save?cut=${sCut.value}&rpm=${sRpm.value}&hold=${sHold.value}&lock=${sLock.value}&model=${encodeURIComponent(inModel.value)}&cc=${inCc.value}&ign=${encodeURIComponent(inIgn.value)}&setup=${encodeURIComponent(inSetup.value)}&idle=${inIdle.value}&shift=${inShiftRpm.value}&max=${inMaxRpm.value}`;
  try{
    const res=await fetch(q);if(!res.ok)throw 0;
    showToast('âœ“ Saved to ESP32 Flash!');
  }catch(_){showToast('Error saving to ESP32');}
});
syncUI();requestAnimationFrame(loop);
</script>
</body>
</html>
)rawliteral";

void handleRoot() {
  String page = FPSTR(INDEX_HTML);
  page.replace("%MODEL%", bikeModel);
  page.replace("%CC%",    String(bikeCc));
  page.replace("%IDLE%",  String(idleRpm));
  page.replace("%SHIFT%", String(shiftRpm));
  page.replace("%MAX%",   String(maxRpm));
  page.replace("%CUT%",   String(cutMs));
  page.replace("%RPM%",   String(launchRpm));
  page.replace("%HOLD%",  String(maxHoldSec, 1));
  page.replace("%LOCK%",  String(lockoutMs));

  page.replace("%IGN_DC%",  bikeIgn == "DC-CDI"  ? "selected" : "");
  page.replace("%IGN_AC%",  bikeIgn == "AC-CDI"  ? "selected" : "");
  page.replace("%IGN_EFI%", bikeIgn == "EFI-TCI" ? "selected" : "");

  page.replace("%SET_STR%", bikeSetup == "street" ? "selected" : "");
  page.replace("%SET_CRB%", bikeSetup == "carb"   ? "selected" : "");
  page.replace("%SET_RAC%", bikeSetup == "race"   ? "selected" : "");

  server.send(200, "text/html", page);
}

// ----- Save profile to NVS ----------------------------------------------------
void handleSave() {
  if (server.hasArg("cut"))   cutMs      = constrain(server.arg("cut").toInt(), 30, 150);
  if (server.hasArg("rpm"))   launchRpm  = constrain(server.arg("rpm").toInt(), 3000, 10000);
  if (server.hasArg("hold"))  maxHoldSec = constrain(server.arg("hold").toFloat(), 0.0f, 10.0f);
  if (server.hasArg("lock"))  lockoutMs  = constrain(server.arg("lock").toInt(), 150, 600);
  if (server.hasArg("model")) bikeModel  = server.arg("model");
  if (server.hasArg("cc"))    bikeCc     = constrain(server.arg("cc").toInt(), 50, 1200);
  if (server.hasArg("ign"))   bikeIgn    = server.arg("ign");
  if (server.hasArg("setup")) bikeSetup  = server.arg("setup");
  if (server.hasArg("idle"))  idleRpm    = constrain(server.arg("idle").toInt(), 900, 3000);
  if (server.hasArg("shift")) shiftRpm   = constrain(server.arg("shift").toInt(), 3000, 13000);
  if (server.hasArg("max"))   maxRpm     = constrain(server.arg("max").toInt(), 7000, 16000);

  prefs.begin("motolaunch", false);
  prefs.putInt("cut", cutMs);
  prefs.putInt("rpm", launchRpm);
  prefs.putFloat("hold", maxHoldSec);
  prefs.putInt("lock", lockoutMs);
  prefs.putString("model", bikeModel);
  prefs.putInt("cc", bikeCc);
  prefs.putString("ign", bikeIgn);
  prefs.putString("setup", bikeSetup);
  prefs.putInt("idle", idleRpm);
  prefs.putInt("shift", shiftRpm);
  prefs.putInt("max", maxRpm);
  prefs.end();

  Serial.printf("[SAVED] %s (%dcc %s) | Cut:%dms | Launch:%dRPM\n",
                bikeModel.c_str(), bikeCc, bikeIgn.c_str(), cutMs, launchRpm);
  server.send(200, "text/plain", "OK");
}

// ----- Shift-cut test pulse (bench-only) ------------------------------------
void handleTest() {
  if (!benchSafeMode) {
    server.sendHeader("Cache-Control", "no-store");
    server.send(409, "application/json", "{\"ok\":false,\"reason\":\"bench_safe_mode_off\"}");
    return;
  }
  unsigned long now = millis();
  launchArmed  = false;
  cuttingShift = true;
  cutEndMs     = now + (unsigned long)cutMs;
  lockoutEndMs = now + (unsigned long)cutMs + (unsigned long)lockoutMs;
  applyRelays(true, false);
  Serial.printf("[TEST] Shift Up clicked â€” relay ON for %dms (activeHigh=%d)\n", cutMs, RELAY_ACTIVE_HIGH);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "{\"ok\":true,\"cutMs\":" + String(cutMs) + "}");
}

// ----- 2-Step bench test pulse (1.2s default, 2s with audible) ---------------
void handleLaunchTest() {
  if (!benchSafeMode) {
    server.sendHeader("Cache-Control", "no-store");
    server.send(409, "application/json", "{\"ok\":false,\"reason\":\"bench_safe_mode_off\"}");
    return;
  }
  if (server.hasArg("audible")) {
    audibleVerifyMode = server.arg("audible").toInt() != 0;
  }
  unsigned long now = millis();
  unsigned long durMs = audibleVerifyMode ? 2000UL : 1200UL;
  cuttingShift     = false;
  launchArmed      = true;
  launchStartMs    = now;
  benchLaunchTest  = true;
  benchLaunchEndMs = now + durMs;
  Serial.printf("[TEST] 2-Step bench relay pulse (%lums, audible=%d)\n", durMs, audibleVerifyMode);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "{\"ok\":true,\"ms\":" + String(durMs) + ",\"audible\":" + (audibleVerifyMode ? "true" : "false") + "}");
}

// ----- Set audible click rate (150ms slow / 60ms fast) -----------------------
void handleAudibleMode() {
  if (server.hasArg("enable")) {
    audibleVerifyMode = server.arg("enable").toInt() != 0;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", String("{\"ok\":true,\"audible\":") + (audibleVerifyMode ? "true" : "false") + "}");
}

// ----- Arm/disarm safety mode (bench / live toggle) --------------------------
void handleSafeMode() {
  if (server.hasArg("enable")) {
    benchSafeMode = server.arg("enable").toInt() != 0;
    prefs.begin("motolaunch", false);
    prefs.putBool("mode", benchSafeMode);
    prefs.end();
  }
  // Always drop relays to safe state on mode transition
  cuttingShift = false;
  launchArmed = false;
  benchLaunchTest = false;
  latchedAuxState = false;
  applyRelays(false, false);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", String("{\"ok\":true,\"safe\":") + (benchSafeMode ? "true" : "false") + "}");
}

// ----- Force all relays OFF --------------------------------------------------
void handleStopAll() {
  cuttingShift = false;
  launchArmed = false;
  benchLaunchTest = false;
  latchedAuxState = false;
  applyRelays(false, false);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "{\"ok\":true,\"relays\":\"off\"}");
}

// ----- Current status (RPM + cutting + armed + safe + launch button) --------
void handleStatus() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json",
    "{\"rpm\":" + String(currentRpm) +
    ",\"cutting\":" + String(cuttingShift ? 1 : 0) +
    ",\"armed\":" + String(launchArmed ? 1 : 0) +
    ",\"safe\":" + String(benchSafeMode ? 1 : 0) +
    ",\"launchBtn\":" + String(launchStable == LOW ? 1 : 0) + "}");
}

// ============================================================================
// ARDUINO SETUP
// ============================================================================
void setup() {
  Serial.begin(115200);
  // Wait for serial monitor to open (useful on native USB boards, harmless on ESP32)
  delay(1000);

  // ---- Pin mode setup ----
  pinMode(PIN_RELAY_CUT, OUTPUT);
  pinMode(PIN_RELAY_AUX, OUTPUT);
  applyRelays(false, false);   // Ensure both relays OFF at startup

  pinMode(PIN_SHIFT_SW,  INPUT_PULLUP); // Active LOW to GND
  pinMode(PIN_LAUNCH_SW, INPUT_PULLUP); // Active LOW momentary button
  pinMode(PIN_PULSER,    INPUT_PULLUP); // PC817 OUT (RPM pulse trigger)

  // ---- Load preferences with corruption guard ----
  loadPreferences();

  // ---- 3-second safety delay after boot ----
  // This gives you time to open the Serial Monitor and verify everything looks
  // reasonable before the firmware enables live engine control.
  Serial.println();
  Serial.println("==========================================");
  Serial.println("Moto-Launch Pro Bench Test Firmware v3");
  Serial.println("==========================================");
  Serial.printf("Booting in %d ms â€” open Serial Monitor now\n", SAFE_MODE_WAIT_MS);
  delay(SAFE_MODE_WAIT_MS);
  Serial.println("Boot complete â€” live mode enabled");

  // ---- Attach pulser interrupt (FALLING = optocoupler pulse) ----
  attachInterrupt(digitalPinToInterrupt(PIN_PULSER), onPulserPulse, FALLING);

  // ---- Wi-Fi Access Point ----
  WiFi.softAP("QuickShifter_Pro", "12345678");

  // ---- Web server routes ----
  server.on("/", handleRoot);
  server.on("/save", handleSave);
  server.on("/test", handleTest);                // Shift-cut test pulse (bench)
  server.on("/launch_test", handleLaunchTest); // 2-Step bench test pulse
  server.on("/audible", handleAudibleMode);    // Click rate toggle
  server.on("/safe", handleSafeMode);          // Safe/live mode toggle
  server.on("/stop", handleStopAll);           // Force relays OFF
  server.on("/status", handleStatus);          // JSON status
  server.begin();

  Serial.println("Wi-Fi AP active: QuickShifter_Pro  (password: 12345678)");
  Serial.print("Connect your phone and visit: http://192.168.4.1");
  Serial.println();
  Serial.println("Available endpoints:");
  Serial.println("  /                â€” tuning page");
  Serial.println("  /save            â€” save profile to flash");
  Serial.println("  /test            â€” shift-cut test pulse");
  Serial.println("  /launch_test     â€” 2-Step bench test pulse");
  Serial.println("  /status          â€” JSON RPM/cutting/armed/safe");
  Serial.println("  /safe            â€” toggle safe/live mode");
  Serial.println("  /stop            â€” force all relays OFF");
  Serial.println("==========================================");
}

// ============================================================================
// ARDUINO LOOP â€” polled every loop() iteration
// ============================================================================
void loop() {
  server.handleClient();

  // ---- Read RPM from PC817 pulser interrupt ----
  noInterrupts();
  unsigned long interval = pulseIntervalUs;
  unsigned long ageUs    = micros() - lastPulseUs;
  interrupts();
  // RPM valid only if we've seen a pulse recently (age < 500ms) AND interval known
  currentRpm = (interval == 0 || ageUs > 500000UL) ? 0 : (60000000UL / interval);

  unsigned long now = millis();

  // ---- Debounced Shift Switch (Active LOW) ----
  // Raw reading updates lastShiftState immediately; shiftStable follows once
  // the reading has held steady for DEBOUNCE_MS. Press = falling edge of the
  // debounced level. (Edge check on the raw pin can never fire because the
  // 20ms-stable condition only becomes true after lastShiftState is LOW.)
  int shiftReading = digitalRead(PIN_SHIFT_SW);
  static unsigned long shiftChangeMs = 0;
  static int shiftStable = HIGH;
  if (shiftReading != lastShiftState) {
    shiftChangeMs  = now;
    lastShiftState = shiftReading;
  }
  if ((now - shiftChangeMs) > DEBOUNCE_MS && shiftStable != lastShiftState) {
    shiftStable = lastShiftState;
    if (shiftStable == LOW && now > lockoutEndMs) {
      launchArmed  = false;
      cuttingShift = true;
      cutEndMs     = now + (unsigned long)cutMs;
      lockoutEndMs = now + (unsigned long)cutMs + (unsigned long)lockoutMs;
      Serial.println("[SHIFT] Shift pedal pressed â€” cut enabled, lockout started");
    }
  }

  // Shift cut auto-expire
  if (cuttingShift && now >= cutEndMs) {
    cuttingShift = false;
    Serial.println("[SHIFT] Cut period expired â€” spark restored");
  }

  // ---- Debounced Launch Switch (Active LOW) ----
  static unsigned long launchChangeMs = 0;
  int launchReading = digitalRead(PIN_LAUNCH_SW);
  if (launchReading != lastLaunchState) {
    launchChangeMs  = now;
    lastLaunchState = launchReading;
  }
  if ((now - launchChangeMs) > DEBOUNCE_MS && launchStable != lastLaunchState) {
    launchStable = lastLaunchState;
    if (launchStable == LOW) {
      launchArmed = !launchArmed;
      if (launchArmed) launchStartMs = now;
      Serial.printf("[LAUNCH] 2-Step button pressed â€” armed=%s\n", launchArmed ? "true" : "false");
    }
  }

  // Auto-off timer for 2-Step
  if (launchArmed && maxHoldSec > 0.0f) {
    if ((now - launchStartMs) >= (unsigned long)(maxHoldSec * 1000.0f)) {
      launchArmed = false;
      Serial.println("[LAUNCH] Auto-off timer reached â€” 2-Step disarmed");
    }
  }

  // ---- Bench test auto-expire ----
  if (benchLaunchTest && now >= benchLaunchEndMs) {
    benchLaunchTest = false;
    launchArmed = false;
    Serial.println("[TEST] Bench test auto-expired");
  }

  // ---- RPM-gated 2-Step bounce logic ----
  // In live mode: only allow bounce when RPM >= launchRpm and we have valid pulses
  // In bench mode: always allow (safer for testing)
  bool rpmReady = benchSafeMode ? true :
                  (currentRpm >= (unsigned int)launchRpm && currentRpm > 0);

  // ---- Aux (launch) relay bounce with debounce guard ----
  bool cutRelayOn = cuttingShift;
  bool auxRelayOn = false;

  if (!cuttingShift && launchArmed && rpmReady) {
    // Toggle aux relay every stepPeriod ms â€” respect audible mode (150ms) vs normal (60ms)
    unsigned long stepPeriod = (benchSafeMode || audibleVerifyMode) ? 150UL : LAUNCH_BOUNCE_MS;
    if ((now - lastRelayToggleMs) >= stepPeriod) {
      latchedAuxState = !latchedAuxState;
      lastRelayToggleMs = now;
      Serial.printf("[BOUNCE] Aux relay toggle (stepPeriod=%lums, armed=%d, rpm=%d)\n",
                    stepPeriod, launchArmed, currentRpm);
    }
    auxRelayOn = latchedAuxState;
  } else {
    // Reset latched state when not actively bouncing
    latchedAuxState = false;
  }

  // ---- Apply relays through the single arbiter ----
  applyRelays(cutRelayOn, auxRelayOn);
}
