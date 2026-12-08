// Estado de la sesión: vueltas, mangas y estadísticas.
// Se guarda en localStorage para no perder el historial al recargar la página
// o si el móvil se queda sin batería a mitad de sesión.

const KEY = 'laptimer.session.v1';

export class Session {
  constructor() {
    const saved = JSON.parse(localStorage.getItem(KEY) || 'null');
    this.heat = saved?.heat ?? 1;
    this.laps = saved?.laps ?? [];       // manga actual: {lap, ms, peak}
    this.archive = saved?.archive ?? []; // mangas anteriores: {heat, lap, ms, peak}
  }

  save() {
    localStorage.setItem(KEY, JSON.stringify({ heat: this.heat, laps: this.laps, archive: this.archive }));
  }

  // Mejor vuelta de TODAS las mangas (el "récord absoluto").
  absoluteBest() {
    const all = [...this.archive, ...this.laps];
    return all.length ? all.reduce((a, b) => (b.ms < a.ms ? b : a)) : null;
  }

  // Añade una vuelta y devuelve el contexto necesario para los avisos.
  addLap({ lap, ms, peak }) {
    const prevBest = this.absoluteBest();
    this.laps.push({ lap, ms, peak });
    this.save();
    return {
      isFirstEver: prevBest === null,
      isPB: prevBest !== null && ms < prevBest.ms,
      deltaMs: prevBest ? ms - prevBest.ms : 0,
    };
  }

  heatStats() {
    const n = this.laps.length;
    if (!n) return null;
    const total = this.laps.reduce((s, l) => s + l.ms, 0);
    const avg = total / n;
    const best = Math.min(...this.laps.map((l) => l.ms));
    return { n, total, avg, best, consistency: (best / avg) * 100 };
  }

  // Paso a la manga `heat`. Archiva la manga actual.
  setHeat(heat) {
    this.laps.forEach((l) => this.archive.push({ heat: this.heat, ...l }));
    this.laps = [];
    this.heat = heat;
    this.save();
  }

  clearAll() {
    this.heat = 1;
    this.laps = [];
    this.archive = [];
    this.save();
  }

  toCSV(pilot) {
    const rows = [...this.archive, ...this.laps.map((l) => ({ heat: this.heat, ...l }))];
    const lines = ['Piloto,Manga,Vuelta,Tiempo(s),PicoRSSI'];
    rows.forEach((r) => lines.push(`${pilot},${r.heat},${r.lap},${(r.ms / 1000).toFixed(3)},${r.peak}`));
    return { csv: lines.join('\n') + '\n', count: rows.length };
  }
}
