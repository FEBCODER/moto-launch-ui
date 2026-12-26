/* ==========================================================================
   MOTO-LAUNCH PRO — SET 1
   charts.js — SVG sample telemetry chart
   ========================================================================== */

let chartInstances = new Map();

/**
 * Render a simple SVG line chart of RPM vs time.
 */
function renderChart(containerId, dataPoints = [], options = {}) {
  const container = document.getElementById(containerId);
  if (!container) {
    console.warn(`[Moto-Launch Pro] Chart container #${containerId} not found`);
    return null;
  }

  const width = container.clientWidth || options.width || 500;
  const height = container.clientHeight || options.height || 220;
  const padding = { top: 24, right: 24, bottom: 32, left: 48 };
  const innerW = width - padding.left - padding.right;
  const innerH = height - padding.top - padding.bottom;

  const maxRpm = options.maxRpm || 14000;
  const showGrid = options.showGrid !== false;

  container.innerHTML = '';

  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  svg.setAttribute('class', 'chart-svg');
  svg.setAttribute('viewBox', `0 0 ${width} ${height}`);
  svg.setAttribute('aria-label', 'Sample RPM telemetry chart');
  svg.style.width = '100%';
  svg.style.height = '100%';
  svg.style.display = 'block';

  // Grid lines
  if (showGrid && dataPoints.length) {
    const gridGroup = document.createElementNS('http://www.w3.org/2000/svg', 'g');
    gridGroup.setAttribute('stroke', 'var(--border)');
    gridGroup.setAttribute('stroke-width', '1');
    gridGroup.setAttribute('opacity', '0.4');

    // Horizontal grid (RPM)
    const rpmTicks = [0, 2500, 5000, 7500, 10000, 12500];
    rpmTicks.forEach((rpm) => {
      const y = padding.top + innerH - (rpm / maxRpm) * innerH;
      const line = document.createElementNS('http://www.w3.org/2000/svg', 'line');
      line.setAttribute('x1', padding.left);
      line.setAttribute('x2', padding.left + innerW);
      line.setAttribute('y1', y);
      line.setAttribute('y2', y);
      gridGroup.appendChild(line);

      const label = document.createElementNS('http://www.w3.org/2000/svg', 'text');
      label.setAttribute('x', padding.left - 8);
      label.setAttribute('y', y + 4);
      label.setAttribute('text-anchor', 'end');
      label.setAttribute('font-size', '10');
      label.setAttribute('font-family', 'var(--font-body)');
      label.setAttribute('fill', 'var(--text-muted)');
      label.textContent = (rpm / 1000).toFixed(0) + 'k';
      gridGroup.appendChild(label);
    });

    svg.appendChild(gridGroup);
  }

  // Draw line
  if (dataPoints.length > 1) {
    const t0 = dataPoints[0].t;
    const t1 = dataPoints[dataPoints.length - 1].t || t0 + 1;
    const span = t1 - t0 || 1;

    const points = dataPoints.map((p) => {
      const x = padding.left + ((p.t - t0) / span) * innerW;
      const y = padding.top + innerH - (p.rpm / maxRpm) * innerH;
      return `${x},${y}`;
    });

    const polyline = document.createElementNS('http://www.w3.org/2000/svg', 'polyline');
    polyline.setAttribute('points', points.join(' '));
    polyline.setAttribute('fill', 'none');
    polyline.setAttribute('stroke', 'var(--primary)');
    polyline.setAttribute('stroke-width', '2.5');
    polyline.setAttribute('stroke-linecap', 'round');
    polyline.setAttribute('stroke-linejoin', 'round');
    svg.appendChild(polyline);

    // Glow under the line
    const glow = polyline.cloneNode();
    glow.setAttribute('stroke', 'var(--primary)');
    glow.setAttribute('stroke-width', '6');
    glow.setAttribute('opacity', '0.15');
    svg.insertBefore(glow, polyline);
  }

  // Axis labels
  const xLabel = document.createElementNS('http://www.w3.org/2000/svg', 'text');
  xLabel.setAttribute('x', padding.left + innerW / 2);
  xLabel.setAttribute('y', height - 6);
  xLabel.setAttribute('text-anchor', 'middle');
  xLabel.setAttribute('font-size', '10');
  xLabel.setAttribute('font-family', 'var(--font-body)');
  xLabel.setAttribute('fill', 'var(--text-muted)');
  xLabel.textContent = 'Time';
  svg.appendChild(xLabel);

  const yLabel = document.createElementNS('http://www.w3.org/2000/svg', 'text');
  yLabel.setAttribute('x', 10);
  yLabel.setAttribute('y', padding.top + innerH / 2);
  yLabel.setAttribute('text-anchor', 'middle');
  yLabel.setAttribute('font-size', '10');
  yLabel.setAttribute('font-family', 'var(--font-body)');
  yLabel.setAttribute('fill', 'var(--text-muted)');
  yLabel.setAttribute('transform', `rotate(-90 10 ${padding.top + innerH / 2})`);
  yLabel.textContent = options.yLabel || 'RPM';
  svg.appendChild(yLabel);

  container.appendChild(svg);

  const instance = {
    update: (newData) => {
      renderChart(containerId, newData, options);
    },
    clear: () => {
      renderChart(containerId, [], options);
    },
    destroy: () => {
      container.innerHTML = '';
      chartInstances.delete(containerId);
    },
  };

  chartInstances.set(containerId, instance);
  return instance;
}

/**
 * Clear a chart to empty state.
 */
function clearChart(containerId) {
  const instance = chartInstances.get(containerId);
  if (instance) {
    instance.clear();
  } else {
    renderChart(containerId, []);
  }
}

/**
 * Resize all charts (call on window resize).
 */
function resizeAll() {
  chartInstances.forEach((instance, id) => {
    const container = document.getElementById(id);
    if (container) {
      // Re-render with current dimensions by clearing and letting callers re-render.
      // The render function reads container clientWidth/Height each call.
    }
  });
}

window.MotoLaunchCharts = {
  renderChart,
  clearChart,
  resizeAll,
  chartInstances,
};
