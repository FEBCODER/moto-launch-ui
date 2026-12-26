/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   overview.js — Overview page controller
   ========================================================================== */

window.MotoLaunchOverview = {
  gauge: null,
  simListener: null,
  chartInstance: null,
  lastRpm: 0,

  init() {
    this.buildStatusCards();
    this.renderGauge();
    this.renderChart();
    this.bindControls();
    this.refresh();
    this.subscribeToSimulation();
  },

  subscribeToSimulation() {
    if (!window.MotoLaunchSimulation) return;
    this.simListener = window.MotoLaunchSimulation.subscribe((snap) => {
      this.updateDigital(snap.rpm, snap.running);
      this.updateStats(snap);
      if (this.gauge) {
        this.gauge.animateTo(snap.rpm, 300);
      }
      this.updateChart(snap.history);
    });
  },

  refresh() {
    // Read-only snapshot; no writes.
    const snap = window.MotoLaunchSimulation
      ? window.MotoLaunchSimulation.getSnapshot()
      : null;
    if (snap) {
      this.updateDigital(snap.rpm, snap.running);
      this.updateStats(snap);
      if (this.gauge) {
        this.gauge.animateTo(snap.rpm, 400);
      }
      this.updateChart(snap.history);
    }
  },

  buildStatusCards() {
    const container = document.getElementById('overview-status-cards');
    if (!container) return;

    const cards = [
      { label: 'DEVICE STATUS', value: 'OFFLINE', type: 'offline', detail: 'No hardware connection' },
      { label: 'WI-FI STATUS', value: 'DISCONNECTED', type: 'offline', detail: 'Not connected to device' },
      { label: 'SESSION DURATION', value: '--:--:--', type: 'neutral', detail: 'Simulation not running' },
      { label: 'DATA SOURCE', value: 'SIMULATED', type: 'neutral', detail: 'No live telemetry' },
      { label: 'FIRMWARE VERSION', value: '--', type: 'neutral', detail: 'Not verified' },
      { label: 'BATTERY VOLTAGE', value: '-- V', type: 'neutral', detail: 'Unavailable' },
      { label: 'TEMPERATURE', value: '-- °C', type: 'neutral', detail: 'Unavailable' },
    ];

    container.innerHTML = cards.map((c) => `
      <div class="card">
        <div class="stat">
          <div class="stat-label">${c.label}</div>
          <div class="stat-value ${c.type === 'offline' ? 'unavailable' : ''}" data-status-${c.label.toLowerCase().replace(/\s+/g, '-')}">${c.value}</div>
          <div class="stat-unit">${c.detail}</div>
        </div>
      </div>
    `).join('');
  },

  updateStats(snap) {
    const durationEl = document.querySelector('[data-status-session-duration]');
    const sourceEl = document.querySelector('[data-status-data-source]');
    if (durationEl && snap) {
      durationEl.textContent = this.formatDuration(snap.sessionDuration);
      durationEl.classList.toggle('unavailable', !snap.running);
    }
    if (sourceEl) {
      sourceEl.textContent = 'SIMULATED';
      sourceEl.classList.add('unavailable');
    }
  },

  formatDuration(ms) {
    if (!ms || ms < 0) return '--:--:--';
    const totalSeconds = Math.floor(ms / 1000);
    const h = Math.floor(totalSeconds / 3600);
    const m = Math.floor((totalSeconds % 3600) / 60);
    const s = totalSeconds % 60;
    return [h, m, s].map((v) => String(v).padStart(2, '0')).join(':');
  },

  renderGauge() {
    const container = document.getElementById('overview-gauge');
    if (!container) return;
    container.innerHTML = '';

    const wrapper = document.createElement('div');
    wrapper.className = 'gauge-wrapper';
    wrapper.innerHTML = `
      <div class="gauge-label">TACHOMETER</div>
      <div id="overview-gauge-svg" class="gauge-svg-container"></div>
      <div class="digital-readout">
        <div class="digital-value" id="overview-digital-rpm">0</div>
        <div class="digital-unit">rpm</div>
      </div>
    `;

    container.appendChild(wrapper);

    // Init SVG gauge
    const svgContainer = document.getElementById('overview-gauge-svg');
    if (window.MotoLaunchGauge) {
      this.gauge = window.MotoLaunchGauge.buildGauge('overview-gauge-svg', { width: 340, height: 340 });
    }
  },

  bindControls() {
    const startBtn = document.getElementById('overview-start-sim');
    const stopBtn = document.getElementById('overview-stop-sim');
    const clearBtn = document.getElementById('overview-clear-sim');

    if (startBtn) {
      startBtn.addEventListener('click', () => {
        const speed = window.MotoLaunchSettings
          ? window.MotoLaunchSettings.getOne('simSpeed')
          : 'normal';
        window.MotoLaunchSimulation.start(speed);
        this.setSimStatus(true);
      });
    }
    if (stopBtn) {
      stopBtn.addEventListener('click', () => {
        window.MotoLaunchSimulation.stop();
        this.setSimStatus(false);
        if (this.gauge) this.gauge.animateTo(0, 600);
        this.updateDigital(0, false);
      });
    }
    if (clearBtn) {
      clearBtn.addEventListener('click', () => {
        window.MotoLaunchSimulation.clearHistory();
        this.renderChart();
        this.showToast('Sample data cleared');
      });
    }
  },

  setSimStatus(running) {
    const status = document.getElementById('overview-sim-status');
    if (status) {
      status.textContent = running ? 'Simulation running' : 'Simulation stopped';
      status.classList.toggle('running', running);
      status.classList.toggle('stopped', !running);
    }
  },

  updateDigital(rpm, running) {
    const el = document.getElementById('overview-digital-rpm');
    if (el) el.textContent = Math.max(0, Math.round(rpm)).toLocaleString();
    this.setSimStatus(running);
  },

  renderChart() {
    const container = document.getElementById('overview-chart');
    if (!container) return;
    container.innerHTML = '';
    if (window.MotoLaunchCharts) {
      this.chartInstance = window.MotoLaunchCharts.renderChart('overview-chart', [], {
        maxRpm: 14000,
        height: 220,
      });
    }
  },

  updateChart(history) {
    if (this.chartInstance) {
      this.chartInstance.update(history || []);
    }
  },

  showToast(message) {
    if (window.MotoLaunchToast) {
      window.MotoLaunchToast.show(message);
    }
  },
};
