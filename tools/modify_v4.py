import sys, pathlib, io

# Read the v4 firmware
path = pathlib.Path('firmware\\\\v4_bench\\\\MotoLaunchPro_Bench_v4.ino')
with open(path, 'r', encoding='utf8') as f:
    txt = f.read()

# 1. Embed logo after <header> opening
logo_b64 = open('assets/images/moto-launch-logo.png', 'rb').read().decode('latin1')
logo_html = '<div class="logo"><img src="data:image/png;base64,' + logo_data + '"/></div>'
txt = txt.replace('<header>', '<header>\n  ' + logo_html)

# 2. Add info panels before footer
info_panels = '''
  <section class="card" style="margin-top:12px">
    <div class="card-hdr">
      <span class="sec-title">Device Info</span>
    </div>
    <div class="kv"><div class="label">Device</div><div class="val">Moto-Launch Pro</div></div>
    <div class="kv"><div class="label">Set</div><div class="val">SET 1</div></div>
    <div class="kv"><div class="label">Firmware</div><div class="val">Bench-Test v4</div></div>
    <div class="kv"><div class="label">RPM</div><div class="val" id="fw-rpm">--</div></div>
    <div class="kv"><div class="label">AP SSID</div><div class="val">QuickShifter_Pro</div></div>
  </section>
'''
txt = txt.replace('</footer>', info_panels + '</footer>')

# 3. Add Wi-Fi password form before save button
pw_form = '''
  <div class="card" style="margin-top:10px">
    <div class="card-hdr">
      <span class="sec-title">Change Wi-Fi Password</span>
    </div>
    <div>
      <p class="text-muted">New password must be at least 8 characters.</p>
      <input id="newApPass" type="password" placeholder="New AP password" class="mono am">
      <button id="applyPassBtn" class="act-btn l">Apply</button>
      <span id="pwStatus" class="act-sub mono"></span>
    </div>
  </div>
'''
# Use a unique marker that won't conflict
marker = 'SAVE_PROFILE_MARKER'
txt = txt.replace(marker, pw_form + 'SAVE_PROFILE_MARKER')

with open(path, 'w', encoding='utf8') as f:
    f.write(txt)

print('Done - logo, info panels, and Wi-Fi password form added')
"