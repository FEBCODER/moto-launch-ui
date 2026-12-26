/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   logs.js — Data Log page controller (LocalStorage session history)
   ========================================================================== */

const STORAGE_KEY = 'motoLaunchPro.sessions.v1';

window.MotoLaunchLogs = {
  sessions: [],

  init() {
    this.loadSessions();
    this.bindControls();
    this.refresh();
  },

  refresh() {
    this.renderTable();
  },

  loadSessions() {
    try {
      const raw = localStorage.getItem(STORAGE_KEY);
      this.sessions = raw ? JSON.parse(raw) : [];
      // Validate shape
      if (!Array.isArray(this.sessions)) this.sessions = [];
      this.sessions = this.sessions.filter((s) => s && s.id && s.date);
    } catch (error) {
      console.warn('[Moto-Launch Pro] Failed to load sessions:', error);
      this.sessions = [];
    }
  },

  saveSessions() {
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify(this.sessions));
    } catch (error) {
      console.warn('[Moto-Launch Pro] Failed to save sessions:', error);
    }
  },

  renderTable() {
    const container = document.getElementById('logs-table-container');
    const empty = document.getElementById('logs-empty');
    if (!container) return;

    if (!this.sessions || this.sessions.length === 0) {
      container.innerHTML = '';
      if (empty) empty.hidden = false;
      return;
    }

    if (empty) empty.hidden = true;

    const rows = this.sessions
      .slice()
      .sort((a, b) => new Date(b.date) - new Date(a.date))
      .map((s) => {
        const date = new Date(s.date);
        const dateStr = date.toLocaleDateString(undefined, {
          year: 'numeric',
          month: 'short',
          day: 'numeric',
        });
        const timeStr = date.toLocaleTimeString(undefined, {
          hour: '2-digit',
          minute: '2-digit',
        });
        const duration = this.formatDuration(s.duration || 0);
        return `
          <tr>
            <td><code>${this.escapeHtml(s.id)}</code></td>
            <td>${this.escapeHtml(dateStr)}</td>
            <td>${this.escapeHtml(timeStr)}</td>
            <td>${duration}</td>
            <td>${Math.max(0, Math.round(s.maxRpm || 0)).toLocaleString()}</td>
            <td><span class="stat-value unavailable">${this.escapeHtml(s.source || 'SIMULATED')}</span></td>
            <td class="table-actions">
              <button class="btn btn-sm btn-outline" onclick="window.MotoLaunchLogs.viewSession('${this.escapeHtml(s.id)}')" aria-label="View session ${this.escapeHtml(s.id)}">View</button>
              <button class="btn btn-sm btn-outline" onclick="window.MotoLaunchLogs.deleteSession('${this.escapeHtml(s.id)}')" aria-label="Delete session ${this.escapeHtml(s.id)}">Delete</button>
              <button class="btn btn-sm btn-outline" onclick="window.MotoLaunchLogs.exportSession('${this.escapeHtml(s.id)}')" aria-label="Export session ${this.escapeHtml(s.id)}">Export</button>
            </td>
          </tr>
        `;
      })
      .join('');

    container.innerHTML = `
      <div class="table-wrapper">
        <table>
          <thead>
            <tr>
              <th>Session ID</th>
              <th>Date</th>
              <th>Time</th>
              <th>Duration</th>
              <th>Max RPM</th>
              <th>Source</th>
              <th>Actions</th>
            </tr>
          </thead>
          <tbody>${rows}</tbody>
        </table>
      </div>
    `;
  },

  formatDuration(ms) {
    if (!ms || ms < 0) return '--:--:--';
    const totalSeconds = Math.floor(ms / 1000);
    const h = Math.floor(totalSeconds / 3600);
    const m = Math.floor((totalSeconds % 3600) / 60);
    const s = totalSeconds % 60;
    return [h, m, s].map((v) => String(v).padStart(2, '0')).join(':');
  },

  bindControls() {
    const newSessionBtn = document.getElementById('logs-new-session');
    const clearAllBtn = document.getElementById('logs-clear-all');

    if (newSessionBtn) {
      newSessionBtn.addEventListener('click', () => {
        this.createSampleSession();
      });
    }
    if (clearAllBtn) {
      clearAllBtn.addEventListener('click', () => {
        if (confirm('Delete all sample sessions? This cannot be undone.')) {
          this.sessions = [];
          this.saveSessions();
          this.renderTable();
          window.MotoLaunchToast
            ? window.MotoLaunchToast.show('All sessions cleared')
            : alert('All sessions cleared');
        }
      });
    }
  },

  createSampleSession() {
    const snap = window.MotoLaunchSimulation
      ? window.MotoLaunchSimulation.getSnapshot()
      : null;
    const maxRpm = snap ? Math.max(snap.maxRpm, 0) : 0;
    const duration = snap ? snap.sessionDuration : 0;
    const session = {
      id: 'SESSION-' + Date.now().toString(36).toUpperCase(),
      date: new Date().toISOString(),
      duration,
      maxRpm,
      source: 'SIMULATED',
      samples: snap ? (snap.history || []).slice() : [],
    };
    this.sessions.push(session);
    this.saveSessions();
    this.renderTable();
    window.MotoLaunchToast
      ? window.MotoLaunchToast.show('Sample session created')
      : alert('Sample session created');
  },

  viewSession(id) {
    const session = this.sessions.find((s) => s.id === id);
    if (!session) return;
    const details = [
      `Session ID: ${session.id}`,
      `Date: ${new Date(session.date).toLocaleString()}`,
      `Duration: ${this.formatDuration(session.duration)}`,
      `Max RPM: ${Math.max(0, Math.round(session.maxRpm)).toLocaleString()}`,
      `Source: ${session.source}`,
      `Samples: ${session.samples ? session.samples.length : 0}`,
    ].join('\n');
    alert(details);
  },

  deleteSession(id) {
    if (!confirm('Delete this sample session?')) return;
    this.sessions = this.sessions.filter((s) => s.id !== id);
    this.saveSessions();
    this.renderTable();
    window.MotoLaunchToast
      ? window.MotoLaunchToast.show('Session deleted')
      : alert('Session deleted');
  },

  exportSession(id) {
    const session = this.sessions.find((s) => s.id === id);
    if (!session) return;
    const rows = ['timestamp,elapsed_ms,rpm'];
    const base = session.samples && session.samples.length
      ? session.samples[0].t
      : 0;
    (session.samples || []).forEach((p) => {
      rows.push(`${p.t},${p.t - base},${p.rpm}`);
    });
    const csv = rows.join('\n');
    const blob = new Blob([csv], { type: 'text/csv;charset=utf-8;' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = `moto-launch-${session.id}.csv`;
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    URL.revokeObjectURL(url);
    window.MotoLaunchToast
      ? window.MotoLaunchToast.show('CSV exported')
      : alert('CSV exported');
  },

  escapeHtml(text) {
    const div = document.createElement('div');
    div.textContent = text;
    return div.innerHTML;
  },
};
