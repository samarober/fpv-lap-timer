// "Osciloscopio" de RSSI en <canvas> con escala vertical automática.
// Con escala fija 0–4095, una señal que se mueve entre 900 y 1100 se veía
// casi plana; la autoescala hace visible el pico de cada pasada.

const HISTORY = 120; // ~7 s a 16 Hz

export class RssiChart {
  constructor(canvas) {
    this.canvas = canvas;
    this.ctx = canvas.getContext('2d');
    this.data = [];
    this.enter = 0;
    this.exit = 0;
    this.resize();
    window.addEventListener('resize', () => this.resize());
  }

  resize() {
    const dpr = window.devicePixelRatio || 1;
    const rect = this.canvas.getBoundingClientRect();
    if (!rect.width) return;
    this.canvas.width = rect.width * dpr;
    this.canvas.height = rect.height * dpr;
    this.ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    this.w = rect.width;
    this.h = rect.height;
  }

  push(v) {
    this.data.push(v);
    if (this.data.length > HISTORY) this.data.shift();
  }

  setThresholds(enter, exit) {
    this.enter = enter;
    this.exit = exit;
  }

  draw() {
    if (!this.w) this.resize();
    if (!this.w) return;
    const { ctx, w, h } = this;
    const css = getComputedStyle(document.documentElement);

    const values = [...this.data, this.enter, this.exit];
    let lo = Math.min(...values), hi = Math.max(...values);
    const pad = Math.max(30, (hi - lo) * 0.15);
    lo -= pad; hi += pad;
    const y = (v) => h - ((v - lo) / (hi - lo)) * h;

    ctx.clearRect(0, 0, w, h);

    const hline = (v, color) => {
      ctx.strokeStyle = color;
      ctx.lineWidth = 1;
      ctx.setLineDash([5, 5]);
      ctx.beginPath(); ctx.moveTo(0, y(v)); ctx.lineTo(w, y(v)); ctx.stroke();
      ctx.setLineDash([]);
    };
    hline(this.enter, css.getPropertyValue('--success'));
    hline(this.exit, css.getPropertyValue('--danger'));

    if (this.data.length > 1) {
      ctx.strokeStyle = css.getPropertyValue('--primary');
      ctx.lineWidth = 2.5;
      ctx.lineJoin = 'round';
      ctx.beginPath();
      this.data.forEach((v, i) => {
        const x = (i / (HISTORY - 1)) * w;
        i === 0 ? ctx.moveTo(x, y(v)) : ctx.lineTo(x, y(v));
      });
      ctx.stroke();
    }

    ctx.fillStyle = css.getPropertyValue('--text-muted');
    ctx.font = '10px system-ui';
    ctx.fillText(Math.round(hi), 4, 11);
    ctx.fillText(Math.round(lo), 4, h - 3);
  }
}
