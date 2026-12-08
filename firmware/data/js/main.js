// Punto de entrada de la interfaz: conecta WebSocket, estado y vista.
import { TimerSocket } from './socket.js';
import { RssiChart } from './chart.js';
import { Session } from './session.js';
import * as audio from './audio.js';
import * as speech from './speech.js';

const $ = (id) => document.getElementById(id);
const fmt = (ms, d = 2) => (ms / 1000).toFixed(d);

const session = new Session();
const chart = new RssiChart($('rssiChart'));
let running = false; // ¿hubo pase de salida en esta manga?
let peakSeen = 0;

// ---------------------------------------------------------------------------
// Ajustes locales (piloto, avisos) en localStorage
// ---------------------------------------------------------------------------
const settings = {
  pilot: localStorage.getItem('pilotName') || 'Piloto',
  beeps: localStorage.getItem('cfgBeeps') !== 'false',
  voice: localStorage.getItem('cfgVoice') !== 'false',
  voiceDelta: localStorage.getItem('cfgVoiceDelta') === 'true',
};

function loadSettingsUI() {
  $('inpPilot').value = settings.pilot;
  $('displayPilot').textContent = settings.pilot;
  $('chkBeeps').checked = settings.beeps;
  $('chkVoice').checked = settings.voice;
  $('chkVoiceDelta').checked = settings.voiceDelta;
}

function saveSettings() {
  settings.pilot = $('inpPilot').value.trim() || 'Piloto';
  settings.beeps = $('chkBeeps').checked;
  settings.voice = $('chkVoice').checked;
  settings.voiceDelta = $('chkVoiceDelta').checked;
  $('displayPilot').textContent = settings.pilot;
  localStorage.setItem('pilotName', settings.pilot);
  localStorage.setItem('cfgBeeps', settings.beeps);
  localStorage.setItem('cfgVoice', settings.voice);
  localStorage.setItem('cfgVoiceDelta', settings.voiceDelta);
}

// ---------------------------------------------------------------------------
// Avisos
// ---------------------------------------------------------------------------
function announce(kind, text) {
  if (settings.beeps) audio.beep(kind);
  if (settings.voice && text && audio.isUnlocked()) {
    setTimeout(() => speech.speak(text), kind === 'pb' ? 650 : 350); // tras el pitido
  }
}

async function unlockAudio() {
  const ok = await audio.unlock();
  // La voz también necesita un gesto del usuario en móvil: decir algo ya.
  if (ok) speech.speak('Listo');
  renderAudioButton();
}

function renderAudioButton() {
  const ok = audio.isUnlocked();
  const b = $('btnAudioBanner');
  b.classList.toggle('hidden', ok);
}

// ---------------------------------------------------------------------------
// Render
// ---------------------------------------------------------------------------
function renderStats() {
  const stats = session.heatStats();
  const best = session.absoluteBest();
  $('displayHeat').textContent = `Manga ${session.heat}`;
  $('lapCount').textContent = stats?.n ?? 0;
  $('bestLap').textContent = best ? fmt(best.ms) : '--.--';
  $('bestLapHeat').textContent = best ? `🥇 Manga ${best.heat ?? session.heat}` : '🥇';
  $('avgLap').textContent = stats ? fmt(stats.avg) + 's' : '--.--';
  $('consistency').textContent = stats ? stats.consistency.toFixed(1) + '%' : '--%';
  const totalS = (stats?.total ?? 0) / 1000;
  $('totalTime').textContent = totalS < 60 ? totalS.toFixed(1) + 's' : `${Math.floor(totalS / 60)}m ${Math.floor(totalS % 60)}s`;
  if (!stats) {
    $('lastLap').textContent = '--.--';
    $('deltaLap').textContent = '-';
  }
  renderTable();
}

function renderTable() {
  const ranked = [...new Set(session.laps.map((l) => l.ms))].sort((a, b) => a - b);
  const medals = [['🥇', 'row-gold'], ['🥈', 'row-silver'], ['🥉', 'row-bronze']];
  const tbody = $('lapHistory');
  tbody.replaceChildren(
    ...[...session.laps].reverse().map((l) => {
      const rank = ranked.indexOf(l.ms);
      const [medal, cls] = rank < 3 && session.laps.length > rank ? medals[rank] : ['', ''];
      const tr = document.createElement('tr');
      tr.className = cls;
      tr.innerHTML = `<td>${l.lap}</td><td><span class="medal">${medal}</span>${fmt(l.ms)}</td><td class="peak">${l.peak}</td>`;
      return tr;
    }),
  );
}

function renderRaceState() {
  const el = $('raceState');
  el.textContent = running ? 'Cronometrando ⏱' : 'Esperando salida… (la primera pasada inicia el crono)';
  el.classList.toggle('running', running);
}

function flash(el, cls) {
  el.classList.remove('flash', 'flash-pb');
  void el.offsetWidth; // reinicia la animación CSS
  el.classList.add(cls);
}

// ---------------------------------------------------------------------------
// Mensajes del cronómetro (docs/websocket-protocol.md)
// ---------------------------------------------------------------------------
function onLap(msg) {
  running = true;
  renderRaceState();
  const r = session.addLap(msg);

  $('lastLap').textContent = fmt(msg.ms);
  const delta = $('deltaLap');
  if (r.isFirstEver) {
    delta.innerHTML = '<span class="muted">Vuelta de referencia</span>';
  } else if (r.isPB) {
    delta.innerHTML = `<span class="c-success">▼ ${fmt(r.deltaMs)}s ¡RÉCORD!</span>`;
  } else {
    delta.innerHTML = `<span class="c-danger">▲ +${fmt(r.deltaMs)}s</span>`;
  }
  flash($('boxLast'), r.isPB ? 'flash-pb' : 'flash');

  let text = speech.secondsToSpeech(msg.ms);
  if (r.isPB) text = `Récord. ${text}`;
  else if (settings.voiceDelta && !r.isFirstEver) text += `. Más ${speech.secondsToSpeech(r.deltaMs)}`;
  announce(r.isPB ? 'pb' : 'lap', text);

  renderStats();
}

function onConfig(msg) {
  // Los sliders reflejan SIEMPRE lo que tiene el cronómetro (fuente de verdad).
  // Antes, cada móvil que abría la web enviaba sus valores por defecto y
  // pisaba la calibración del resto.
  const recentlyTouched = performance.now() - lastSliderInput < 600;
  if (!recentlyTouched) {
    $('slEnter').value = msg.enter;
    $('slExit').value = msg.exit;
    $('slMinLap').value = msg.minLap;
    $('slExitDelay').value = msg.exitDelay;
  }
  renderSliderLabels(msg);
  chart.setThresholds(msg.enter, msg.exit);
  if (msg.heat !== session.heat) {
    // El servidor cambió de manga (otro móvil) o se reinició.
    session.setHeat(msg.heat);
    running = false;
    renderRaceState();
    renderStats();
  }
}

function onHeat(msg) {
  if (msg.clear) session.clearAll();
  else session.setHeat(msg.heat);
  running = false;
  renderRaceState();
  renderStats();
}

function onMessage(msg) {
  switch (msg.type) {
    case 'rssi':
      chart.push(msg.v);
      $('rawRssi').textContent = msg.v;
      if (msg.v > peakSeen) { peakSeen = msg.v; $('peakRssi').textContent = peakSeen; }
      break;
    case 'start':
      running = true;
      renderRaceState();
      announce('start', 'Salida');
      break;
    case 'lap': onLap(msg); break;
    case 'config': onConfig(msg); break;
    case 'heat': onHeat(msg); break;
  }
}

const socket = new TimerSocket(`ws://${location.host}/ws`, {
  onMessage,
  onStatus: (ok) => {
    const el = $('connStatus');
    el.className = `conn ${ok ? 'conn-on' : 'conn-off'}`;
    el.title = ok ? 'Conectado' : 'Reconectando…';
  },
});

// ---------------------------------------------------------------------------
// Calibración: sliders → un único mensaje, limitado a ~7 por segundo
// ---------------------------------------------------------------------------
let lastSliderInput = 0;
let sendTimer = null;

function readSliders() {
  return {
    enter: +$('slEnter').value,
    exit: +$('slExit').value,
    minLap: +$('slMinLap').value,
    exitDelay: +$('slExitDelay').value,
  };
}

function renderSliderLabels(c) {
  $('valEnter').textContent = c.enter;
  $('valExit').textContent = c.exit;
  $('valMinLap').textContent = `${c.minLap} ms`;
  $('valExitDelay').textContent = `${c.exitDelay} ms`;
}

function onSliderInput(ev) {
  lastSliderInput = performance.now();
  const c = readSliders();
  // Mantener la histéresis: salida siempre por debajo de entrada.
  if (c.exit >= c.enter) {
    if (ev.target.id === 'slExit') c.enter = c.exit + 10;
    else c.exit = c.enter - 10;
    $('slEnter').value = c.enter;
    $('slExit').value = c.exit;
  }
  renderSliderLabels(c);
  chart.setThresholds(c.enter, c.exit);
  if (!sendTimer) {
    sendTimer = setTimeout(() => {
      sendTimer = null;
      socket.send({ action: 'config', ...readSliders() });
    }, 150);
  }
}

// ---------------------------------------------------------------------------
// Eventos de la interfaz
// ---------------------------------------------------------------------------
document.querySelectorAll('.tab-btn').forEach((btn) =>
  btn.addEventListener('click', () => {
    document.querySelectorAll('.tab-btn, .tab-content').forEach((el) => el.classList.remove('active'));
    btn.classList.add('active');
    $(btn.dataset.tab).classList.add('active');
    if (btn.dataset.tab === 'tab-calib') chart.resize();
  }),
);

['slEnter', 'slExit', 'slMinLap', 'slExitDelay'].forEach((id) => $(id).addEventListener('input', onSliderInput));
['inpPilot', 'chkBeeps', 'chkVoice', 'chkVoiceDelta'].forEach((id) => $(id).addEventListener('input', saveSettings));

$('btnAudioBanner').addEventListener('click', unlockAudio);
$('btnTestAudio').addEventListener('click', async () => {
  await unlockAudio();
  setTimeout(() => announce('pb', 'Récord. 12,3'), 600);
});
$('btnResetPeak').addEventListener('click', () => { peakSeen = 0; $('peakRssi').textContent = 0; });

$('btnNextHeat').addEventListener('click', () => {
  if (!session.laps.length && !running) return;
  socket.send({ action: 'next_heat' });
});

$('btnResetAll').addEventListener('click', () => {
  if (confirm('¿Borrar TODO el historial (incluidas mangas anteriores)?')) {
    if (!socket.send({ action: 'reset_all' })) { session.clearAll(); renderStats(); }
  }
});

$('btnExport').addEventListener('click', () => {
  const pilot = settings.pilot.replace(/[,;"\n]/g, ' ');
  const { csv, count } = session.toCSV(pilot);
  if (!count) { alert('No hay vueltas para exportar.'); return; }
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob([csv], { type: 'text/csv' }));
  a.download = `FPV_Tiempos_${pilot}_${new Date().toISOString().slice(0, 10)}.csv`;
  a.click();
  URL.revokeObjectURL(a.href);
});

// Dibujar sólo cuando la pestaña de calibración está visible (ahorra batería).
function frame() {
  if (!document.hidden && $('tab-calib').classList.contains('active')) chart.draw();
  requestAnimationFrame(frame);
}

loadSettingsUI();
renderStats();
renderRaceState();
renderAudioButton();
requestAnimationFrame(frame);
