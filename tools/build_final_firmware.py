#!/usr/bin/env python3
"""
build_final_firmware.py

Converts the user's final firmware source (tools/final_firmware_source.ino)
into a fully self-contained, Arduino-ready sketch at:

    firmware/MotoLaunchPro_Final/MotoLaunchPro_Final.ino

What it does:
  1. Downscales / optimizes Logo/Logo.png with Pillow (1024x1024 -> 256x256
     quantized PNG) so it fits in ESP32 flash.
  2. Emits the logo as a PROGMEM C array (LOGO_PNG) injected into the sketch.
  3. Replaces the CSS-gradient placeholder logo with an <img src="/logo.png">.
  4. Adds a serveLogo() handler and registers server.on("/logo.png", ...).

Re-run this script any time the source template or logo changes:
    python tools/build_final_firmware.py
"""

import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC_INO = os.path.join(ROOT, "tools", "final_firmware_source.ino")
LOGO_PNG = os.path.join(ROOT, "Logo", "Logo.png")
OUT_DIR = os.path.join(ROOT, "firmware", "MotoLaunchPro_Final")
OUT_INO = os.path.join(OUT_DIR, "MotoLaunchPro_Final.ino")

LOGO_MAX_PX = 256          # final logo width/height cap
MAX_LOGO_BYTES = 60 * 1024  # sanity cap for the optimized PNG

OLD_CSS = ('.logo{width:34px;height:34px;border-radius:10px;'
           'background:linear-gradient(135deg,#ef4444,#f59e0b);'
           'display:flex;align-items:center;justify-content:center;'
           'font-weight:900;font-size:13px;color:#fff}')
NEW_CSS = '.logo{width:34px;height:34px;border-radius:10px;object-fit:cover;display:block}'

OLD_DIV = '<div class="logo">ML</div>'
NEW_DIV = '<img class="logo" src="/logo.png" alt="ML">'
OLD_ROUTE = 'server.on("/", handleRoot);'
NEW_ROUTE = ('server.on("/", handleRoot);\n'
             '  server.on("/logo.png", serveLogo);   // Real logo (PROGMEM)')
ANCHOR = '// ----- Root HTML page ---'


def build_logo_array():
    """Downscale + quantize the logo, return (hex_lines, byte_count)."""
    try:
        from PIL import Image
    except ImportError:
        sys.exit("Pillow is required:  pip install pillow")

    img = Image.open(LOGO_PNG)
    print(f"Logo source: {img.size[0]}x{img.size[1]} {img.mode}")

    side = min(LOGO_MAX_PX, img.size[0], img.size[1])
    size = (side, side)
    rgb = img.convert("RGB").resize(size, Image.LANCZOS)

    # Quantize to an adaptive palette -> dramatically smaller PNG
    pal = rgb.quantize(colors=128, method=Image.MEDIANCUT, dither=Image.FLOYDSTEINBERG)
    import io
    buf = io.BytesIO()
    pal.save(buf, format="PNG", optimize=True)
    data = buf.getvalue()

    # Shrink further if still too big
    while len(data) > MAX_LOGO_BYTES and side > 96:
        side = int(side * 0.75)
        rgb = img.convert("RGB").resize((side, side), Image.LANCZOS)
        pal = rgb.quantize(colors=96, method=Image.MEDIANCUT)
        buf = io.BytesIO()
        pal.save(buf, format="PNG", optimize=True)
        data = buf.getvalue()

    print(f"Logo embedded: {side}x{side} palette PNG, {len(data)} bytes")

    hex_lines = []
    for i in range(0, len(data), 16):
        chunk = data[i:i + 16]
        hex_lines.append("  " + ", ".join(f"0x{b:02X}" for b in chunk) + ",")
    return "\n".join(hex_lines), len(data)


def main():
    with open(SRC_INO, "rb") as f:
        raw = f.read()
    try:
        src = raw.decode("utf-8")
    except UnicodeDecodeError:
        src = raw.decode("cp1252")

    if "PASTE_YOUR_BASE64_HERE" in src:
        sys.exit("Source still contains PASTE_YOUR_BASE64_HERE placeholders - fix template first.")

    # 1. CSS: gradient box -> image box
    if OLD_CSS not in src:
        sys.exit("Could not find the .logo CSS rule in the source template.")
    src = src.replace(OLD_CSS, NEW_CSS)

    # 2. Markup: <div class="logo">ML</div> -> <img src="/logo.png">
    if OLD_DIV not in src:
        sys.exit("Could not find the logo <div> in the source template.")
    src = src.replace(OLD_DIV, NEW_DIV)

    # 3. Route registration
    if OLD_ROUTE not in src:
        sys.exit("Could not find server.on(\"/\", handleRoot); in the source template.")
    src = src.replace(OLD_ROUTE, NEW_ROUTE)

    # 4. Logo data + handler, injected right before the root HTML section
    if ANCHOR not in src:
        sys.exit("Could not find the root HTML anchor comment in the source template.")
    hex_lines, nbytes = build_logo_array()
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
    src = src.replace(ANCHOR, logo_block + ANCHOR, 1)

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
    print("Next: open in Arduino IDE -> ESP32 Dev Module -> Upload")


if __name__ == "__main__":
    main()
