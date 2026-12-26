/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   toast.js — Non-blocking toast notifications
   ========================================================================== */

let toastEl = null;
let hideTimer = null;

function ensureToast() {
  if (toastEl) return toastEl;
  toastEl = document.createElement('div');
  toastEl.id = 'moto-toast';
  toastEl.className = 'toast';
  toastEl.setAttribute('aria-live', 'polite');
  toastEl.setAttribute('aria-atomic', 'true');
  document.body.appendChild(toastEl);
  return toastEl;
}

window.MotoLaunchToast = {
  show(message, duration = 2500) {
    const el = ensureToast();
    el.textContent = message;
    el.classList.add('show');
    if (hideTimer) clearTimeout(hideTimer);
    hideTimer = setTimeout(() => {
      el.classList.remove('show');
    }, duration);
  },
  hide() {
    if (hideTimer) clearTimeout(hideTimer);
    if (toastEl) toastEl.classList.remove('show');
  },
};
