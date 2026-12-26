# Hardware-Control Review — Legacy Firmware (Qualified Review Only)

> **DO NOT FLASH OR CONNECT TO A LIVE MOTORCYCLE WITHOUT QUALIFIED REVIEW.**
> This document records hardware-control functionality found in the preserved
> original firmware. It is **documentation only**. None of these capabilities
> are implemented, ported, or activated in the modern website or in
> `firmware/MotoLaunch_ESP32/MotoLaunch_ESP32.ino`.

## Source of truth

- Preserved verbatim copy: `firmware/legacy/original-firmware/MotoLaunchPro_Bench.ino`
- Original header: `MOTO-LAUNCH PRO (SET 1) — BENCH-TEST FIRMWARE v3`
- SHA-256: `B014842D579005E3896ED6C119DA298B53A861EB9D669500FB9AADABC9321330`
- No `.h`, `.cpp`, `platformio.ini`, or `sketch.yaml` files exist in the original project.

## Board, dependencies, and Wi-Fi

| Item | Value |
|---|---|
| Board | ESP32 development module (Arduino IDE, ESP32 Dev Module assumed; no board metadata file) |
| Libraries | ESP32 Arduino core built-ins only: `WiFi.h`, `WebServer.h`, `Preferences.h` |
| Wi-Fi mode | Soft Access Point |
| SSID / Password | `QuickShifter_Pro` / `12345678` (hardcoded, WPA2) |
| IP | Default AP gateway `192.168.4.1` (no `softAPConfig` call) |
| Web server | `WebServer server(80)` |

## GPIO assignments (unchanged — do not silently alter)

| Macro | GPIO | Direction / Mode | Documented purpose |
|---|---|---|---|
| `PIN_RELAY_CUT` | `16` | `OUTPUT` | Primary blue relay (Songle SRD-05VDC-SL-C), spark/battery cut; NC + COM in series with +12V CDI wire |
| `PIN_RELAY_AUX` | `17` | `OUTPUT` | Secondary blue relay, 2-step / launch cut aux |
| `PIN_SHIFT_SW` | `26` | `INPUT_PULLUP` | Shift pedal pull switch, active LOW to GND |
| `PIN_LAUNCH_SW` | `25` | `INPUT_PULLUP` | Handlebar 2-step momentary button, active LOW |
| `PIN_PULSER` | `27` | `INPUT_PULLUP` | PC817 optocoupler OUT (RPM pulse), `FALLING` interrupt |

`RELAY_ACTIVE_HIGH true`. Startup calls `applyRelays(false, false)` to force both relays off.

## Hardware-control functionality present in legacy firmware

These behaviors exist **only in the preserved legacy sketch** and are listed for
qualified review:

- `applyRelays(cutRelayOn, auxRelayOn)` drives GPIO 16 and GPIO 17 directly.
- `onPulserPulse()` ISR (`IRAM_ATTR`, FALLING on GPIO 27) computes RPM from
  `pulseIntervalUs`; `currentRpm = 60000000 / interval` when pulse age < 500 ms.
- Debounced shift pedal (20 ms) triggers an ignition cut of `cutMs` (default 75 ms)
  plus `lockoutMs` (default 300 ms) cooldown.
- Debounced handlebar button arms/disarms 2-step launch with `maxHoldSec`
  auto-off (default 4.0 s).
- RPM-gated 2-step relay bounce at `launchRpm` (default 4000 RPM), 60 ms half-period
  (150 ms in BENCH or audible mode).
- NVS flash profile (`motolaunch` namespace): `cut`, `rpm`, `hold`, `lock`,
  `model`, `cc`, `ign`, `setup`, `idle`, `shift`, `max`, `mode`; with startup
  range validation (`validateAndFixDefaults`) and persisted BENCH/LIVE toggle.
- 3-second boot-up safety delay (`SAFE_MODE_WAIT_MS`), verbose serial debug.

## Legacy HTTP endpoints (classified)

| Endpoint | Class | Website usage |
|---|---|---|
| `GET /` | Full HTML tuning/control dashboard | Not used |
| `GET /status` | **Read-only JSON** `{rpm, cutting, armed, safe, launchBtn}` | **Read-only integration target** |
| `GET /save` | Writes NVS tuning profile | Excluded |
| `GET /test` | Shift-cut relay pulse (bench) | Excluded |
| `GET /launch_test` | 2-step relay bench pulse | Excluded |
| `GET /audible` | Relay click-rate toggle | Excluded |
| `GET /safe` | BENCH/LIVE safety mode toggle | Excluded |
| `GET /stop` | Force all relays OFF | Excluded |

The modern website only performs read-only `GET /status` (or `GET /api/status`
on the new diagnostic sketch). It never issues any control or tuning request.

## Compatibility considerations

- The legacy firmware and the derived read-only local bridge both use AP
  `QuickShifter_Pro` on port 80 at `192.168.4.1`; they cannot run
  simultaneously on one ESP32 (choose one to flash).
- The legacy `/status` JSON schema and the new `/api/status` schema differ; the
  website auto-detects both by response shape.
- Neither firmware sends CORS headers. A page served from GitHub Pages
  (`https://…`) cannot fetch a local ESP32 (`http://192.168.4.1`) due to CORS
  and mixed-content restrictions. Read-only device data is only available when
  the website is served by the ESP32 itself (same-origin local AP).
