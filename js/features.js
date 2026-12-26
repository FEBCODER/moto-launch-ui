/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   features.js — Customizable Features dashboard widgets and simulation
   ========================================================================== */

const SETTINGS_KEY = 'motoLaunchPro.features.config.v1';

function init() {
  const rpmVal = document.getElementById('feature-stat-rpm');
  const uptimeVal = document.getElementById('feature-stat-uptime');
  const wifiStatus = document.getElementById('feature-wifi-status');
  const signalQuality = document.getElementById('feature-signal-quality');
  const warnings = document.getElementById('feature-warnings');
  const simStatus = document.getElementById('feature-sim-status');

  if (uptimeVal) uptimeVal.textContent = '0h 0m';
  if (wifiStatus) wifiStatus.textContent = 'Disconnected';
  if (signalQuality) signalQuality.textContent = '—';
  if (warnings) warnings.textContent = '0';

  const rpmChart = window.MotoLaunchCharts.renderChart('feature-rpm-chart', [], { yLabel: 'RPM' });
  const tempChart = window.MotoLaunchCharts.renderChart('feature-temp-chart', [], { yLabel: '°C', maxRpm: 140 });

  let simInterval = null;
  let rpmHistory = [];
  let tempHistory = [];
  let startTime = null;
  let elapsed = 0;

  function updateSimulation() {
    elapsed += 1;
    if (!startTime) startTime = Date.now();

    const totalSec = Math.floor((Date.now() - startTime) / 1000);
    const mm = Math.floor(totalSec / 60);
    const ss = totalSec % 60;

    const rpm = Math.max(800, Math.min(8000, Math.floor(3000 + Math.sin(elapsed * 0.1) * 500 + (Math.random() - 0.5) * 100)));
    const temp = Math.max(60, Math.min(120, Math.floor(85 + Math.sin(elapsed * 0.15) * 5 + (Math.random() - 0.5) * 10)));

    rpmHistory.push({ t: elapsed, rpm });
    tempHistory.push({ t: elapsed, rpm: temp });

    if (rpmHistory.length > 15) {
      rpmHistory.shift();
      tempHistory.shift();
    }

    if (rpmVal) rpmVal.textContent = rpm.toLocaleString();

    rpmChart.update(rpmHistory);
    tempChart.update(tempHistory);

    if (simStatus) {
      simStatus.textContent = `Running — ${mm}m ${ss}s`;
      simStatus.classList.add('running');
      simStatus.classList.remove('stopped');
    }
  }

  const startSim = document.getElementById('feature-start-sim');
  const stopSim = document.getElementById('feature-stop-sim');
  const clearSim = document.getElementById('feature-clear-sim');

  if (startSim) {
    startSim.addEventListener('click', () => {
      if (simInterval) return;
      simInterval = setInterval(updateSimulation, 1000);
      startSim.disabled = true;
      stopSim.disabled = false;
      if (simStatus) {
        simStatus.textContent = 'Simulation started';
        simStatus.classList.add('running');
        simStatus.classList.remove('stopped');
      }
    });
  }

  if (stopSim) {
    stopSim.addEventListener('click', () => {
      clearInterval(simInterval);
      simInterval = null;
      startSim.disabled = false;
      stopSim.disabled = true;
      if (simStatus) {
        simStatus.textContent = 'Simulation stopped';
        simStatus.classList.remove('running');
        simStatus.classList.add('stopped');
      }
    });
  }

  if (clearSim) {
    clearSim.addEventListener('click', () => {
      rpmHistory = [];
      tempHistory = [];
      startTime = null;
      elapsed = 0;
      rpmChart.clear();
      tempChart.clear();
      if (rpmVal) rpmVal.textContent = '0';
      if (simStatus) {
        simStatus.textContent = 'Simulation cleared';
        simStatus.classList.remove('running');
        simStatus.classList.add('stopped');
      }
    });
  }

  // Customization & widget management
  const defaultWidgets = {
    metrics: true,
    rpmChart: true,
    tempChart: true,
    statusCards: true
  };

  function loadConfig() {
    try {
      const saved = localStorage.getItem(SETTINGS_KEY);
      return saved ? JSON.parse(saved) : defaultWidgets;
    } catch {
      return defaultWidgets;
    }
  }

  function saveConfig(config) {
    try {
      localStorage.setItem(SETTINGS_KEY, JSON.stringify(config));
    } catch {}
  }

  function applyConfig(config) {
    const metricsEl = document.getElementById('feature-widget-metrics');
    const rpmCardEl = document.getElementById('feature-widget-rpm-chart');
    const tempCardEl = document.getElementById('feature-widget-temp-chart');
    const statusEl = document.getElementById('feature-widget-status-cards');

    if (metricsEl) metricsEl.style.display = config.metrics ? 'grid' : 'none';
    if (rpmCardEl) rpmCardEl.style.display = config.rpmChart ? 'flex' : 'none';
    if (tempCardEl) tempCardEl.style.display = config.tempChart ? 'flex' : 'none';
    if (statusEl) statusEl.style.display = config.statusCards ? 'grid' : 'none';
  }

  let currentConfig = loadConfig();
  applyConfig(currentConfig);

  // Modal setup
  let modal = document.getElementById('feature-customizer-modal');
  if (!modal) {
    modal = document.createElement('div');
    modal.id = 'feature-customizer-modal';
    modal.className = 'customizer-modal';
    modal.innerHTML = `
      <div class="customizer-content">
        <div class="card-header">
          <div class="card-title">Customize Dashboard Widgets</div>
          <button class="btn btn-outline btn-sm" id="feature-modal-close" aria-label="Close modal">×</button>
        </div>
        <p class="text-xs text-muted">Toggle widgets on or off to customize your view.</p>
        <div id="feature-widget-toggles">
          <label class="widget-toggle-item"><input type="checkbox" data-widget="metrics" ${currentConfig.metrics ? 'checked' : ''}> Metric Cards</label>
          <label class="widget-toggle-item"><input type="checkbox" data-widget="rpmChart" ${currentConfig.rpmChart ? 'checked' : ''}> RPM Chart</label>
          <label class="widget-toggle-item"><input type="checkbox" data-widget="tempChart" ${currentConfig.tempChart ? 'checked' : ''}> Temperature Profile</label>
          <label class="widget-toggle-item"><input type="checkbox" data-widget="statusCards" ${currentConfig.statusCards ? 'checked' : ''}> Status Cards</label>
        </div>
        <div style="display:flex; justify-content: flex-end; gap: var(--space-3); margin-top: var(--space-4);">
          <button class="btn btn-outline btn-sm" id="feature-modal-reset">Reset Defaults</button>
          <button class="btn btn-primary btn-sm" id="feature-modal-save">Save & Close</button>
        </div>
      </div>
    `;
    document.body.appendChild(modal);

    modal.querySelector('#feature-modal-close').addEventListener('click', () => modal.classList.remove('open'));
    modal.addEventListener('click', (e) => { if (e.target === modal) modal.classList.remove('open'); });

    modal.querySelector('#feature-modal-reset').addEventListener('click', () => {
      currentConfig = { ...defaultWidgets };
      modal.querySelectorAll('input[type="checkbox"]').forEach(cb => {
        cb.checked = currentConfig[cb.dataset.widget];
      });
      applyConfig(currentConfig);
      saveConfig(currentConfig);
    });

    modal.querySelector('#feature-modal-save').addEventListener('click', () => {
      modal.querySelectorAll('input[type="checkbox"]').forEach(cb => {
        currentConfig[cb.dataset.widget] = cb.checked;
      });
      applyConfig(currentConfig);
      saveConfig(currentConfig);
      modal.classList.remove('open');
    });
  }

  const customizeBtn = document.getElementById('feature-customize-btn');
  if (customizeBtn) {
    customizeBtn.addEventListener('click', () => {
      modal.classList.add('open');
    });
  }

  const live = document.getElementById('aria-live');
  if (live) {
    live.textContent = '';
    setTimeout(() => { live.textContent = 'Customizable features page loaded.'; }, 100);
  }
}

window.MotoLaunchFeatures = { init };
