/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   settings-page.js — Website preferences controller
   ========================================================================== */

window.MotoLaunchSettingsPage = {
  init() {
    this.render();
    this.bindControls();
    this.applySettingsUI();
  },

  refresh() {
    this.render();
    this.applySettingsUI();
  },

  render() {
    const container = document.getElementById('settings-list');
    if (!container) return;

    const s = window.MotoLaunchSettings
      ? window.MotoLaunchSettings.get()
      : {
          accentColor: 'primary',
          gaugeSpeed: 'normal',
          compactLayout: false,
          reducedMotion: false,
          simSpeed: 'normal',
          showDecorative: true,
        };

    container.innerHTML = `
      <div class="settings-section">
        <h3>Appearance</h3>
        <div class="settings-item">
          <div>
            <div class="setting-title">Accent colour</div>
            <div class="setting-desc">Choose the dashboard accent colour.</div>
          </div>
          <div class="colour-picker" id="settings-accent-picker">
            <button class="colour-option ${s.accentColor === 'primary' ? 'selected' : ''}" data-accent="primary" aria-label="Red accent" title="Red"></button>
            <button class="colour-option ${s.accentColor === 'secondary' ? 'selected' : ''}" data-accent="secondary" aria-label="Blue accent" title="Blue"></button>
            <button class="colour-option ${s.accentColor === 'success' ? 'selected' : ''}" data-accent="success" aria-label="Green accent" title="Green"></button>
            <button class="colour-option ${s.accentColor === 'warning' ? 'selected' : ''}" data-accent="warning" aria-label="Amber accent" title="Amber"></button>
          </div>
        </div>

        <div class="settings-item">
          <div>
            <div class="setting-title">Gauge animation speed</div>
            <div class="setting-desc">How quickly the simulated needle moves.</div>
          </div>
          <select id="settings-gauge-speed">
            <option value="slow" ${s.gaugeSpeed === 'slow' ? 'selected' : ''}>Slow</option>
            <option value="normal" ${s.gaugeSpeed === 'normal' ? 'selected' : ''}>Normal</option>
            <option value="fast" ${s.gaugeSpeed === 'fast' ? 'selected' : ''}>Fast</option>
          </select>
        </div>

        <div class="settings-item toggle-item">
          <div>
            <div class="setting-title">Compact layout</div>
            <div class="setting-desc">Tighter spacing for smaller screens.</div>
          </div>
          <label class="toggle">
            <input type="checkbox" id="settings-compact" ${s.compactLayout ? 'checked' : ''} />
          </label>
        </div>
      </div>

      <div class="settings-section">
        <h3>Simulation</h3>
        <div class="settings-item">
          <div>
            <div class="setting-title">Simulation speed</div>
            <div class="setting-desc">How quickly simulated RPM values change.</div>
          </div>
          <select id="settings-sim-speed">
            <option value="slow" ${s.simSpeed === 'slow' ? 'selected' : ''}>Slow</option>
            <option value="normal" ${s.simSpeed === 'normal' ? 'selected' : ''}>Normal</option>
            <option value="fast" ${s.simSpeed === 'fast' ? 'selected' : ''}>Fast</option>
          </select>
        </div>

        <div class="settings-item toggle-item">
          <div>
            <div class="setting-title">Reduced motion</div>
            <div class="setting-desc">Disable animations for accessibility.</div>
          </div>
          <label class="toggle">
            <input type="checkbox" id="settings-reduced-motion" ${s.reducedMotion ? 'checked' : ''} />
          </label>
        </div>

        <div class="settings-item toggle-item">
          <div>
            <div class="setting-title">Show decorative graphics</div>
            <div class="setting-desc">Toggle non-essential visual effects.</div>
          </div>
          <label class="toggle">
            <input type="checkbox" id="settings-decorative" ${s.showDecorative ? 'checked' : ''} />
          </label>
        </div>
      </div>

      <div class="settings-actions">
        <button class="btn btn-danger" id="settings-reset" aria-label="Reset all website preferences">Reset preferences</button>
      </div>
    `;
  },

  bindControls() {
    // Accent colour picker
    const picker = document.getElementById('settings-accent-picker');
    if (picker) {
      picker.addEventListener('click', (e) => {
        const btn = e.target.closest('[data-accent]');
        if (!btn) return;
        const accent = btn.dataset.accent;
        window.MotoLaunchSettings.set('accentColor', accent);
        this.render();
      });
    }

    // Gauge speed
    const gaugeSpeed = document.getElementById('settings-gauge-speed');
    if (gaugeSpeed) {
      gaugeSpeed.addEventListener('change', (e) => {
        window.MotoLaunchSettings.set('gaugeSpeed', e.target.value);
      });
    }

    // Compact layout
    const compact = document.getElementById('settings-compact');
    if (compact) {
      compact.addEventListener('change', (e) => {
        window.MotoLaunchSettings.set('compactLayout', e.target.checked);
      });
    }

    // Reduced motion
    const reduced = document.getElementById('settings-reduced-motion');
    if (reduced) {
      reduced.addEventListener('change', (e) => {
        window.MotoLaunchSettings.set('reducedMotion', e.target.checked);
      });
    }

    // Sim speed
    const simSpeed = document.getElementById('settings-sim-speed');
    if (simSpeed) {
      simSpeed.addEventListener('change', (e) => {
        window.MotoLaunchSettings.set('simSpeed', e.target.value);
      });
    }

    // Decorative
    const decorative = document.getElementById('settings-decorative');
    if (decorative) {
      decorative.addEventListener('change', (e) => {
        window.MotoLaunchSettings.set('showDecorative', e.target.checked);
      });
    }

    // Reset
    const reset = document.getElementById('settings-reset');
    if (reset) {
      reset.addEventListener('click', () => {
        if (confirm('Reset all website preferences to defaults?')) {
          window.MotoLaunchSettings.reset();
          this.render();
          window.MotoLaunchToast
            ? window.MotoLaunchToast.show('Preferences reset')
            : alert('Preferences reset');
        }
      });
    }
  },

  applySettingsUI() {
    const s = window.MotoLaunchSettings ? window.MotoLaunchSettings.get() : {};
    if (s.reducedMotion) {
      document.documentElement.style.setProperty('--reduced-motion', 'reduce');
    }
  },
};
