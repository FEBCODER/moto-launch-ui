/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   device.js — Device page controller
   ========================================================================== */

window.MotoLaunchDevice = {
  refreshTimer: null,

  init() {
    this.bindControls();
    this.refresh();
    this.startRefreshTimer();
  },

  refresh() {
    this.renderDeviceInfo();
    this.renderBrowserInfo();
    this.renderLastRefresh();
  },

  startRefreshTimer() {
    if (this.refreshTimer) clearInterval(this.refreshTimer);
    this.refreshTimer = setInterval(() => {
      this.renderLastRefresh();
    }, 1000);
  },

  stopRefreshTimer() {
    if (this.refreshTimer) {
      clearInterval(this.refreshTimer);
      this.refreshTimer = null;
    }
  },

  renderDeviceInfo() {
    const container = document.getElementById('device-info');
    if (!container) return;

    const firmware = '--';
    const ip = '--';

    const rows = [
      { label: 'Device name', value: 'Moto-Launch Pro', type: 'text' },
      { label: 'Set', value: 'Set 1', type: 'text' },
      { label: 'Device type', value: 'ESP32', type: 'text' },
      { label: 'Connection status', value: 'OFFLINE', type: 'offline' },
      { label: 'Firmware version', value: firmware, type: 'neutral' },
      { label: 'IP address', value: ip, type: 'neutral' },
      { label: 'Wi-Fi status', value: 'DISCONNECTED', type: 'offline' },
      { label: 'Hardware data', value: 'UNAVAILABLE', type: 'neutral' },
    ];

    container.innerHTML = rows.map((r) => `
      <div class="device-detail">
        <div class="detail-label">${this.escapeHtml(r.label)}</div>
        <div class="detail-value ${r.type === 'offline' ? 'unavailable' : ''}" data-device-${r.label.toLowerCase().replace(/\s+/g, '-')}>
          ${this.escapeHtml(r.value)}
        </div>
      </div>
    `).join('');
  },

  renderBrowserInfo() {
    const container = document.getElementById('device-browser');
    if (!container) return;
    const ua = navigator.userAgent;
    const platform = navigator.platform || 'Unknown';
    const language = navigator.language || 'Unknown';
    const online = navigator.onLine ? 'ONLINE' : 'OFFLINE';
    container.innerHTML = `
      <div class="device-detail">
        <div class="detail-label">Browser / platform</div>
        <div class="detail-value">${this.escapeHtml(platform)}</div>
      </div>
      <div class="device-detail">
        <div class="detail-label">Language</div>
        <div class="detail-value">${this.escapeHtml(language)}</div>
      </div>
      <div class="device-detail">
        <div class="detail-label">Network status</div>
        <div class="detail-value ${online === 'OFFLINE' ? 'unavailable' : ''}">${online}</div>
      </div>
    `;
  },

  renderLastRefresh() {
    const el = document.getElementById('device-last-refresh');
    if (el) {
      el.textContent = new Date().toLocaleTimeString();
    }
  },

  bindControls() {
    const refreshBtn = document.getElementById('device-refresh');
    if (refreshBtn) {
      refreshBtn.addEventListener('click', () => {
        this.refresh();
        window.MotoLaunchToast
          ? window.MotoLaunchToast.show('UI refreshed')
          : alert('UI refreshed');
      });
    }
  },

  escapeHtml(text) {
    const div = document.createElement('div');
    div.textContent = text;
    return div.innerHTML;
  },
};
