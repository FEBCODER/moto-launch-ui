/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   settings.js — Website preferences via LocalStorage
   ========================================================================== */

const STORAGE_KEY = 'motoLaunchPro.settings.v1';

const DEFAULTS = {
  accentColor: 'primary', // primary | secondary | success | warning
  gaugeSpeed: 'normal',   // slow | normal | fast
  compactLayout: false,
  reducedMotion: false,
  simSpeed: 'normal',     // slow | normal | fast
  showDecorative: true,
};

const VALID_ACCENT_COLORS = ['primary', 'secondary', 'success', 'warning'];
const VALID_GAUGE_SPEEDS = ['slow', 'normal', 'fast'];
const VALID_SIM_SPEEDS = ['slow', 'normal', 'fast'];

let settings = { ...DEFAULTS };
let listeners = [];

/**
 * Validate a stored settings object, falling back to defaults for invalid keys.
 */
function normalize(value) {
  if (!value || typeof value !== 'object') {
    return { ...DEFAULTS };
  }
  const normalized = { ...DEFAULTS };

  if (!VALID_ACCENT_COLORS.includes(value.accentColor)) {
    normalized.accentColor = DEFAULTS.accentColor;
  } else {
    normalized.accentColor = value.accentColor;
  }

  if (!VALID_GAUGE_SPEEDS.includes(value.gaugeSpeed)) {
    normalized.gaugeSpeed = DEFAULTS.gaugeSpeed;
  } else {
    normalized.gaugeSpeed = value.gaugeSpeed;
  }

  normalized.compactLayout = !!value.compactLayout;
  normalized.reducedMotion = !!value.reducedMotion;

  if (!VALID_SIM_SPEEDS.includes(value.simSpeed)) {
    normalized.simSpeed = DEFAULTS.simSpeed;
  } else {
    normalized.simSpeed = value.simSpeed;
  }

  normalized.showDecorative = !!value.showDecorative;

  return normalized;
}

/**
 * Load settings from LocalStorage.
 */
function load() {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (raw) {
      const parsed = JSON.parse(raw);
      settings = normalize(parsed);
    } else {
      settings = { ...DEFAULTS };
    }
  } catch (error) {
    console.warn('[Moto-Launch Pro] Failed to load settings:', error);
    settings = { ...DEFAULTS };
  }
  return settings;
}

/**
 * Save settings to LocalStorage and notify listeners.
 */
function save(next) {
  try {
    const merged = { ...settings, ...next };
    const normalized = normalize(merged);
    settings = normalized;
    localStorage.setItem(STORAGE_KEY, JSON.stringify(settings));
    applyTheme(settings);
    notify();
    return settings;
  } catch (error) {
    console.warn('[Moto-Launch Pro] Failed to save settings:', error);
    return settings;
  }
}

/**
 * Get current settings (read-only copy).
 */
function get() {
  return { ...settings };
}

/**
 * Get a single setting.
 */
function getOne(key) {
  return settings[key];
}

/**
 * Set a single setting.
 */
function set(key, value) {
  return save({ [key]: value });
}

/**
 * Reset all settings to defaults.
 */
function reset() {
  settings = { ...DEFAULTS };
  try {
    localStorage.setItem(STORAGE_KEY, JSON.stringify(settings));
  } catch (error) {
    console.warn('[Moto-Launch Pro] Failed to reset settings:', error);
  }
  applyTheme(settings);
  notify();
  return settings;
}

/**
 * Register a change listener.
 */
function subscribe(fn) {
  if (typeof fn === 'function') {
    listeners.push(fn);
  }
  return function unsubscribe() {
    listeners = listeners.filter((l) => l !== fn);
  };
}

function notify() {
  listeners.forEach((fn) => {
    try {
      fn(settings);
    } catch (error) {
      console.warn('[Moto-Launch Pro] Settings listener error:', error);
    }
  });
}

/**
 * Apply accent color and reduced motion to document root.
 */
function applyTheme(current) {
  const root = document.documentElement;

  // Accent colour mapping
  const accentMap = {
    primary: '#FF2638',
    secondary: '#268BFF',
    success: '#00E676',
    warning: '#FFB800',
  };
  const accent = accentMap[current.accentColor] || accentMap.primary;

  root.style.setProperty('--accent-runtime', accent);

  // Gauge transition based on speed
  const speedMap = {
    slow: '1200ms',
    normal: '800ms',
    fast: '500ms',
  };
  const gaugeTransition = speedMap[current.gaugeSpeed] || speedMap.normal;
  root.style.setProperty('--gauge-transition', gaugeTransition);

  // Reduced motion
  if (current.reducedMotion) {
    root.style.setProperty('--reduced-motion', 'reduce');
  } else {
    root.style.removeProperty('--reduced-motion');
  }

  // Compact layout
  if (current.compactLayout) {
    root.classList.add('compact');
  } else {
    root.classList.remove('compact');
  }

  // Decorative graphics
  if (current.showDecorative) {
    root.classList.remove('decorations-off');
  } else {
    root.classList.add('decorations-off');
  }
}

// Initialise on load
if (typeof document !== 'undefined') {
  load();
  applyTheme(settings);
}

window.MotoLaunchSettings = {
  load,
  save,
  get,
  getOne,
  set,
  reset,
  subscribe,
};
