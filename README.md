# Moto-Launch Pro — Set 1

A premium, responsive, simulated motorcycle diagnostic dashboard website. Built as a standalone frontend prototype for an ESP32-based project. Works directly from `index.html` and is compatible with GitHub Pages.

> **Important:** This is a visual dashboard prototype only. All data is **simulated**. No hardware connection, ignition control, launch control logic, or hardware-changing commands are implemented.

## Preview

Open `index.html` in any modern browser. No build tools, dependencies, or server required.

```
moto-launch-ui/
└── index.html        # open this file
```

## Features

- **Overview page** — Central SVG tachometer (0–14,000 RPM) with animated needle, digital RPM readout, status cards, feature information cards (Quick Shifter, 2-Step Launch Control), simulated RPM history graph, and start/stop/clear simulation controls.
- **Monitor page** — Dedicated telemetry view with large gauge, session timer, min/max/average RPM, sample graph, and simulation controls.
- **Data Log page** — Sample session history stored in LocalStorage. View, delete, and export sessions as CSV. Empty state when no sessions exist.
- **Device page** — Device information (name, set, type, connection, firmware, IP, Wi-Fi, browser, last refresh). Defaults to OFFLINE. Refresh UI button updates website information only.
- **Settings page** — Harmless website preferences: accent colour, gauge animation speed, compact layout, reduced motion, simulation speed, show/hide decorative graphics, and reset preferences. Stored in LocalStorage.
- **About page** — Project details, technology stack, offline-first explanation, simulation disclaimer, repository link.
- **Responsive design** — Optimized for 320px+ and phone widths 360px–430px, with desktop cinematic layout and mobile bottom navigation.
- **Accessibility** — Semantic HTML, ARIA labels, keyboard navigation, visible focus indicators, reduced-motion support, screen-reader-friendly status messages.

## Design direction

Inspired by Tech2 Racing motorcycle dashboards, Vance & Hines FP4 styling, modern motorcycle companion apps, premium automotive digital instrument clusters, and futuristic racing game HUDs.

- Dark carbon-inspired backgrounds (`#08090C`)
- Red performance accents (`#FF2638`)
- Metallic gauge styling with thin borders and angular corners
- Subtle neon/glow effects
- Large readable numbers
- Rajdhani (headings) / Inter (body) / monospace (technical values) with system fallbacks

## Technology stack

- HTML5
- CSS3 (CSS Grid, Flexbox, CSS custom properties)
- Vanilla JavaScript
- SVG (gauges and charts)
- LocalStorage (preferences + sample session logs)
- Inline SVG icons (Lucide-style)

No React, Node.js, npm, paid APIs, backend servers, databases, or external build tools.

## Folder structure

```text
moto-launch-ui/
├── index.html
├── README.md
├── css/
│   ├── variables.css      # Design system (colours, typography, spacing)
│   ├── layout.css         # Page layout, header, nav, cards, grid
│   ├── components.css     # Gauge, charts, toggles, tables, buttons
│   ├── dashboard.css      # Page-specific dashboard styles
│   └── responsive.css     # Mobile & responsive overrides
├── js/
│   ├── app.js             # Application entry point
│   ├── navigation.js      # Page switching, keyboard & mobile nav
│   ├── gauge.js           # SVG tachometer (0–14,000 RPM)
│   ├── charts.js          # SVG telemetry charts
│   ├── simulation.js      # Simulated RPM data (no hardware)
│   ├── settings.js        # Website preferences (LocalStorage)
│   ├── toast.js           # Toast notifications
│   ├── device-link.js     # Read-only ESP32 diagnostic link (auto-detect)
│   ├── overview.js        # Overview page controller
│   ├── monitor.js         # Monitor page controller
│   ├── logs.js            # Data Log page controller
│   ├── device.js          # Device page controller
│   └── settings-page.js   # Settings page controller
├── assets/
│   ├── icons/
│   └── images/
└── firmware/
    ├── legacy/
    │   ├── original-firmware/
    │   │   └── MotoLaunchPro_Bench.ino   # Unchanged v3 bench firmware
    │   └── HARDWARE_CONTROL_REVIEW.md    # Qualified-review documentation
    ├── MotoLaunch_ESP32/
    │   ├── MotoLaunch_ESP32.ino   # Derived read-only local bridge (captive portal + /status)
    │   ├── website_data.h         # Auto-generated website embedded in flash
    │   └── data/                  # Optional reference copy of the website
    │       ├── index.html
    │       ├── css/
    │       ├── js/
    │       └── assets/images/
    └── MotoLaunchPro_Final/
        └── MotoLaunchPro_Final.ino # Full bench firmware w/ Virtual Cockpit UI + real logo
└── tools/
    ├── build_website_header.py     # Regenerates website_data.h from root website
    ├── final_firmware_source.ino   # Editable source template for the final firmware
    └── build_final_firmware.py     # Builds the final firmware (embeds logo as PROGMEM)
```

The website and firmware are kept separate. The modern website never sends
control, tuning, relay, ignition, or launch commands.

## Local testing

1. Open the folder in VS Code (or any code editor).
2. Right-click `index.html` → "Open with Live Server" (recommended), or simply double-click `index.html` to open it in your browser.
3. Navigate between pages using the top navigation bar (desktop) or bottom navigation (mobile).
4. Click **Start simulation** on the Overview or Monitor page to see the animated tachometer and graph.
5. Open browser DevTools → Console to verify there are no errors.
6. Test LocalStorage: change a setting on the Settings page, refresh the page, and confirm it persists.
7. Test CSV export: create a sample session on the Data Log page, then click Export.

### VS Code instructions

1. Open VS Code: `code .` from the `moto-launch-ui` folder, or File → Open Folder.
2. Install the **Live Server** extension (Ritwick Dey) for auto-reload.
3. Click the **Go Live** button in the status bar, or right-click `index.html` → **Open with Live Server**.
4. The site will be served at `http://127.0.0.1:5500` (or similar).
5. Use the **Preview** panel or open DevTools (F12) to test mobile viewports (Device Toolbar).

## ESP32 local read-only bridge (derived from original v3)

`firmware/MotoLaunch_ESP32/MotoLaunch_ESP32.ino` is a **derived, read-only**
sketch based on your original `MotoLaunchPro_Bench.ino` (v3 bench-test firmware).
It preserves the original project identity, Wi-Fi AP, GPIO input assignments,
PC817 RPM measurement, and `/status` JSON schema, and additionally **serves the
modern website from ESP32 flash (embedded in the sketch)** at `http://192.168.4.1` — so the new
racing dashboard displays **real RPM** when connected to the ESP32 AP.

The original v3 firmware remains **unchanged** at
`firmware/legacy/original-firmware/MotoLaunchPro_Bench.ino`.

> **Safety:** This derived sketch is read-only. Relay outputs (GPIO 16/17) are
> forced OFF at boot and **never energized**. No ignition control, shift cut,
> 2-step launch logic, or tuning writes are implemented. None of the legacy
> control endpoints (`/save`, `/test`, `/launch_test`, `/safe`, `/stop`,
> `/audible`) exist. Never connect to a running motorcycle without qualified
> review (`firmware/legacy/HARDWARE_CONTROL_REVIEW.md`).

### What the local bridge provides

- Wi-Fi AP (preserved): SSID `QuickShifter_Pro`, password `12345678`, IP `192.168.4.1`
- **Captive portal:** catch-all DNS on port 53 + DHCP portal URL + HTTP 302 redirects, so phones and laptops automatically open `http://192.168.4.1` when they join the AP (Android, iOS, Windows)
- Preserved GPIO inputs: `27` PC817 pulser (FALLING ISR), `26` shift switch, `25` 2-step button (all read-only)
- `GET /status` — **v3-compatible**: `{"rpm":…,"cutting":0,"armed":0,"safe":1,"launchBtn":…}` (real PC817 RPM)
- `GET /api/status` — extended read-only JSON with Wi-Fi info and `"--"` for unavailable sensors
- `GET /` and static assets — **modern website embedded directly in firmware flash** (`website_data.h`), no LittleFS upload required
- Any non-GET request returns `405 Method Not Allowed` with a read-only message

### Arduino IDE setup instructions

1. **Install Arduino IDE** — download from [arduino.cc/software](https://www.arduino.cc/software) (Arduino IDE 2.x recommended).
2. **Add the ESP32 board package:**
   - Open **File → Preferences**.
   - In **Additional boards manager URLs**, add:
     `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
   - Click **OK**.
3. **Install the ESP32 core:**
   - Open **Tools → Board → Boards Manager**.
   - Search for `esp32` and install **"esp32 by Espressif Systems"**.
4. **Open the sketch:**
   - **File → Open** → select `firmware/MotoLaunch_ESP32/MotoLaunch_ESP32.ino`.
   - Keep `website_data.h` in the same folder — it contains the entire website
     embedded in flash, so **only one sketch upload is needed** (no LittleFS plugin).
   - **After editing the root website** (`index.html`, `css/`, `js/`, logo), regenerate
     the embedded header from the repository root:
     `python tools/build_website_header.py`
     then upload the sketch again.
5. **Select the board and port:**
   - **Tools → Board → esp32 → ESP32 Dev Module**
   - **Tools → Port** → select the COM port (Windows) or `/dev/cu.usbserial-*` (macOS/Linux).
   - If the port does not appear, hold **BOOT** while connecting USB, or install the USB-to-UART driver (CP210x / CH340).
7. **Upload the sketch:**
   - Click **Upload** (→) for `MotoLaunch_ESP32.ino`. If upload fails, hold **BOOT** during upload.
8. **Verify:**
   - Open **Tools → Serial Monitor** at `115200` baud to confirm `Website: http://192.168.4.1 (embedded in flash)`, `Portal: ACTIVE (auto-open)`, AP `QuickShifter_Pro`, IP `192.168.4.1`.
   - Connect your phone/computer to Wi-Fi `QuickShifter_Pro` / `12345678` — the **captive portal should automatically open** the dashboard (if not, open `http://192.168.4.1` manually).
   - The modern dashboard should show `CONNECTED — /status (v3 BENCH)` and real PC817 RPM in **Device RPM (real)**, clearly separate from **SIMULATED RPM**.
   - **http://192.168.4.1/status** returns the v3-compatible JSON.

## Final bench firmware with real logo (MotoLaunchPro_Final)

`firmware/MotoLaunchPro_Final/MotoLaunchPro_Final.ino` is the converted final
bench firmware: the full Virtual Cockpit / oscilloscope UI, all control
endpoints (`/save`, `/test`, `/launch_test`, `/audible`, `/safe`, `/stop`,
`/status`), BENCH/LIVE mode, NVS profiles — with the **real project logo**
embedded as a PROGMEM array and served from `GET /logo.png`, replacing the
CSS-gradient placeholder in the header.

It is **auto-generated** — do not edit the `.ino` directly:

- Editable source: `tools/final_firmware_source.ino`
- Rebuild: `python tools/build_final_firmware.py` (requires Pillow)
- The build script downscales `Logo/Logo.png` (1024×1024 → 256×256 palette
  PNG, ~38 KB) and injects it as `LOGO_PNG[] PROGMEM` plus a `serveLogo()`
  handler and the `server.on("/logo.png", serveLogo)` route.

### Upload the final firmware

1. **File → Open** → select `firmware/MotoLaunchPro_Final/MotoLaunchPro_Final.ino`
   (single self-contained sketch — no extra header files needed).
2. **Tools → Board → esp32 → ESP32 Dev Module**, select your COM port.
3. Click **Upload** (hold **BOOT** if it fails; close Serial Monitor first —
   it holds the COM port).
4. Open Serial Monitor at `115200` and confirm the boot banner.
5. Connect your phone to `QuickShifter_Pro` / `12345678`, open
   `http://192.168.4.1` — the real logo should appear in the header and all
   Virtual Cockpit controls should work.

> **Safety:** unlike the read-only bridge, this sketch **drives the relays**
> (GPIO 16/17) and implements ignition cut logic. Keep it in BENCH mode and
> follow `firmware/legacy/HARDWARE_CONTROL_REVIEW.md` before ever connecting
> to a motorcycle.

## Existing system compatibility audit

The original system is preserved under `firmware/legacy/original-firmware/MotoLaunchPro_Bench.ino`
("MOTO-LAUNCH PRO (SET 1) — BENCH-TEST FIRMWARE v3"), copied **verbatim** from
the original source (SHA-256 `B014842D579005E3896ED6C119DA298B53A861EB9D669500FB9AADABC9321330`).
Empty `v2\v2.ino` and `v1dashboard\v1dashboard.ino` files also exist outside this repository.
No `.h`, `.cpp`, `platformio.ini`, or `sketch.yaml` files exist.

| Area | Original system (`MotoLaunchPro_Bench.ino`) | Derived local bridge (`MotoLaunch_ESP32.ino`) |
|---|---|---|
| Board | ESP32 development module (Arduino IDE, ESP32 Dev Module assumed) | ESP32 Dev Module |
| Dependencies | ESP32 core built-ins only: `WiFi.h`, `WebServer.h`, `Preferences.h` | ESP32 core built-ins only: `WiFi.h`, `WebServer.h`, `DNSServer.h` |
| Wi-Fi AP | `QuickShifter_Pro` / `12345678`, default `192.168.4.1` | `QuickShifter_Pro` / `12345678`, `192.168.4.1` (preserved) |
| Read-only endpoint | `GET /status` → `{rpm, cutting, armed, safe, launchBtn}` (real PC817 RPM) | Same `/status` schema + extended `/api/status` |
| Control endpoints | `/save`, `/test`, `/launch_test`, `/audible`, `/safe`, `/stop` | None (non-GET returns 405) |
| GPIO | 16/17 relays, 26 shift, 25 launch, 27 PC817 pulser | Same pin numbers: 27/26/25 read-only; 16/17 forced OFF only |
| Website hosting | Inline legacy HTML at `/` | Modern website embedded in flash at `/` |

Hardware-control behavior, GPIO assignments, and NVS tuning parameters of the
original firmware are documented separately in
`firmware/legacy/HARDWARE_CONTROL_REVIEW.md` for qualified review only. None of
those capabilities are implemented or activated in the modern website or the
new diagnostic sketch.

### Compatibility notes

- Both firmwares use AP IP `192.168.4.1` and port 80; they cannot run on the
  same ESP32 simultaneously.
- `/status` and `/api/status` have different JSON schemas; the website
  auto-detects both by response shape.
- Legacy firmware sends no CORS headers. A page on GitHub Pages (`https://…`)
  cannot fetch a local ESP32 AP (`http://192.168.4.1`) because browsers block
  both cross-origin requests and HTTPS→HTTP mixed content.

## Read-only ESP32 device integration

`js/device-link.js` adds optional, strictly read-only diagnostic connectivity:

- **Auto-detect:** tries `GET /status` (original v3 schema) first, then
  `GET /api/status` (extended). No other endpoints are ever requested.
- **Real vs simulated separation:** real PC817 RPM from legacy `/status` is
  shown as `Device RPM (real)` with source `DEVICE (/status)`; the tachometer
  and history chart remain explicitly `SIMULATED` and never mix with device data.
- **Accurate connection states:** `OFFLINE` when hosted on GitHub Pages or
  `file://`; `CONNECTED` only when actually served by the ESP32 AP
  (`http://192.168.4.1`); `BLOCKED` with an explanatory message when a manual
  probe from localhost hits CORS / mixed-content restrictions.
- **Offline handling:** all device readings show `--` when unavailable; no
  invented values, no fake connection indicator.

To see real device data, upload the derived local bridge sketch and its
LittleFS `data/` folder to your ESP32 and connect to `QuickShifter_Pro` at
`http://192.168.4.1`. On GitHub Pages, the site remains a standalone
offline-first preview.

## GitHub Pages deployment

This project is designed to be hosted on GitHub Pages with no server-side dependencies.

### Method 1: Upload files directly (no Git)

1. Create a new repository on GitHub (e.g. `moto-launch-ui`).
2. Upload all files from this folder to the repository **root** (maintain the `css/`, `js/`, `assets/` structure).
3. In the repository, go to **Settings → Pages**.
4. Under **Build and deployment**, select **Deploy from a branch**.
5. Select branch `main` and folder `/ (root)`, then click **Save**.
6. Wait for deployment; open the published URL shown in Pages.

### Method 2: Using Git locally

```bash
# From inside the moto-launch-ui folder
git init
git add .
git commit -m "Initial Moto-Launch Pro Set 1 dashboard"
git branch -M main
git remote add origin https://github.com/YOUR-USERNAME/moto-launch-ui.git
git push -u origin main
```

Then enable GitHub Pages in the repository settings as described above.

### GitHub Pages notes

- All file paths are relative (e.g. `css/variables.css`, `js/app.js`).
- No API keys, secrets, server-side code, or personal information in source files.
- Works under a repository subdirectory (e.g. `https://user.github.io/moto-launch-ui/`).
- Supports direct refresh (single-page navigation via URL `?page=` param).
- Offline after files load (no network required).

## Simulation disclaimer

The website's tachometer, history graphs, and session data are **simulated**.
The optional read-only device link can display an ESP32's `Device RPM (real)`
when served same-origin by the legacy firmware, but the website:

- Never connects to a motorcycle or reads real vehicle sensors directly.
- Never implements ignition control or launch control logic.
- Never sends hardware-changing commands, tuning parameters, or relay activation.
- Never invents unavailable sensor values; they display as `--`.
- Preserves the original bench firmware unchanged and documents its
  hardware-control behavior separately for qualified review.

## Current limitations

- GitHub Pages and local ESP32 AP networking are not identical: GitHub Pages
  cannot fetch `http://192.168.4.1` due to CORS and mixed-content rules.
- The read-only device link requires the website to be served by the ESP32
  itself (same-origin) to display real `/status` RPM.
- The derived local bridge reads real PC817 RPM on GPIO 27 but does not read battery voltage, temperature, or other vehicle sensors (shown as `--`).
- The website is embedded in flash; after editing root website files you must run `python tools/build_website_header.py` and re-upload the sketch.
- Session history and preferences persist only in the browser's LocalStorage (clearing site data removes them).
- CSV export contains simulated samples only.
- No user accounts or cloud sync.

## Future UI roadmap

- Real ESP32 WebSocket / serial bridge integration (optional, behind a flag).
- Additional gauges (temperature, voltage, throttle position).
- Data log graph zoom and date-range filtering.
- Dark / light theme variants.
- More export formats (JSON).
- Persistent session naming and notes.

## License

This is a prototype UI. No branded logos or copyrighted interfaces are copied directly.
