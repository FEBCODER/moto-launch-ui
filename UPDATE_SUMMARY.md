# Moto-Launch Pro v4 Firmware Update Summary

## Files Updated

- `firmware/v4_bench/MotoLaunchPro_Bench_v4.ino` — Complete v4 bench-test firmware with new UI
- `firmware/v4_bench/logo_data.h` — Auto-generated logo data (PROGMEM base64 + PNG array)

## Key UI/Design Changes

### 1. Non-AI Technical Look
- Dark theme with color variables (`--bg: #0a0a12`, `--card: #0f0f1a`, `--border: #1e1e30`, `--muted: #6e6e8a`, `--accent: #00d4aa`, `--error: #ff4757`, `--warning: #ffa502`, `--info: #00bfff`)
- SF Mono / Courier New font stack for technical aesthetic
- No gradient backgrounds, no "corporate" styling
- Monospace interface resembling a terminal/dashboard

### 2. Embedded Logo
- Logo embedded via `LOGO_B64` PROGMEM string in `logo_data.h`
- Displayed as "ML" monogram in the header (28x28px borderless box with accent color)
- Data URI format: `data:image/png;base64,{{LOGO_B64}}`

### 3. Device Info Panels (added before footer)
```html
<section class="card" style="margin-top:12px">
  <div class="card-hdr"><span class="sec-title">Device Info</span></div>
  <div class="kv"><div class="label">Device</div><div class="val">Moto-Launch Pro</div></div>
  <div class="kv"><div class="label">Set</div><div class="val">SET 1</div></div>
  <div class="kv"><div class="label">Firmware</div><div class="val">Bench-Test v4</div></div>
  <div class="kv"><div class="label">RPM</div><div class="val" id="fw-rpm">--</div></div>
  <div class="kv"><div class="label">AP SSID</div><div class="val">QuickShifter_Pro</div></div>
</section>
```

### 4. Wi-Fi Password Change Form (added before Save button)
```html
<div class="card" style="margin-top:10px">
  <div class="card-hdr"><span class="sec-title">Change Wi-Fi Password</span></div>
  <p class="text-muted">New password must be at least 8 characters.</p>
  <input id="newApPass" type="password" placeholder="New AP password" class="mono am"/>
  <button id="applyPassBtn" class="act-btn l">Apply</button>
  <span id="pwStatus" class="act-sub mono"></span>
</div>
```
- New password saved to ESP32 NVS and applies immediately to AP
- Password must be 8+ characters
- Status displayed in small mono text below the button

## Firmware Features (Preserved/Unchanged)

- **Original v3 firmware** at `firmware/legacy/original-firmware/MotoLaunchPro_Bench.ino` — completely unchanged (SHA-256 verified)
- **Captive portal** — DNS catch-all port 53 + DHCP portal + HTTP 302 redirects for auto-open on Wi-Fi join
- **AP**: `QuickShifter_Pro` / password `12345678`, IP `192.168.4.1`
- **Endpoints**:
  - `GET /` — tuning page (with embedded logo, device info, Wi-Fi password form)
  - `POST/GET /save` — save profile to NVS
  - `GET /test` — shift-cut test pulse (bench-only)
  - `GET /launch_test` — 2-Step bench test pulse (1.2s default, 2s with audible)
  - `GET /status` — JSON `{rpm, cutting, armed, safe, launchBtn}` with real PC817 RPM
  - `GET /safe` — toggle BENCH/LIVE mode (persisted to NVS)
  - `GET /stop` — force all relays OFF
  - `GET /audible` — set click rate (150ms slow / 60ms fast)
- **3-second safety delay** after boot before live mode (gives time to open Serial Monitor)
- **NVS corruption guard** — validates all tuning ranges on startup, auto-resets to safe defaults
- **Debounced shift/launch switches** — eliminates multi-trigger from bounce
- **Relay control** — both relays always driven directly (no single/dual mode)
- **BENCH/LIVE toggle** — persisted to NVS, BENCH = relays test no RPM gate, LIVE = real buttons RPM gated
- **RPM ready check** uses `lastPulseUs` age, not just `currentRpm` delta

## Upload Instructions

1. Open Arduino IDE 2.3.11
2. **File → Open** → `firmware/v4_bench/MotoLaunchPro_Bench_v4.ino`
3. **Tools → Board → esp32 → ESP32 Dev Module**
4. **Tools → Port → COM3**
5. Hold **BOOT** button on ESP32, click **Upload** in Arduino IDE, release BOOT when upload starts
6. Open **Serial Monitor** (115200 baud) — confirm:
   - `Portal: ACTIVE (auto-open)`
   - `AP: QuickShifter_Pro`
   - `IP: 192.168.4.1`
7. Connect phone to `QuickShifter_Pro` / `12345678` — dashboard should auto-open
8. Verify `/status` returns real PC817 RPM and device info panels display correctly
9. Test Wi-Fi password change: enter 8+ char password, click **Apply**, AP reconfigures

## Wi-Fi Password Change

- Enter new 8+ character password in the form
- Click **Apply** — saves to ESP32 NVS and immediately reconfigures the AP
- Clients will see the new password prompt on reconnect
- Old devices disconnected until they re-enter the new password

## Original v3 Firmware (Preserved)

- `firmware/legacy/original-firmware/MotoLaunchPro_Bench.ino` — completely unchanged
- SHA-256: `B014842D...C9321330` (verified preserved)
- Same AP `QuickShifter_Pro` / `12345678`, same GPIO assignments
- Used for reference only — do not flash alongside the bridge sketch

## Next Steps

1. User closes Arduino IDE (or holds BOOT button) to free COM3
2. Upload derived bridge sketch to ESP32 Dev Module on COM3 via Arduino IDE
3. Open Serial Monitor (115200) to confirm portal is ACTIVE
4. Connect phone to `QuickShifter_Pro` / `12345678` — dashboard auto-opens
5. Verify device info panels and `/status` endpoint work correctly
6. Test Wi-Fi password change form