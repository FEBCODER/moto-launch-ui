/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   app.js — Application entry point
   ========================================================================== */

window.MotoLaunchApp = {
  init() {
    // 1. Load settings/preferences
    if (window.MotoLaunchSettings) {
      window.MotoLaunchSettings.load();
    }

    // 2. Initialise navigation
    if (window.MotoLaunchNavigation) {
      window.MotoLaunchNavigation.init();
    }

    // 3. Handle initial page from URL
    const params = new URLSearchParams(window.location.search);
    const page = params.get('page') || 'overview';
    if (window.MotoLaunchNavigation) {
      window.MotoLaunchNavigation.setPage(page, false);
    }

    // 4. Initialise simulation
    if (window.MotoLaunchSimulation) {
      // Simulation starts stopped by default; user starts it from UI.
    }

    // 5. Initialise read-only ESP32 device link
    if (window.MotoLaunchDeviceLink) {
      window.MotoLaunchDeviceLink.init();
    }

    // 6. Initialise page modules
    initPageModules();

    // 7. Announce ready
    announce('Moto-Launch Pro dashboard loaded. Simulated data only.');
  },
};

function initPageModules() {
  // Overview
  if (window.MotoLaunchOverview) {
    window.MotoLaunchOverview.init();
  }
  // Monitor
  if (window.MotoLaunchMonitor) {
    window.MotoLaunchMonitor.init();
  }
  // Data Log
  if (window.MotoLaunchLogs) {
    window.MotoLaunchLogs.init();
  }
  // Device
  if (window.MotoLaunchDevice) {
    window.MotoLaunchDevice.init();
  }
  // Settings
  if (window.MotoLaunchSettingsPage) {
    window.MotoLaunchSettingsPage.init();
  }
  // Features page
  if (window.MotoLaunchFeatures) {
    window.MotoLaunchFeatures.init();
  }
  // About — static, no init needed
}

function announce(message) {
  const live = document.getElementById('aria-live');
  if (live) {
    live.textContent = '';
    setTimeout(() => {
      live.textContent = message;
    }, 100);
  }
}

// Auto-initialise when DOM is ready
if (document.readyState === 'loading') {
  document.addEventListener('DOMContentLoaded', () => {
    window.MotoLaunchApp.init();
  });
} else {
  window.MotoLaunchApp.init();
}
