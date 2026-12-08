// Avisos acústicos con Web Audio API (sin archivos de audio).
// Los navegadores móviles bloquean el audio hasta que el usuario toca la
// pantalla (política de autoplay): unlock() debe llamarse desde un click.

let ctx = null;

export function isUnlocked() {
  return ctx !== null && ctx.state === 'running';
}

export async function unlock() {
  if (!ctx) ctx = new (window.AudioContext || window.webkitAudioContext)();
  if (ctx.state === 'suspended') await ctx.resume();
  return isUnlocked();
}

function tone(freq, start, duration, type = 'sine', volume = 0.8) {
  const osc = ctx.createOscillator();
  const gain = ctx.createGain();
  osc.type = type;
  osc.frequency.setValueAtTime(freq, start);
  gain.gain.setValueAtTime(volume, start);
  gain.gain.exponentialRampToValueAtTime(0.01, start + duration);
  osc.connect(gain).connect(ctx.destination);
  osc.start(start);
  osc.stop(start + duration);
}

// kind: 'start' | 'lap' | 'pb'
export function beep(kind) {
  if (!isUnlocked()) return;
  const t = ctx.currentTime;
  if (kind === 'pb') {
    // Arpegio ascendente Do6–Mi6–Sol6: inconfundible con las gafas puestas
    tone(1046.5, t, 0.15, 'square', 0.5);
    tone(1318.5, t + 0.15, 0.15, 'square', 0.5);
    tone(1568.0, t + 0.30, 0.30, 'square', 0.5);
  } else if (kind === 'start') {
    tone(660, t, 0.12);
    tone(660, t + 0.18, 0.12);
  } else {
    tone(880, t, 0.3);
  }
}
