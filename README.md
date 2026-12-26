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
- **About page** — Project details, technology stack, offline-first explanation, simulation disclaimer, repository placeholder.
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
│   ├── overview.js        # Overview page controller
│   ├── monitor.js         # Monitor page controller
│   ├── logs.js            # Data Log page controller
│   ├── device.js          # Device page controller
│   └── settings-page.js   # Settings page controller
└── assets/
    ├── icons/
    └── images/
```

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

All RPM, gauge, chart, and session data is **simulated**. This website:

- Does **not** connect to an ESP32 or any motorcycle hardware.
- Does **not** implement ignition control.
- Does **not** implement launch control logic.
- Does **not** send hardware-changing commands or relay activation.
- Does **not** read real sensor values; unavailable readings display as `--`.

## Current limitations

- Data is simulated only; no real telemetry.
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
