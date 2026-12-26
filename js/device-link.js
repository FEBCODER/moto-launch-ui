/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   device-link.js — Read-only ESP32 diagnostic connection
   --------------------------------------------------------------------------
   Performs GET /status (legacy) and GET /api/status (diagnostic sketch) only.
   Never sends control, tuning, relay, ignition, or launch commands.

   Networking model:
   - GitHub Pages (https://...) and file:// are standalone: no ESP32 fetch.
   - Same-origin ESP32 AP (http://192.168.4.1) auto-detects both endpoints.
   - Local preview (localhost) can attempt a manual probe, which will report
     an accurate CORS / mixed-content error instead of pretending to connect.
   ========================================================================== */

(function () {
  const AP_HOST = '192.168.4.1';
  const POLL_MS = 1200;
  const RETRY_MS = 3500;
  const TIMEOUT_MS = 1500;

  let state = {
    hosting: 'unknown',
    status: 'offline', // offline | connecting | connected-legacy | connected-diagnostic | blocked
    endpoint: null,
    deviceRpm: null,   // Real RPM from legacy /status only
    simulatedRpm: null,
    source: 'UNAVAILABLE',
    data: null,
    lastUpdated: null,
    error: null,
    manualProbe: false,
  };

  let pollTimer = null;
  let inflight = false;
  let listeners = [];

  function detectHosting() {
    const host = location.hostname;
    const proto = location.protocol;
    if (proto === 'file:') return 'file';
    if (host === AP_HOST) return 'esp32-ap';
    if (host.endsWith('.github.io')) return 'github-pages';
    if (host === 'localhost' || host === '127.0.0.1') return 'local-preview';
    return 'other';
  }

  function subscribe(fn) {
    if (typeof fn === 'function') listeners.push(fn);
    return function () {
      listeners = listeners.filter((l) => l !== fn);
    };
  }

  function notify() {
    listeners.forEach((fn) => {
      try {
        fn(getSnapshot());
      } catch (e) {
        console.warn('[Moto-Launch Pro] device-link listener error:', e);
      }
    });
  }

  function getSnapshot() {
    return Object.assign({}, state);
  }

  function set(patch) {
    Object.assign(state, patch);
    render();
    notify();
  }

  function isLegacyStatus(json) {
    return json && typeof json === 'object' &&
      typeof json.rpm === 'number' &&
      'safe' in json && 'launchBtn' in json;
  }

  function isDiagnosticStatus(json) {
    return json && typeof json === 'object' &&
      typeof json.device === 'string' &&
      json.wifi && typeof json.wifi === 'object' &&
      json.simulated && typeof json.simulated === 'object';
  }

  function fetchJson(url) {
    return new Promise((resolve, reject) => {
      const controller = new AbortController();
      const timer = setTimeout(() => controller.abort(), TIMEOUT_MS);
      fetch(url, {
        method: 'GET',
        cache: 'no-store',
        credentials: 'omit',
        signal: controller.signal,
      })
        .then((res) => {
          if (!res.ok) throw new Error('HTTP ' + res.status);
          return res.json();
        })
        .then((json) => {
          clearTimeout(timer);
          resolve(json);
        })
        .catch((err) => {
          clearTimeout(timer);
          reject(err);
        });
    });
  }

  function endpointsForHosting() {
    if (state.hosting === 'esp32-ap') {
      return ['/status', '/api/status']; // same-origin, relative paths
    }
    // Manual probe from localhost/other: cross-origin to the ESP32 AP
    return ['http://' + AP_HOST + '/status', 'http://' + AP_HOST + '/api/status'];
  }

  async function detect() {
    if (inflight) return;
    inflight = true;
    set({ status: 'connecting', error: null });

    const urls = endpointsForHosting();
    let lastError = null;

    for (let i = 0; i < urls.length; i++) {
      const url = urls[i];
      try {
        const json = await fetchJson(url);
        if (isLegacyStatus(json)) {
          inflight = false;
          set({
            status: 'connected-legacy',
            endpoint: url,
            deviceRpm: Math.max(0, Math.round(json.rpm)),
            simulatedRpm: null,
            source: 'DEVICE (/status)',
            data: json,
            lastUpdated: Date.now(),
            error: null,
          });
          startPolling();
          return;
        }
        if (isDiagnosticStatus(json)) {
          inflight = false;
          set({
            status: 'connected-diagnostic',
            endpoint: url,
            deviceRpm: null,
            simulatedRpm: Math.max(0, Math.round(json.simulated.rpm || 0)),
            source: 'SIMULATED (/api/status)',
            data: json,
            lastUpdated: Date.now(),
            error: null,
          });
          startPolling();
          return;
        }
        lastError = new Error('Unrecognized JSON schema');
      } catch (err) {
        lastError = err;
      }
    }

    inflight = false;
    const blocked = state.hosting !== 'esp32-ap';
    set({
      status: blocked ? 'blocked' : 'offline',
      endpoint: null,
      deviceRpm: null,
      simulatedRpm: null,
      source: 'UNAVAILABLE',
      data: null,
      lastUpdated: null,
      error: lastError ? lastError.message : 'No compatible endpoint',
    });
    scheduleRetry();
  }

  function startPolling() {
    stopPolling();
    pollTimer = setTimeout(async function poll() {
      if (!state.endpoint) return;
      try {
        const json = await fetchJson(state.endpoint);
        if (isLegacyStatus(json)) {
          set({
            status: 'connected-legacy',
            deviceRpm: Math.max(0, Math.round(json.rpm)),
            simulatedRpm: null,
            source: 'DEVICE (/status)',
            data: json,
            lastUpdated: Date.now(),
            error: null,
          });
        } else if (isDiagnosticStatus(json)) {
          set({
            status: 'connected-diagnostic',
            deviceRpm: null,
            simulatedRpm: Math.max(0, Math.round(json.simulated.rpm || 0)),
            source: 'SIMULATED (/api/status)',
            data: json,
            lastUpdated: Date.now(),
            error: null,
          });
        } else {
          throw new Error('Unrecognized JSON schema');
        }
        pollTimer = setTimeout(poll, POLL_MS);
      } catch (err) {
        set({
          status: 'offline',
          deviceRpm: null,
          simulatedRpm: null,
          source: 'UNAVAILABLE',
          data: null,
          lastUpdated: null,
          error: err.message,
        });
        scheduleRetry();
      }
    }, POLL_MS);
  }

  function stopPolling() {
    if (pollTimer) {
      clearTimeout(pollTimer);
      pollTimer = null;
    }
  }

  function scheduleRetry() {
    stopPolling();
    // Do not keep probing on GitHub Pages or local file — no ESP32 is reachable.
    if (state.hosting === 'github-pages' || state.hosting === 'file') return;
    pollTimer = setTimeout(() => {
      if (!state.manualProbe && state.hosting !== 'esp32-ap') return;
      detect();
    }, RETRY_MS);
  }

  function setText(id, text) {
    const el = document.getElementById(id);
    if (el) el.textContent = text;
    return el;
  }

  function hostingLabel() {
    switch (state.hosting) {
      case 'esp32-ap': return 'ESP32 AP: QuickShifter_Pro (192.168.4.1)';
      case 'github-pages': return 'GitHub Pages (standalone)';
      case 'local-preview': return 'Local preview server';
      case 'file': return 'Local file (file://)';
      default: return 'Other host';
    }
  }

  function stateLabel() {
    switch (state.status) {
      case 'connected-legacy': return 'CONNECTED — /status (v3 BENCH)';
      case 'connected-diagnostic': return 'CONNECTED — /api/status';
      case 'connecting': return 'CONNECTING…';
      case 'blocked': return 'BLOCKED (CORS / MIXED CONTENT)';
      default: return 'OFFLINE';
    }
  }

  function networkingNote() {
    if (state.hosting === 'github-pages' || state.hosting === 'file') {
      return 'Standalone preview. GitHub Pages cannot reach your ESP32 AP "QuickShifter_Pro" at 192.168.4.1 (browser CORS + mixed-content rules). Connect to that AP and open http://192.168.4.1 to view real /status data in this dashboard.';
    }
    if (state.hosting === 'esp32-ap') {
      return 'Served by your ESP32 AP "QuickShifter_Pro" at 192.168.4.1. Auto-detecting read-only /status (v3 bench firmware) and /api/status (local bridge).';
    }
    return 'Local preview. A cross-origin probe to 192.168.4.1 ("QuickShifter_Pro") will be blocked by browser CORS / mixed-content rules unless the site is served by the ESP32 itself.';
  }

  function render() {
    const connected = state.status === 'connected-legacy' ||
                      state.status === 'connected-diagnostic';

    // Header status pills — accurate connection state
    const pill = document.getElementById('header-device-status');
    if (pill) {
      pill.classList.toggle('online', connected);
      pill.classList.toggle('offline', !connected);
      const label = pill.querySelector('span:last-child');
      if (label) label.textContent = connected ? 'ESP32 ONLINE' : 'OFFLINE';
    }
    const wifi = document.getElementById('header-wifi-status');
    if (wifi) {
      wifi.classList.toggle('online', connected);
      wifi.classList.toggle('disconnected', !connected);
      const label = wifi.querySelector('span:last-child');
      if (label) label.textContent = connected ? 'AP CONNECTED' : 'Wi-Fi DISCONNECTED';
    }

    // Overview status cards (only the fields owned by device-link)
    const cardStatus = document.querySelector('[data-status-device-status]');
    if (cardStatus) {
      cardStatus.textContent = connected ? 'ESP32 ONLINE' : 'OFFLINE';
      cardStatus.classList.toggle('unavailable', !connected);
    }
    const cardWifi = document.querySelector('[data-status-wi-fi-status]');
    if (cardWifi) {
      cardWifi.textContent = connected ? 'AP CONNECTED' : 'DISCONNECTED';
      cardWifi.classList.toggle('unavailable', !connected);
    }

    // Device page: known AP info only when actually connected on the ESP32
    const deviceIp = document.querySelector('[data-device-ip-address]');
    if (deviceIp) {
      deviceIp.textContent = state.hosting === 'esp32-ap' ? location.hostname : '--';
      deviceIp.classList.toggle('unavailable', state.hosting !== 'esp32-ap');
    }
    const deviceFw = document.querySelector('[data-device-firmware-version]');
    if (deviceFw) {
      deviceFw.textContent = connected
        ? (state.status === 'connected-legacy' ? 'v3 bench-test (read-only link)' : '1.0.0-local-bridge')
        : '--';
      deviceFw.classList.toggle('unavailable', !connected);
    }

    // Dedicated read-only device link panels
    setText('device-link-state', stateLabel());
    setText('device-link-hosting', hostingLabel());
    setText('device-link-rpm', state.deviceRpm !== null ? state.deviceRpm.toLocaleString() : '--');
    setText('device-link-source', state.source);
    setText('device-link-endpoint', state.endpoint || '--');
    setText('device-link-updated', state.lastUpdated
      ? new Date(state.lastUpdated).toLocaleTimeString()
      : '--');
    setText('device-link-note', networkingNote());
    setText('device-link-error', state.error || '');
    setText('monitor-device-rpm', state.deviceRpm !== null ? state.deviceRpm.toLocaleString() : '--');
    setText('monitor-device-source', state.source);

    document.querySelectorAll('[data-device-link-state]').forEach((el) => {
      el.textContent = stateLabel();
      el.classList.toggle('unavailable', !connected);
    });
  }

  function bindButtons() {
    document.querySelectorAll('[data-device-probe]').forEach((btn) => {
      btn.addEventListener('click', () => {
        if (state.hosting === 'github-pages' || state.hosting === 'file') {
          setText('device-link-error',
            'No ESP32 reachable from this host. Open the website from the ESP32 AP at http://192.168.4.1.');
          return;
        }
        state.manualProbe = true;
        detect();
      });
    });
  }

  function init() {
    state.hosting = detectHosting();
    bindButtons();
    render();

    if (state.hosting === 'esp32-ap') {
      detect(); // automatic same-origin detection
    }
  }

  window.MotoLaunchDeviceLink = {
    init,
    detect,
    getSnapshot,
    subscribe,
  };
})();
