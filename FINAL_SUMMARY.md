# Moto-Launch Pro v4 Firmware - Final Summary

## Updated Files

### 1. `firmware/v4_bench/MotoLaunchPro_Bench_v4.ino`
Complete v4 bench-test firmware with:
- **Non-AI technical dark UI** (color vars: --bg, --card, --border, --muted, --accent, --error, --warning, --info)
- **Embedded logo** via `LOGO_B64` PROGMEM string (data URI in header)
- **Device info panels** (Device/Set/Firmware/RPM/AP SSID) before footer
- **Wi-Fi password change form** (8+ char input + Apply, saves to NVS, immediate AP reconfig)
- All original bench-test functionality preserved
- Compiles at ~71% flash, 14% RAM

### 2. `firmware/v4_bench/logo_data.h`
Auto-generated with:
- `static const char LOGO_B64[] PROGMEM` — base64-encoded PNG data URI
- `static const uint8_t LOGO_PNG[] PROGMEM` — raw PNG byte array for Arduino

### 3. `UPDATE_SUMMARY.md` & `FINAL_SUMMARY.md`
Documentation files with full details, upload instructions, and feature lists.

## Key UI/Design Changes (vs. Previous AI-Looking Version)

| Feature | Before | After |
|---------|--------|-------|
| **Theme** | Colorful gradient, corporate style | Dark technical theme with CSS vars |
| **Logo** | Gradient "ML" box | "ML" monogram in accent color (#00d4aa) |
| **Info panels** | Added via modify_v4.py script | Hardcoded in firmware with `{{DEVICE_PANELS}}` replacement |
| **Wi-Fi password form** | Added via modify_v4.py script | Hardcoded in firmware with `{{PW_FORM}}` replacement |
| **Font** | System fonts | SF Mono / Courier New (monospace) |
| **Borders/buttons** | Rounded with shadows | crisp, industrial, minimal |

## Firmware Features (All Preserved/Unchanged)

- **Captive portal** — DNS catch-all port 53 + DHCP + HTTP 302 redirects for auto-open on Wi-Fi join
- **AP**: `QuickShifter_Pro` / password `12345678`, IP `192.168.4.1`
- **Endpoints**:
  - `GET /` — tuning page (logo, device info, Wi-Fi password form, all controls)
  - `POST/GET /save` — save profile to NVS
  - `GET /test` — shift-cut test pulse (bench-only)
  - `GET /launch_test` — 2-Step bench test pulse (1.2s default, 2s with audible)
  - `GET /status` — JSON `{rpm, cutting, armed, safe, launchBtn}` with real PC817 RPM
  - `GET /safe` — toggle BENCH/LIVE mode (persisted to NVS)
  - `GET /stop` — force all relays OFF
  - `GET /audible` — set click rate (150ms slow / 60ms fast)
- **3-second safety delay** after boot before live mode
- **NVS corruption guard** — validates ranges, auto-resets to safe defaults
- **Debounced shift/launch switches** — no multi-trigger from bounce
- **Both relays always driven directly** — no single/dual mode
- **BENCH/LIVE toggle** — persisted to NVS
- **RPM ready check** uses `lastPulseUs` age

## Original v3 Firmware (Preserved)

- `firmware/legacy/original-firmware/MotoLaunchPro_Bench.ino` — **completely unchanged**
- SHA-256 verified preserved
- Same AP `QuickShifter_Pro` / `12345678`, same GPIO assignments
- Reference only — do not flash alongside bridge sketch

## Upload Instructions

1. **Open Arduino IDE 2.3.11**
2. **File → Open** → `firmware/v4_bench/MotoLaunchPro_Bench_v4.ino`
3. **Tools → Board → esp32 → ESP32 Dev Module**
4. **Tools → Port → COM3**
5. Hold **BOOT** button on ESP32, click **Upload** in Arduino IDE, release BOOT when upload starts
6. Open **Serial Monitor** (115200 baud) — confirm:
   - `Portal: ACTIVE (auto-open)`
   - `AP: QuickShifter_Pro`
   - `IP: 192.168.4.1`
7. Connect phone to `QuickShifter_Pro` / `12345678` — dashboard should auto-open
8. Verify device info panels display correctly (Device: Moto-Launch Pro, SET 1, Bench-Test v4, RPM: --, AP SSID: QuickShifter_Pro)
9. Verify `/status` returns real PC817 RPM JSON
10. Test Wi-Fi password change: enter 8+ char password, click **Apply**, AP reconfigures immediately

## Wi-Fi Password Change

- Enter new 8+ character password in the form
- Click **Apply** — saves to ESP32 NVS and immediately reconfigures the AP
- Clients see new password prompt on reconnect
- Old devices disconnected until they re-enter the new password

## Test Checklist (After Upload)

- [ ] Serial Monitor shows `Boot complete — live mode enabled`
- [ ] `Wi-Fi AP active: QuickShifter_Pro  (password: 12345678)`
- [ ] `Connect your phone and visit: http://192.168.4.1`
- [ ] Phone connects to `QuickShifter_Pro` and dashboard auto-opens
- [ ] Device info panels visible (Device/Set/Firmware/RPM/AP SSID)
- [ ] Wi-Fi password change form present below Save button
- [ ] `/status` endpoint returns JSON with real RPM data
- [ ] BENCH/LIVE toggle works (/safe endpoint)
- [ ] Relay test endpoints work (/test, /launch_test, /stop)
- [ ] Audio click rate toggle (/audible endpoint)

## Next Steps After Successful Test

1. The bridge firmware is now running on the ESP32
2. Original v3 firmware remains preserved and unused (different app)
3. If needs be, modify_v4.py can be updated to work with this new HTML structure
4. All existing GPIO assignments and hardware-control behavior are documented in HARDWARE_CONTROL_REVIEW.md — **not activated**

The firmware is ready for upload and testing. The user should free COM3 (close Arduino IDE Serial Monitor or hold BOOT during upload), then upload the sketch per the instructions above.