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
    └── MotoLaunch_ESP32/
        └── MotoLaunch_ESP32.ino   # Optional read-only ESP32 diagnostic sketch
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

## ESP32 diagnostic firmware (optional)

A separate, standalone Arduino sketch is included at
`firmware/MotoLaunch_ESP32/MotoLaunch_ESP32.ino`. It creates a Wi-Fi access
point with a **read-only** diagnostic dashboard and a JSON status endpoint.

> **Safety:** This sketch is read-only. It configures **no GPIO outputs** and
> implements **no ignition control, relay switching, fuel/spark commands, or
> motorcycle launch-control logic**. All RPM values are simulated in software.
> Never connect it to a running motorcycle.

### What the firmware provides

- Wi-Fi Access Point: SSID `MotoLaunch-Pro-Set1`, password `moto12345`
- Static IP: `192.168.4.1`
- `GET /` — compact read-only diagnostic dashboard (auto-refreshing)
- `GET /api/status` — JSON device status + simulated RPM data
- Any non-GET request returns `405 Method Not Allowed` with a read-only message
- Unavailable sensor readings (battery voltage, temperature) report `"--"`

Example `/api/status` response:

```json
{
  "device": "Moto-Launch Pro",
  "set": "Set 1",
  "firmware": "1.0.0-diagnostic",
  "connection": "ONLINE",
  "readOnly": true,
  "controlsEnabled": false,
  "wifi": { "mode": "AP", "ssid": "MotoLaunch-Pro-Set1", "ip": "192.168.4.1", "clients": 1 },
  "dataSource": "SIMULATED",
  "simulated": { "rpm": 4820, "maxRpm": 9130, "samples": 142 },
  "sensors": { "batteryVoltage": "--", "temperature": "--" },
  "uptimeSeconds": 42
}
```

### Arduino IDE setup instructions

1. **Install Arduino IDE** — download from [arduino.cc/software](https://www.arduino.cc/software) (Arduino IDE 2.x recommended).
2. **Add the ESP32 board package:**
   - Open **File → Preferences**.
   - In **Additional boards manager URLs**, add:
     `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
   - Click **OK**.
3. **Install the ESP32 core:**
   - Open **Tools → Board → Boards Manager**.
   - Search for `esp32` and install **"esp32 by Espressif Systems"** (wait for download to finish).
4. **Open the sketch:**
   - **File → Open** → select `firmware/MotoLaunch_ESP32/MotoLaunch_ESP32.ino`.
5. **Select the board and port:**
   - **Tools → Board → esp32 → ESP32 Dev Module**
   - **Tools → Port** → select the COM port (Windows) or `/dev/cu.usbserial-*` (macOS/Linux) for your ESP32.
   - If the port does not appear, hold the ESP32 **BOOT** button while connecting USB, or install the USB-to-UART driver (CP210x / CH340).
6. **Upload:** click the **Upload** (→) button. If upload fails, hold **BOOT** during upload.
7. **Verify:**
   - Open **Tools → Serial Monitor** at `115200` baud to see the AP credentials and IP.
   - On your phone or computer, connect to Wi-Fi network `MotoLaunch-Pro-Set1` with password `moto12345`.
   - Open `http://192.168.4.1` for the read-only dashboard, or `http://192.168.4.1/api/status` for JSON.
8. **Customize (optional):** edit `AP_SSID` and `AP_PASSWORD` near the top of the `.ino` file (WPA2 password must be at least 8 characters).

## Existing system compatibility audit

The original system is preserved under `firmware/legacy/original-firmware/MotoLaunchPro_Bench.ino`
("MOTO-LAUNCH PRO (SET 1) — BENCH-TEST FIRMWARE v3"), copied **verbatim** from
the original source (SHA-256 `B014842D579005E3896ED6C119DA298B53A861EB9D669500FB9AADABC9321330`).
Empty `v2\v2.ino` and `v1dashboard\v1dashboard.ino` files also exist outside this repository.
No `.h`, `.cpp`, `platformio.ini`, or `sketch.yaml` files exist.

| Area | Original system (`MotoLaunchPro_Bench.ino`) | Modern diagnostic sketch (`MotoLaunch_ESP32.ino`) |
|---|---|---|
| Board | ESP32 development module (Arduino IDE, ESP32 Dev Module assumed) | ESP32 Dev Module |
| Dependencies | ESP32 core built-ins only: `WiFi.h`, `WebServer.h`, `Preferences.h` | ESP32 core built-ins only: `WiFi.h`, `WebServer.h` |
| Wi-Fi AP | `QuickShifter_Pro` / `12345678`, default `192.168.4.1` | `MotoLaunch-Pro-Set1` / `moto12345`, `192.168.4.1` |
| Read-only endpoint | `GET /status` → `{rpm, cutting, armed, safe, launchBtn}` (real PC817 RPM) | `GET /api/status` → device status + `SIMULATED` RPM |
| Control endpoints | `/save`, `/test`, `/launch_test`, `/audible`, `/safe`, `/stop` | None (non-GET returns 405) |
| GPIO | 16/17 relays, 26 shift, 25 launch, 27 PC817 pulser | None configured |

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

- **Auto-detect:** tries `GET /status` (legacy) first, then `GET /api/status`
  (new diagnostic sketch). No other endpoints are ever requested.
- **Real vs simulated separation:** real PC817 RPM from legacy `/status` is
  shown as `Device RPM (real)` with source `DEVICE (/status)`; the tachometer
  and history chart remain explicitly `SIMULATED` and never mix with device data.
- **Accurate connection states:** `OFFLINE` when hosted on GitHub Pages or
  `file://`; `CONNECTED` only when actually served by the ESP32 AP
  (`http://192.168.4.1`); `BLOCKED` with an explanatory message when a manual
  probe from localhost hits CORS / mixed-content restrictions.
- **Offline handling:** all device readings show `--` when unavailable; no
  invented values, no fake connection indicator.

To see real device data, upload the modern website files into the ESP32 web
server (or serve them alongside `/status`) and connect to the ESP32 Wi-Fi AP.
On GitHub Pages, the site remains a standalone offline-first preview.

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
- The `MotoLaunch_ESP32.ino` diagnostic sketch uses simulated RPM only.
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
