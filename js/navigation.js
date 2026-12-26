/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   navigation.js — Page switching, keyboard nav, mobile menu
   ========================================================================== */

const PAGES = [
  { id: 'overview', label: 'Overview', icon: 'layout' },
  { id: 'monitor', label: 'Monitor', icon: 'gauge' },
  { id: 'logs', label: 'Data Log', icon: 'clipboard-list' },
  { id: 'device', label: 'Device', icon: 'settings' },
  { id: 'settings', label: 'Settings', icon: 'sliders' },
  { id: 'about', label: 'About', icon: 'info' },
  { id: 'features', label: 'Features', icon: 'trending-up' },
];

let currentPageId = 'overview';

const navLinks = [];
const pages = [];
let mobileMenuOpen = false;
let mobileOverlay, mobileSidebar, mobileClose, mobileMenuToggle;
let bottomNavItems = [];

/**
 * Initialise navigation.
 */
function initNavigation() {
  collectElements();
  bindEvents();
  setPage(currentPageId, false);
  updateActiveStates();

  // Sync with settings compact layout
  if (window.MotoLaunchSettings) {
    window.MotoLaunchSettings.subscribe(() => {
      // Layout responds via CSS class on root
    });
  }
}

function collectElements() {
  navLinks.length = 0;
  pages.length = 0;

  document.querySelectorAll('[data-page]').forEach((el) => {
    navLinks.push(el);
  });

  document.querySelectorAll('main > section').forEach((el) => {
    pages.push(el);
  });

  mobileOverlay = document.getElementById('mobile-sidebar-overlay');
  mobileSidebar = document.getElementById('mobile-sidebar');
  mobileClose = document.getElementById('mobile-sidebar-close');
  mobileMenuToggle = document.getElementById('mobile-menu-toggle');

  bottomNavItems = Array.from(document.querySelectorAll('.bottom-nav .nav-item'));
}

function bindEvents() {
  // Desktop nav buttons
  navLinks.forEach((link) => {
    link.addEventListener('click', () => {
      const pageId = link.dataset.page;
      if (pageId) setPage(pageId);
    });
    link.addEventListener('keydown', (e) => {
      if (e.key === 'Enter' || e.key === ' ') {
        e.preventDefault();
        const pageId = link.dataset.page;
        if (pageId) setPage(pageId);
      }
    });
  });

  // Mobile menu toggle
  if (mobileMenuToggle) {
    mobileMenuToggle.addEventListener('click', toggleMobileMenu);
    mobileMenuToggle.addEventListener('keydown', (e) => {
      if (e.key === 'Enter' || e.key === ' ') {
        e.preventDefault();
        toggleMobileMenu();
      }
    });
  }

  // Mobile close
  if (mobileClose) {
    mobileClose.addEventListener('click', closeMobileMenu);
  }

  // Mobile overlay
  if (mobileOverlay) {
    mobileOverlay.addEventListener('click', closeMobileMenu);
  }

  // Mobile nav links (inside sidebar + bottom nav)
  const mobileNavLinks = document.querySelectorAll('.mobile-nav .nav-link, .bottom-nav .nav-item');
  mobileNavLinks.forEach((el) => {
    el.addEventListener('click', (e) => {
      e.preventDefault();
      const pageId = el.dataset.page;
      if (pageId) {
        setPage(pageId);
        closeMobileMenu();
      }
    });
  });

  // Keyboard navigation
  document.addEventListener('keydown', (e) => {
    if (e.altKey || e.ctrlKey || e.metaKey) return;

    if (e.key === 'ArrowRight' || e.key === 'ArrowLeft') {
      const idx = PAGES.findIndex((p) => p.id === currentPageId);
      let nextIdx;
      if (e.key === 'ArrowRight') nextIdx = (idx + 1) % PAGES.length;
      else nextIdx = (idx - 1 + PAGES.length) % PAGES.length;
      e.preventDefault();
      setPage(PAGES[nextIdx].id);
    }

    if (e.key === 'Escape') {
      closeMobileMenu();
    }
  });

  // Window resize -> refresh gauges/charts
  let resizeTimer;
  window.addEventListener('resize', () => {
    clearTimeout(resizeTimer);
    resizeTimer = setTimeout(() => {
      if (window.MotoLaunchCharts) window.MotoLaunchCharts.resizeAll();
    }, 150);
  });
}

/**
 * Switch to a page.
 */
function setPage(pageId, pushHistory = true) {
  const page = document.getElementById(pageId);
  const link = document.querySelector(`[data-page="${pageId}"]`);

  if (!page) {
    console.warn(`[Moto-Launch Pro] Page #${pageId} not found`);
    return;
  }

  // Hide all pages
  pages.forEach((p) => {
    p.hidden = true;
    p.classList.remove('active');
    p.setAttribute('aria-hidden', 'true');
  });

  // Show target
  page.hidden = false;
  page.classList.add('active');
  page.setAttribute('aria-hidden', 'false');
  page.scrollTop = 0;

  currentPageId = pageId;
  updateActiveStates();

  // Page-specific init
  if (pageId === 'overview' && window.MotoLaunchOverview) {
    window.MotoLaunchOverview.refresh();
  }
  if (pageId === 'monitor' && window.MotoLaunchMonitor) {
    window.MotoLaunchMonitor.refresh();
  }
  if (pageId === 'logs' && window.MotoLaunchLogs) {
    window.MotoLaunchLogs.refresh();
  }
  if (pageId === 'device' && window.MotoLaunchDevice) {
    window.MotoLaunchDevice.refresh();
  }
  if (pageId === 'settings' && window.MotoLaunchSettingsPage) {
    window.MotoLaunchSettingsPage.refresh();
  }
  if (pageId === 'features' && window.MotoLaunchFeatures) {
    window.MotoLaunchFeatures.init();
  }

  // Announce to screen readers
  announce(`Page changed to ${labelFor(pageId)}`);

  if (pushHistory) {
    try {
      history.pushState({ page: pageId }, '', `?page=${pageId}`);
    } catch (e) {
      // ignore
    }
  }

  // Initial URL param handling on first load
  if (pushHistory === false) {
    try {
      history.replaceState({ page: pageId }, '', `?page=${pageId}`);
    } catch (e) {
      // ignore
    }
  }
}

function updateActiveStates() {
  navLinks.forEach((link) => {
    const isActive = link.dataset.page === currentPageId;
    link.setAttribute('aria-pressed', String(isActive));
    link.setAttribute('aria-current', isActive ? 'page' : 'false');
  });

  bottomNavItems.forEach((item) => {
    const isActive = item.dataset.page === currentPageId;
    item.setAttribute('aria-pressed', String(isActive));
    item.setAttribute('aria-current', isActive ? 'page' : 'false');
  });
}

function toggleMobileMenu() {
  mobileMenuOpen = !mobileMenuOpen;
  if (mobileSidebar) mobileSidebar.classList.toggle('open', mobileMenuOpen);
  if (mobileOverlay) mobileOverlay.classList.toggle('open', mobileMenuOpen);
  if (mobileMenuToggle) {
    mobileMenuToggle.setAttribute('aria-expanded', String(mobileMenuOpen));
  }
  document.body.style.overflow = mobileMenuOpen ? 'hidden' : '';
}

function closeMobileMenu() {
  if (!mobileMenuOpen) return;
  mobileMenuOpen = false;
  if (mobileSidebar) mobileSidebar.classList.remove('open');
  if (mobileOverlay) mobileOverlay.classList.remove('open');
  if (mobileMenuToggle) {
    mobileMenuToggle.setAttribute('aria-expanded', 'false');
  }
  document.body.style.overflow = '';
}

function labelFor(pageId) {
  const found = PAGES.find((p) => p.id === pageId);
  return found ? found.label : pageId;
}

function announce(message) {
  const live = document.getElementById('aria-live');
  if (live) {
    live.textContent = '';
    setTimeout(() => {
      live.textContent = message;
    }, 50);
  }
}

/**
 * Get current page id.
 */
function getCurrentPage() {
  return currentPageId;
}

// Public API
window.MotoLaunchNavigation = {
  init: initNavigation,
  setPage,
  getCurrentPage,
  PAGES,
};

// Handle browser back/forward
window.addEventListener('popstate', () => {
  const params = new URLSearchParams(window.location.search);
  const page = params.get('page') || 'overview';
  setPage(page, false);
});
