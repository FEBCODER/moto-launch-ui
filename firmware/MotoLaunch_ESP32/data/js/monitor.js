/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   monitor.js — Monitor page controller
   ========================================================================== */

window.MotoLaunchMonitor = {
  gauge: null,
  simListener: null,
  chartInstance: null,

  init() {
    this.renderGauge();
    this.renderChart();
    this.bindControls();
    this.refresh();
    this.subscribeToSimulation();
  },

  subscribeToSimulation() {
    if (!window.MotoLaunchSimulation) return;
    this.simListener = window.MotoLaunchSimulation.subscribe((snap) => {
      this.refresh();
    });
  },

  refresh() {
    const snap = window.MotoLaunchSimulation
      ? window.MotoLaunchSimulation.getSnapshot()
      : null;
    if (!snap) return;

    // Digital RPM
    const rpmEl = document.getElementById('monitor-digital-rpm');
    if (rpmEl) rpmEl.textContent = Math.max(0, Math.round(snap.rpm)).toLocaleString();

    // Simulated label
    const simLabel = document.getElementById('monitor-sim-label');
    if (simLabel) {
      simLabel.textContent = snap.running ? 'SIMULATED — ACTIVE' : 'SIMULATED — STOPPED';
      simLabel.classList.toggle('running', snap.running);
    }

    // Gauge
    if (this.gauge) this.gauge.animateTo(snap.rpm, 400);

    // Stats
    this.updateStat('monitor-stat-max', snap.maxRpm);
    this.updateStat('monitor-stat-min', snap.minRpm === Infinity ? 0 : snap.minRpm);
    this.updateStat('monitor-stat-avg', snap.averageRpm);

    // Session timer
    const timerEl = document.getElementById('monitor-session-timer');
    if (timerEl) {
      timerEl.textContent = snap.running ? this.formatDuration(snap.sessionDuration) : '--:--:--';
      timerEl.classList.toggle('unavailable', !snap.running);
    }

    // Data source status
    const sourceEl = document.getElementById('monitor-data-source');
    if (sourceEl) {
      sourceEl.textContent = 'SIMULATED';
      sourceEl.className = 'stat-value unavailable';
    }

    // Chart
    if (this.chartInstance) {
      this.chartInstance.update(snap.history || []);
    }
  },

  updateStat(id, value) {
    const el = document.getElementById(id);
    if (el) el.textContent = Math.max(0, Math.round(value)).toLocaleString();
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
    const container = document.getElementById('monitor-gauge');
    if (!container) return;
    container.innerHTML = `
      <div class="gauge-wrapper">
        <div class="gauge-label">TACHOMETER</div>
        <div id="monitor-gauge-svg" class="gauge-svg-container"></div>
        <div class="digital-readout">
          <div class="digital-value" id="monitor-digital-rpm">0</div>
          <div class="digital-unit">rpm</div>
          <div class="digital-simulated" id="monitor-sim-label">SIMULATED — STOPPED</div>
        </div>
        <div class="simulation-status stopped" id="monitor-sim-status">Simulation stopped</div>
      </div>
    `;
    if (window.MotoLaunchGauge) {
      this.gauge = window.MotoLaunchGauge.buildGauge('monitor-gauge-svg', { width: 340, height: 340 });
    }
  },

  renderChart() {
    const container = document.getElementById('monitor-chart');
    if (!container) return;
    container.innerHTML = '';
    if (window.MotoLaunchCharts) {
      this.chartInstance = window.MotoLaunchCharts.renderChart('monitor-chart', [], {
        maxRpm: 14000,
        height: 200,
      });
    }
  },

  bindControls() {
    const startBtn = document.getElementById('monitor-start-sim');
    const stopBtn = document.getElementById('monitor-stop-sim');

    if (startBtn) {
      startBtn.addEventListener('click', () => {
        const speed = window.MotoLaunchSettings
          ? window.MotoLaunchSettings.getOne('simSpeed')
          : 'normal';
        window.MotoLaunchSimulation.start(speed);
        const status = document.getElementById('monitor-sim-status');
        if (status) {
          status.textContent = 'Simulation running';
          status.classList.replace('stopped', 'running');
        }
      });
    }
    if (stopBtn) {
      stopBtn.addEventListener('click', () => {
        window.MotoLaunchSimulation.stop();
        const status = document.getElementById('monitor-sim-status');
        if (status) {
          status.textContent = 'Simulation stopped';
          status.classList.replace('running', 'stopped');
        }
        if (this.gauge) this.gauge.animateTo(0, 600);
      });
    }
  },
};
