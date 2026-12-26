#!/usr/bin/env python3
"""
build_final_firmware.py

Single source of truth: tools/final_firmware_source.ino

Outputs:
  1. firmware/MotoLaunchPro_Final/MotoLaunchPro_Final.ino
     - ESP32 sketch, fully self-contained: logo embedded as PROGMEM LOGO_PNG[],
       served from GET /logo.png (both <img> tags in the UI use /logo.png).
  2. cockpit.html  (repo root -> GitHub Pages)
     - Same Virtual Cockpit UI with %tokens% filled with defaults and
       /logo.png pointed at assets/images/logo.png so it works standalone at
       https://febcoder.github.io/moto-launch-ui/cockpit.html
  3. assets/images/logo.png
     - Optimized 256px logo used by cockpit.html.

Rebuild after editing the source template or the logo:
    python tools/build_final_firmware.py
"""

import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC_INO = os.path.join(ROOT, "tools", "final_firmware_source.ino")
LOGO_PNG = os.path.join(ROOT, "Logo", "Logo.png")
OUT_DIR = os.path.join(ROOT, "firmware", "MotoLaunchPro_Final")
OUT_INO = os.path.join(OUT_DIR, "MotoLaunchPro_Final.ino")
OUT_COCKPIT = os.path.join(ROOT, "cockpit.html")
OUT_LOGO = os.path.join(ROOT, "assets", "images", "logo.png")

LOGO_MAX_PX = 256
MAX_LOGO_BYTES = 60 * 1024

# Defaults used for the standalone GitHub Pages cockpit.html
DEFAULTS = {
    "%MODEL%": "250cc Motorcycle",
    "%IDLE%": "1350",
    "%MAX%": "12000",
    "%CUT%": "65",
    "%RPM%": "6500",
    "%HOLD%": "4.0",
    "%LOCK%": "300",
    "%IGN%": "AC-CDI",
}

ROUTE_ANCHOR = 'server.on("/", handleRoot);'
HTML_START = 'R"rawliteral('
HTML_END = ')rawliteral"'
HTML_BLOCK_ANCHOR = 'const char INDEX_HTML[] PROGMEM'


def build_logo():
    """Downscale + quantize the logo. Returns (hex_lines, byte_count)."""
    try:
        from PIL import Image
    except ImportError:
        sys.exit("Pillow is required:  pip install pillow")

    img = Image.open(LOGO_PNG)
    print(f"Logo source: {img.size[0]}x{img.size[1]} {img.mode}")

    side = min(LOGO_MAX_PX, img.size[0], img.size[1])
    rgb = img.convert("RGB").resize((side, side), Image.LANCZOS)
    pal = rgb.quantize(colors=128, method=Image.MEDIANCUT,
                       dither=Image.FLOYDSTEINBERG)
    buf = io.BytesIO()
    pal.save(buf, format="PNG", optimize=True)
    data = buf.getvalue()

    while len(data) > MAX_LOGO_BYTES and side > 96:
        side = int(side * 0.75)
        rgb = img.convert("RGB").resize((side, side), Image.LANCZOS)
        pal = rgb.quantize(colors=96, method=Image.MEDIANCUT)
        buf = io.BytesIO()
        pal.save(buf, format="PNG", optimize=True)
        data = buf.getvalue()

    print(f"Logo optimized: {side}x{side} palette PNG, {len(data)} bytes")

    # Save the optimized logo for the standalone GitHub Pages cockpit
    os.makedirs(os.path.dirname(OUT_LOGO), exist_ok=True)
    with open(OUT_LOGO, "wb") as f:
        f.write(data)

    hex_lines = []
    for i in range(0, len(data), 16):
        chunk = data[i:i + 16]
        hex_lines.append("  " + ", ".join(f"0x{b:02X}" for b in chunk) + ",")
    return "\n".join(hex_lines), len(data)


def extract_html(src):
    """Return the raw HTML between R"rawliteral( ... )rawliteral"."""
    start = src.find(HTML_START)
    end = src.find(HTML_END, start)
    if start < 0 or end < 0:
        sys.exit("Could not find the rawliteral HTML block in the template.")
    return src[start + len(HTML_START):end]


def main():
    with open(SRC_INO, "rb") as f:
        raw = f.read()
    try:
        src = raw.decode("utf-8")
    except UnicodeDecodeError:
        src = raw.decode("cp1252")

    # Strip BOM / zero-width characters that break the Arduino compiler
    # ("'\ufeff' does not name a type")
    for ch in ("\ufeff", "\u200b", "\u200c", "\u200d"):
        src = src.replace(ch, "")

    if "PASTE_YOUR_BASE64_HERE" in src:
        sys.exit("Source still contains PASTE_YOUR_BASE64_HERE - fix template first.")

    # Route registration for the logo
    if ROUTE_ANCHOR not in src:
        sys.exit("Could not find server.on(\"/\", handleRoot); in the template.")
    src = src.replace(
        ROUTE_ANCHOR,
        ROUTE_ANCHOR + '\n  server.on("/logo.png", serveLogo);   // Real logo (PROGMEM)',
        1,
    )

    # Inject PROGMEM logo + handler before the INDEX_HTML block
    if HTML_BLOCK_ANCHOR not in src:
        sys.exit("Could not find the INDEX_HTML block anchor in the template.")
    hex_lines, nbytes = build_logo()
    logo_block = (
        "// ----- Embedded logo (auto-generated from Logo/Logo.png) --------------\n"
        "// DO NOT EDIT by hand - run:  python tools/build_final_firmware.py\n"
        "#include <pgmspace.h>\n"
        f"static const uint8_t LOGO_PNG[{nbytes}] PROGMEM = {{\n"
        f"{hex_lines}\n"
        "}};\n"
        "static const unsigned int LOGO_PNG_LEN = sizeof(LOGO_PNG);\n\n"
        "void serveLogo() {\n"
        "  server.send_P(200, \"image/png\", (const char*)LOGO_PNG, LOGO_PNG_LEN);\n"
        "}\n\n"
    )
    src = src.replace(HTML_BLOCK_ANCHOR, logo_block + HTML_BLOCK_ANCHOR, 1)

    banner = (
        "/*\n"
        " * AUTO-GENERATED FILE - DO NOT EDIT DIRECTLY\n"
        " * Source: tools/final_firmware_source.ino\n"
        " * Rebuild with:  python tools/build_final_firmware.py\n"
        " * Changes belong in the source template, not here.\n"
        " */\n\n"
    )
    os.makedirs(OUT_DIR, exist_ok=True)
    with open(OUT_INO, "w", encoding="utf-8", newline="\n") as f:
        f.write(banner + src)
    print(f"Wrote {OUT_INO} ({os.path.getsize(OUT_INO)} bytes)")

    # ---- Standalone cockpit.html for GitHub Pages ----
    html = extract_html(banner + src)
    for token, value in DEFAULTS.items():
        html = html.replace(token, value)
    html = html.replace("/logo.png", "assets/images/logo.png")
    leftovers = re.findall(r"%[A-Z_]+%", html)
    if leftovers:
        sys.exit(f"Unreplaced tokens remain in cockpit.html: {set(leftovers)}")
    with open(OUT_COCKPIT, "w", encoding="utf-8", newline="\n") as f:
        f.write("<!-- AUTO-GENERATED from tools/final_firmware_source.ino - "
                "run: python tools/build_final_firmware.py -->\n" + html)
    print(f"Wrote {OUT_COCKPIT} ({os.path.getsize(OUT_COCKPIT)} bytes)")
    print("Done.")


if __name__ == "__main__":
    main()
