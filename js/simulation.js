/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   simulation.js — Clearly simulated RPM data only. No hardware access.
   ========================================================================== */

const MAX_RPM = 14000;
const IDLE_RPM = 850;
const SIM_UPDATE_INTERVAL = 100; // ms

let state = {
  running: false,
  rpm: 0,
  targetRpm: IDLE_RPM,
  sessionStart: null,
  sessionDuration: 0,
  history: [], // array of { t, rpm }
  maxRpm: 0,
  minRpm: Infinity,
  totalRpm: 0,
  sampleCount: 0,
  timerId: null,
  simSpeed: 'normal',
  listeners: [],
};

const SPEED_MULTIPLIER = {
  slow: 0.5,
  normal: 1.0,
  fast: 2.0,
};

/**
 * Subscribe to simulation state changes.
 */
function subscribe(fn) {
  if (typeof fn === 'function') {
    state.listeners.push(fn);
  }
  return function unsubscribe() {
    state.listeners = state.listeners.filter((l) => l !== fn);
  };
}

function notify() {
  const snapshot = getSnapshot();
  state.listeners.forEach((fn) => {
    try {
      fn(snapshot);
    } catch (error) {
      console.warn('[Moto-Launch Pro] Simulation listener error:', error);
    }
  });
}

/**
 * Get a read-only snapshot of current simulation state.
 */
function getSnapshot() {
  return {
    running: state.running,
    rpm: Math.round(state.rpm),
    targetRpm: Math.round(state.targetRpm),
    maxRpm: Math.round(state.maxRpm),
    minRpm: state.minRpm === Infinity ? 0 : Math.round(state.minRpm),
    averageRpm: state.sampleCount
      ? Math.round(state.totalRpm / state.sampleCount)
      : 0,
    sessionDuration: state.sessionDuration,
    sampleCount: state.sampleCount,
    history: [...state.history],
    updatedAt: Date.now(),
  };
}

/**
 * Start the simulation.
 */
function start(simSpeed = 'normal') {
  if (state.running) return;

  state.running = true;
  state.simSpeed = simSpeed;
  state.sessionStart = Date.now();
  state.timerId = setInterval(tick, SIM_UPDATE_INTERVAL);
  notify();
}

/**
 * Stop the simulation.
 */
function stop() {
  if (!state.running) return;

  state.running = false;
  if (state.timerId) {
    clearInterval(state.timerId);
    state.timerId = null;
  }
  state.rpm = 0;
  state.targetRpm = IDLE_RPM;
  state.sessionDuration = 0;
  state.sessionStart = null;
  state.history = [];
  state.maxRpm = 0;
  state.minRpm = Infinity;
  state.totalRpm = 0;
  state.sampleCount = 0;
  notify();
}

/**
 * Pause simulation (keeps history).
 */
function pause() {
  if (!state.running) return;
  state.running = false;
  if (state.timerId) {
    clearInterval(state.timerId);
    state.timerId = null;
  }
  notify();
}

/**
 * Resume simulation.
 */
function resume() {
  if (state.running) return;
  state.running = true;
  state.sessionStart = Date.now() - state.sessionDuration;
  state.timerId = setInterval(tick, SIM_UPDATE_INTERVAL);
  notify();
}

/**
 * Clear all sample history (keeps simulation running if active).
 */
function clearHistory() {
  const wasRunning = state.running;
  if (wasRunning) {
    pause();
  }
  state.history = [];
  state.maxRpm = 0;
  state.minRpm = Infinity;
  state.totalRpm = 0;
  state.sampleCount = 0;
  state.sessionDuration = 0;
  state.sessionStart = Date.now();
  if (wasRunning) {
    resume();
  } else {
    notify();
  }
}

/**
 * Set simulation speed multiplier.
 */
function setSimSpeed(speed) {
  if (!['slow', 'normal', 'fast'].includes(speed)) {
    speed = 'normal';
  }
  state.simSpeed = speed;
}

/**
 * Main simulation tick — random-walk RPM with idle baseline and occasional revs.
 */
function tick() {
  const now = Date.now();
  if (state.sessionStart) {
    state.sessionDuration = now - state.sessionStart;
  }

  const mult = SPEED_MULTIPLIER[state.simSpeed] || 1;

  // Random walk toward a drifting target
  if (Math.random() < 0.02 * mult) {
    // Occasionally pick a new rev target
    state.targetRpm =
      IDLE_RPM + Math.random() * (MAX_RPM - IDLE_RPM) * 0.85;
  }

  const diff = state.targetRpm - state.rpm;
  const step = diff * 0.12 * mult + (Math.random() - 0.5) * 400 * mult;
  state.rpm += step;

  // Clamp
  if (state.rpm < 0) state.rpm = 0;
  if (state.rpm > MAX_RPM) state.rpm = MAX_RPM;

  // Occasionally blip back to idle
  if (state.rpm < IDLE_RPM * 1.1 && Math.random() < 0.01 * mult) {
    state.rpm = IDLE_RPM + Math.random() * 200;
  }

  // Record history (cap at ~300 points)
  state.history.push({ t: now, rpm: Math.round(state.rpm) });
  if (state.history.length > 300) {
    state.history.shift();
  }

  // Stats
  const current = Math.round(state.rpm);
  if (current > state.maxRpm) state.maxRpm = current;
  if (current < state.minRpm) state.minRpm = current;
  state.totalRpm += current;
  state.sampleCount += 1;

  notify();
}

/**
 * Export history as CSV text.
 */
function exportCsv() {
  const rows = ['timestamp,elapsed_ms,rpm'];
  const base = state.history.length ? state.history[0].t : 0;
  for (const point of state.history) {
    rows.push(`${point.t},${point.t - base},${point.rpm}`);
  }
  return rows.join('\n');
}

/**
 * Export history as a downloadable CSV file.
 */
function exportCsvFile(filename = 'moto-launch-sample-session.csv') {
  const csv = exportCsv();
  const blob = new Blob([csv], { type: 'text/csv;charset=utf-8;' });
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url;
  a.download = filename;
  document.body.appendChild(a);
  a.click();
  document.body.removeChild(a);
  URL.revokeObjectURL(url);
}

// Public API
window.MotoLaunchSimulation = {
  MAX_RPM,
  IDLE_RPM,
  subscribe,
  getSnapshot,
  start,
  stop,
  pause,
  resume,
  clearHistory,
  setSimSpeed,
  exportCsv,
  exportCsvFile,
};
