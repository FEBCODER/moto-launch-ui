/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   gauge.js — SVG tachometer gauge, 0–14,000 RPM
   ========================================================================== */

const MAX_RPM = 14000;
const IDLE_RPM = 850;
const GAUGE_START_ANGLE = -220; // degrees
const GAUGE_END_ANGLE = 40;     // degrees
const GAUGE_SWEEP = GAUGE_END_ANGLE - GAUGE_START_ANGLE; // 260 degrees

let gaugeInstance = null;

/**
 * Convert RPM to angle (degrees).
 */
function rpmToAngle(rpm) {
  const clamped = Math.max(0, Math.min(MAX_RPM, rpm));
  const fraction = clamped / MAX_RPM;
  return GAUGE_START_ANGLE + fraction * GAUGE_SWEEP;
}

/**
 * Convert angle degrees to radians.
 */
function toRadians(deg) {
  return (deg * Math.PI) / 180;
}

/**
 * Point on a circle given center, radius, angle in degrees.
 */
function pointOnCircle(cx, cy, r, angleDeg) {
  const rad = toRadians(angleDeg);
  return {
    x: cx + r * Math.cos(rad),
    y: cy + r * Math.sin(rad),
  };
}

/**
 * Build the SVG gauge markup.
 */
function buildGauge(containerId, options = {}) {
  const container = document.getElementById(containerId);
  if (!container) {
    console.warn(`[Moto-Launch Pro] Gauge container #${containerId} not found`);
    return null;
  }

  const width = options.width || 360;
  const height = options.height || 360;
  const cx = width / 2;
  const cy = height * 0.62;
  const outerR = Math.min(width, height) * 0.44;
  const innerR = outerR * 0.72;
  const needleR = outerR * 0.82;

  // Coloured segment stop angles
  const lowEnd = rpmToAngle(MAX_RPM * 0.60);   // blue -> yellow boundary
  const midEnd = rpmToAngle(MAX_RPM * 0.85);   // yellow -> red boundary

  // Build arc path for a segment
  function arcSegment(startAngle, endAngle, rOuter, rInner) {
    const p1 = pointOnCircle(cx, cy, rOuter, startAngle);
    const p2 = pointOnCircle(cx, cy, rOuter, endAngle);
    const p3 = pointOnCircle(cx, cy, rInner, endAngle);
    const p4 = pointOnCircle(cx, cy, rInner, startAngle);
    const largeArc = endAngle - startAngle > 180 ? 1 : 0;
    return [
      'M', p1.x, p1.y,
      'A', rOuter, rOuter, 0, largeArc, 1, p2.x, p2.y,
      'L', p3.x, p3.y,
      'A', rInner, rInner, 0, largeArc, 0, p4.x, p4.y,
      'Z',
    ].join(' ');
  }

  // Tick marks
  let ticks = '';
  const tickCount = 28; // every 500 RPM
  for (let i = 0; i <= tickCount; i++) {
    const rpm = (MAX_RPM / tickCount) * i;
    const angle = rpmToAngle(rpm);
    const isMajor = i % 4 === 0; // every 2000 RPM
    const tOuter = pointOnCircle(cx, cy, outerR, angle);
    const tInner = pointOnCircle(cx, cy, isMajor ? outerR * 0.85 : outerR * 0.92, angle);
    ticks += `<path d="M${tOuter.x},${tOuter.y} L${tInner.x},${tInner.y}" stroke="var(--border)" stroke-width="${isMajor ? 2 : 1}" fill="none" />`;
    if (isMajor) {
      const labelPos = pointOnCircle(cx, cy, outerR * 0.74, angle);
      const labelRpm = Math.round(rpm / 1000);
      ticks += `<text x="${labelPos.x}" y="${labelPos.y + 4}" text-anchor="middle" font-size="11" font-family="var(--font-mono)" fill="var(--text-muted)" letter-spacing="0.05em">${labelRpm}k</text>`;
    }
  }

  // Numbers at cardinal points
  const labels = [
    { rpm: 0, angle: GAUGE_START_ANGLE },
    { rpm: MAX_RPM / 2, angle: (GAUGE_START_ANGLE + GAUGE_END_ANGLE) / 2 },
    { rpm: MAX_RPM, angle: GAUGE_END_ANGLE },
  ];
  let labelText = '';
  labels.forEach(({ rpm, angle }) => {
    const pos = pointOnCircle(cx, cy, outerR * 0.70, angle);
    const anchor = rpm === MAX_RPM / 2 ? 'middle' : rpm === 0 ? 'start' : 'end';
    const dx = rpm === 0 ? 6 : rpm === MAX_RPM ? -6 : 0;
    labelText += `<text x="${pos.x + dx}" y="${pos.y + 4}" text-anchor="${anchor}" font-size="12" font-family="var(--font-heading)" font-weight="700" fill="var(--text-secondary)" letter-spacing="0.06em">${Math.round(rpm / 1000)}k</text>`;
  });

  const svgMarkup = `
    <svg class="gauge-svg" viewBox="0 0 ${width} ${height}" xmlns="http://www.w3.org/2000/svg" role="img" aria-label="Simulated tachometer, 0 to 14,000 RPM">
      <defs>
        <linearGradient id="gaugeGlow" x1="0%" y1="0%" x2="0%" y2="100%">
          <stop offset="0%" stop-color="var(--primary)" stop-opacity="0.35" />
          <stop offset="100%" stop-color="var(--primary)" stop-opacity="0.05" />
        </linearGradient>
      </defs>

      <!-- Gauge track segments -->
      <path d="${arcSegment(GAUGE_START_ANGLE, lowEnd, outerR, innerR)}" fill="none" stroke="var(--gauge-low)" stroke-width="10" stroke-linecap="round" opacity="0.55" />
      <path d="${arcSegment(lowEnd, midEnd, outerR, innerR)}" fill="none" stroke="var(--gauge-mid)" stroke-width="10" stroke-linecap="round" opacity="0.65" />
      <path d="${arcSegment(midEnd, GAUGE_END_ANGLE, outerR, innerR)}" fill="none" stroke="var(--gauge-high)" stroke-width="10" stroke-linecap="round" opacity="0.85" />

      <!-- Outer track ring -->
      <path d="${arcSegment(GAUGE_START_ANGLE, GAUGE_END_ANGLE, outerR + 1, innerR - 1)}" fill="none" stroke="var(--gauge-track)" stroke-width="4" stroke-linecap="round" />

      <!-- Ticks and labels -->
      ${ticks}
      ${labelText}

      <!-- Centre hub -->
      <circle cx="${cx}" cy="${cy}" r="10" fill="var(--surface)" stroke="var(--border)" stroke-width="2" />
      <circle cx="${cx}" cy="${cy}" r="4" fill="var(--primary)" />

      <!-- Needle -->
      <path class="gauge-needle" d="M${cx},${cy} L${cx},${cy - needleR}" stroke="var(--gauge-needle)" stroke-width="4" stroke-linecap="round" transform="rotate(${rpmToAngle(0)} ${cx} ${cy})" />

      <!-- Needle pivot glow -->
      <circle cx="${cx}" cy="${cy}" r="6" fill="none" stroke="var(--gauge-needle)" stroke-width="1" opacity="0.6" />
    </svg>
  `;

  container.innerHTML = svgMarkup;

  const needleEl = container.querySelector('.gauge-needle');

  const api = {
    /**
     * Update the needle to a given RPM.
     */
    setRpm(rpm) {
      if (!needleEl) return;
      const angle = rpmToAngle(rpm);
      needleEl.setAttribute('transform', `rotate(${angle} ${cx} ${cy})`);
    },

    /**
     * Animate the needle smoothly to a target RPM.
     */
    animateTo(targetRpm, duration) {
      if (!needleEl) return;
      const currentAngle = parseFloat(needleEl.getAttribute('data-current-angle') || rpmToAngle(0));
      const targetAngle = rpmToAngle(targetRpm);
      const start = performance.now();
      let rafId = null;

      function step(now) {
        const elapsed = now - start;
        const t = Math.min(1, elapsed / (duration || 800));
        // ease-out cubic
        const ease = 1 - Math.pow(1 - t, 3);
        const angle = currentAngle + (targetAngle - currentAngle) * ease;
        needleEl.setAttribute('transform', `rotate(${angle} ${cx} ${cy})`);
        needleEl.setAttribute('data-current-angle', angle);
        if (t < 1) {
          rafId = requestAnimationFrame(step);
        }
      }

      rafId = requestAnimationFrame(step);
      api._rafId = rafId;
    },

    destroy() {
      if (api._rafId) {
        cancelAnimationFrame(api._rafId);
      }
      container.innerHTML = '';
      gaugeInstance = null;
    },
  };

  gaugeInstance = api;
  api.setRpm(0);
  return api;
}

/**
 * Create or update a digital readout element.
 */
function updateDigitalReadout(elementId, rpm) {
  const el = document.getElementById(elementId);
  if (!el) return;
  el.textContent = Math.max(0, Math.round(rpm)).toLocaleString();
}

/**
 * Create a simulated status indicator.
 */
function setSimulatedLabel(elementId, running) {
  const el = document.getElementById(elementId);
  if (!el) return;
  el.textContent = running ? 'SIMULATED RPM — ACTIVE' : 'SIMULATED RPM — STOPPED';
  el.classList.toggle('running', running);
}

window.MotoLaunchGauge = {
  MAX_RPM,
  IDLE_RPM,
  buildGauge,
  updateDigitalReadout,
  setSimulatedLabel,
  rpmToAngle,
  destroy: () => {
    if (gaugeInstance) gaugeInstance.destroy();
  },
};
