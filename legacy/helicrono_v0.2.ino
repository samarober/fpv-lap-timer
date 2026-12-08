#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>

// --- CONFIGURACIÓN DE PINES Y PARÁMETROS ---
const int RSSI_PIN = 34;

// Parámetros de Calibración Dinámicos
int entryThreshold = 1500;                 
int exitThreshold = 1350;                  
unsigned long minLapTimeMs = 2500;         
unsigned long exitDelayMs = 200;           

// --- VARIABLES DEL CRONÓMETRO ---
int peakRssi = 0;
unsigned long peakTime = 0;
unsigned long lastPassTime = 0;
unsigned long bestLapTime = 0;
int lapCount = 0;

// Estado de seguimiento
bool isTracking = false;
bool isExiting = false;
unsigned long exitStartTime = 0;

// --- FILTRO DE MEDIA MÓVIL ---
const int NUM_SAMPLES = 32;
int samples[NUM_SAMPLES];
int sampleIndex = 0;
long sampleTotal = 0;

// --- SERVIDOR WEB Y WEBSOCKETS ---
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// --- INTERFAZ WEB EMBEBIDA ---
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Helicrono Pro</title>
  <style>
    :root { 
      --bg: #0f172a; --surface: #1e293b; --surface-hover: #334155;
      --primary: #38bdf8; --success: #10b981; --danger: #ef4444; 
      --gold: #fbbf24; --silver: #cbd5e1; --bronze: #d97706; 
      --text: #f8fafc; --text-muted: #94a3b8;
    }
    
    /* MODO CLARO AUTOMÁTICO (A pleno sol) */
    @media (prefers-color-scheme: light) {
      :root {
        --bg: #f1f5f9; --surface: #ffffff; --surface-hover: #e2e8f0;
        --text: #0f172a; --text-muted: #64748b;
        --primary: #0284c7; --success: #059669; --danger: #dc2626;
      }
      .card { box-shadow: 0 4px 6px -1px rgba(0,0,0,0.1); border: 1px solid #e2e8f0; }
      .stat-box { background: #f8fafc; border-color: #e2e8f0; }
      input[type=text] { background: #f8fafc; border: 1px solid #cbd5e1; }
    }

    * { box-sizing: border-box; }
    body { font-family: ui-sans-serif, system-ui, sans-serif; background: var(--bg); color: var(--text); margin: 0; padding: 10px; transition: background 0.3s, color 0.3s; }
    .max-w-md { max-width: 480px; margin: 0 auto; display: flex; flex-direction: column; gap: 12px; }
    .flex-row { display: flex; justify-content: space-between; align-items: center; }
    .grid-2 { display: grid; grid-template-columns: repeat(2, 1fr); gap: 12px; }
    .grid-3 { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; margin-top: 12px; }
    
    /* Tabs Navegación */
    .tabs { display: flex; background: var(--surface); border-radius: 12px; overflow: hidden; margin-bottom: 8px; box-shadow: 0 4px 6px -1px rgba(0,0,0,0.1); }
    .tab-btn { flex: 1; text-align: center; padding: 12px; font-weight: 600; font-size: 0.9rem; cursor: pointer; color: var(--text-muted); transition: all 0.2s; border-bottom: 3px solid transparent; }
    .tab-btn.active { color: var(--primary); border-bottom-color: var(--primary); background: rgba(128,128,128,0.05); }
    .tab-content { display: none; }
    .tab-content.active { display: flex; flex-direction: column; gap: 12px; }

    .card { background: var(--surface); border-radius: 16px; padding: 16px; transition: background 0.3s; }
    .header-title { text-align: center; font-size: 1.25rem; font-weight: 900; color: var(--primary); letter-spacing: 0.05em; }
    .pilot-name { text-align: center; font-size: 1.5rem; font-weight: 800; color: var(--primary); margin-bottom: 4px; text-transform: uppercase; }
    
    .stat-box { border-radius: 12px; padding: 12px; text-align: center; border: 1px solid rgba(128,128,128,0.1); position: relative; }
    .stat-label { font-size: 0.75rem; text-transform: uppercase; color: var(--text-muted); font-weight: 600; }
    .stat-val { font-size: 2rem; font-weight: 800; margin-top: 4px; font-variant-numeric: tabular-nums; }
    .val-best { color: var(--gold); }
    .val-current { color: var(--primary); }
    
    /* Canvas Gráfica */
    canvas { width: 100%; height: 120px; background: rgba(0,0,0,0.05); border-radius: 8px; margin-top: 8px; border: 1px solid rgba(128,128,128,0.2); }
    
    /* Inputs */
    input[type=range] { width: 100%; margin: 8px 0 16px 0; accent-color: var(--primary); }
    input[type=text] { width: 100%; padding: 10px; border-radius: 8px; border: 1px solid var(--surface-hover); color: var(--text); font-weight: 600; margin-top: 4px; text-align: center; font-size: 1.1rem; }
    
    .toggle-row { display: flex; justify-content: space-between; align-items: center; padding: 12px 0; border-bottom: 1px solid rgba(128,128,128,0.1); }
    .toggle-row label { font-weight: 600; }
    input[type="checkbox"] { width: 20px; height: 20px; accent-color: var(--primary); }

    /* Tabla */
    table { width: 100%; border-collapse: collapse; margin-top: 8px; font-size: 0.95rem; text-align: left; }
    th { color: var(--text-muted); font-weight: 600; padding-bottom: 8px; border-bottom: 1px solid var(--surface-hover); }
    td { padding: 10px 0; border-bottom: 1px solid rgba(128,128,128,0.1); font-variant-numeric: tabular-nums; }
    
    .row-gold td { color: var(--gold) !important; font-weight: 800; }
    .row-silver td { color: var(--silver) !important; font-weight: 700; }
    .row-bronze td { color: var(--bronze) !important; font-weight: 700; }
    
    .btn { padding: 12px; border-radius: 10px; font-weight: 700; border: none; cursor: pointer; text-align: center; color: white; width: 100%; margin-top: 8px; font-size: 0.9rem; }
    .btn-primary { background: var(--primary); color: #000; }
    .btn-danger { background: var(--danger); }
    .btn-audio { background: var(--surface-hover); border: 1px solid rgba(128,128,128,0.2); color: var(--text); }
    .btn-audio.active { background: var(--success); color: #fff; border: none; }

    @keyframes flashGreen { 0% { background-color: var(--success); } 100% { background-color: transparent; } }
    .flash { animation: flashGreen 0.6s ease-out; }
  </style>
</head>
<body>
  <div class="max-w-md">
    <div class="header-title">HELICRONO PRO</div>

    <div class="tabs">
      <div class="tab-btn active" onclick="switchTab('tab-timing', this)">Cronometraje</div>
      <div class="tab-btn" onclick="switchTab('tab-calib', this)">Calibración</div>
      <div class="tab-btn" onclick="switchTab('tab-config', this)">Ajustes</div>
    </div>

    <!-- PESTAÑA: CRONOMETRAJE -->
    <div id="tab-timing" class="tab-content active">
      <div class="card">
        <div id="displayPilot" class="pilot-name">PILOTO</div>
        <div id="displayHeat" style="text-align:center; font-weight:600; color:var(--text-muted); margin-bottom:12px;">Manga 1</div>
        
        <div class="grid-2">
          <div id="boxLast" class="stat-box">
            <div class="stat-label">Última Vuelta</div>
            <div id="lastLap" class="stat-val val-current">--.--</div>
            <div id="deltaLap" style="font-size:0.85rem; font-weight:700; margin-top:4px;">-</div>
          </div>
          <div class="stat-box">
            <div class="stat-label">Mejor Vuelta (Récord)</div>
            <div id="bestLap" class="stat-val val-best">--.--</div>
            <div style="font-size:0.85rem; color:var(--text-muted); margin-top:4px;">🥇 Absoluto</div>
          </div>
        </div>

        <div class="grid-3">
          <div class="stat-box" style="padding: 8px;">
            <div class="stat-label" style="font-size: 0.65rem;">Media</div>
            <div id="avgLap" style="font-size: 1.1rem; font-weight:800; margin-top:4px;">--.--</div>
          </div>
          <div class="stat-box" style="padding: 8px;">
            <div class="stat-label" style="font-size: 0.65rem;">Consist.</div>
            <div id="consistency" style="font-size: 1.1rem; font-weight:800; margin-top:4px;">--%</div>
          </div>
          <div class="stat-box" style="padding: 8px;">
            <div class="stat-label" style="font-size: 0.65rem;">Vuelo Total</div>
            <div id="totalTime" style="font-size: 1.1rem; font-weight:800; margin-top:4px;">0s</div>
          </div>
        </div>
      </div>

      <div class="card">
        <div class="flex-row">
          <span style="color:var(--text-muted); font-weight:600;">Vueltas de esta Manga</span>
          <span id="lapCount" style="font-weight:800; font-size:1.4rem;">0</span>
        </div>
        <table>
          <thead><tr><th>#</th><th>Tiempo (s)</th><th style="text-align:right;">RSSI Máx</th></tr></thead>
          <tbody id="lapHistory"></tbody>
        </table>
        
        <div class="grid-2" style="margin-top:16px;">
          <button class="btn btn-primary" onclick="nextHeat()">Siguiente Manga</button>
          <button class="btn btn-danger" onclick="resetRace()">Borrar Todo</button>
        </div>
        <button class="btn" style="background:#10b981; color:#fff;" onclick="exportCSV()">📥 Exportar Historial a CSV</button>
      </div>
    </div>

    <!-- PESTAÑA: CALIBRACIÓN -->
    <div id="tab-calib" class="tab-content">
      <div class="card">
        <h3 style="margin-top:0; color:var(--primary);">Osciloscopio RSSI</h3>
        <div class="flex-row" style="font-size:0.85rem; margin-bottom:2px; color:var(--text-muted);">
          <span>Señal en vivo</span>
          <span>Raw: <b id="rawRssi" style="color:var(--text); font-size:1.1rem;">0</b></span>
        </div>
        
        <!-- Canvas para dibujar la señal -->
        <canvas id="rssiChart" width="400" height="120"></canvas>
        
        <div class="flex-row" style="font-size:0.75rem; margin-top:4px; justify-content:center; gap:16px;">
          <span style="color:var(--success); font-weight:600;">― Umbral Entrada</span>
          <span style="color:var(--danger); font-weight:600;">― Umbral Salida</span>
        </div>
      </div>

      <div class="card">
        <h3 style="margin-top:0; color:var(--primary);">Sensibilidad</h3>
        
        <div class="flex-row"><span style="font-weight:600;">Umbral ENTRADA</span><span id="valEntry" style="color:var(--success); font-weight:800;">1500</span></div>
        <input type="range" id="slEntry" min="500" max="4000" value="1500" step="10" oninput="updateCalib()">
        
        <div class="flex-row"><span style="font-weight:600;">Umbral SALIDA</span><span id="valExit" style="color:var(--danger); font-weight:800;">1350</span></div>
        <input type="range" id="slExit" min="300" max="3900" value="1350" step="10" oninput="updateCalib()">
        
        <div class="flex-row" style="margin-top:8px;"><span style="font-weight:600;">Tiempo Mín. Vuelta</span><span id="valMinLap" style="color:var(--primary); font-weight:800;">2500 ms</span></div>
        <input type="range" id="slMinLap" min="1000" max="15000" value="2500" step="100" oninput="updateCalib()">

        <div class="flex-row" style="margin-top:8px;"><span style="font-weight:600;">Anti-dobles (Retraso)</span><span id="valDelay" style="color:var(--primary); font-weight:800;">200 ms</span></div>
        <input type="range" id="slDelay" min="0" max="2000" value="200" step="50" oninput="updateCalib()">
      </div>
    </div>

    <!-- PESTAÑA: AJUSTES -->
    <div id="tab-config" class="tab-content">
      <div class="card">
        <button id="btnAudio" class="btn btn-audio" onclick="initAudio()">🔇 Desbloquear Audio del Navegador</button>
        <p style="font-size:0.75rem; color:var(--text-muted); text-align:center; margin-top:4px;">Pulsa este botón al abrir la app para permitir que suenen alertas.</p>
      </div>

      <div class="card">
        <h3 style="margin-top:0; color:var(--primary);">Perfil y Alertas</h3>
        
        <div style="margin-bottom: 16px;">
          <label style="font-weight: 600; font-size:0.9rem; color:var(--text-muted); display:block; margin-bottom:4px;">Nombre del Piloto</label>
          <input type="text" id="inpPilot" placeholder="Ej. Roberto" oninput="saveSettings()">
        </div>

        <div class="toggle-row">
          <label>Pitidos (Beeps)</label>
          <input type="checkbox" id="chkBeeps" onchange="saveSettings()" checked>
        </div>
        <div class="toggle-row" style="border-bottom:none;">
          <label>Voz (Tiempos)</label>
          <input type="checkbox" id="chkVoice" onchange="saveSettings()" checked>
        </div>
      </div>
    </div>
  </div>

<script>
    let ws = new WebSocket(`ws://${location.host}/ws`);
    let synth = window.speechSynthesis;
    let audioCtx;
    let audioUnlocked = false;
    let esVoice = null; // Variable para forzar la voz del móvil
    
    let sessionLaps = [];
    let allHeats = [];
    let currentHeat = 1;
    
    const MIN_RSSI = 300;
    const MAX_RSSI = 4000;
    
    // --- LÓGICA OSCILOSCOPIO ---
    let chartData = new Array(80).fill(MIN_RSSI);
    let canvas = document.getElementById('rssiChart');
    let ctx = canvas.getContext('2d');
    
    function drawChart() {
      ctx.clearRect(0, 0, canvas.width, canvas.height);
      
      let entry = parseInt(document.getElementById('slEntry').value);
      let exit = parseInt(document.getElementById('slExit').value);
      
      let entryY = canvas.height - ((entry - MIN_RSSI) / (MAX_RSSI - MIN_RSSI)) * canvas.height;
      let exitY = canvas.height - ((exit - MIN_RSSI) / (MAX_RSSI - MIN_RSSI)) * canvas.height;
      
      ctx.strokeStyle = '#10b981'; ctx.lineWidth = 1; ctx.setLineDash([5, 5]);
      ctx.beginPath(); ctx.moveTo(0, entryY); ctx.lineTo(canvas.width, entryY); ctx.stroke();
      
      ctx.strokeStyle = '#ef4444'; ctx.beginPath(); ctx.moveTo(0, exitY); ctx.lineTo(canvas.width, exitY); ctx.stroke();
      ctx.setLineDash([]);
      
      ctx.strokeStyle = '#38bdf8';
      ctx.lineWidth = 3;
      ctx.lineJoin = 'round';
      ctx.beginPath();
      
      for(let i=0; i < chartData.length; i++) {
        let x = (i / (chartData.length - 1)) * canvas.width;
        let y = canvas.height - ((chartData[i] - MIN_RSSI) / (MAX_RSSI - MIN_RSSI)) * canvas.height;
        if(i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
      }
      ctx.stroke();
      
      requestAnimationFrame(drawChart);
    }
    requestAnimationFrame(drawChart);

    function switchTab(tabId, btn) {
      document.querySelectorAll('.tab-content').forEach(el => el.classList.remove('active'));
      document.querySelectorAll('.tab-btn').forEach(el => el.classList.remove('active'));
      document.getElementById(tabId).classList.add('active');
      btn.classList.add('active');
    }

    function formatTime(seconds) {
      if (seconds < 60) return seconds.toFixed(1) + 's';
      let m = Math.floor(seconds / 60);
      let s = Math.floor(seconds % 60);
      return `${m}m ${s}s`;
    }

    // --- MEJORA PARA CARGAR VOCES EN MÓVIL ---
    function loadVoices() {
      let voices = synth.getVoices();
      esVoice = voices.find(v => v.lang.includes('es-ES') || v.lang.includes('es_ES')) || voices.find(v => v.lang.includes('es'));
    }
    // Muchos navegadores móviles cargan las voces con retraso
    if (synth.onvoiceschanged !== undefined) {
      synth.onvoiceschanged = loadVoices;
    }

    function initAudio() {
      if (!audioCtx) audioCtx = new (window.AudioContext || window.webkitAudioContext)();
      if (audioCtx.state === 'suspended') audioCtx.resume();
      audioUnlocked = true;
      let btn = document.getElementById('btnAudio');
      btn.classList.add('active');
      btn.innerText = '🔊 Audio Desbloqueado';
      
      loadVoices(); // Forzamos búsqueda de voz nativa
      
      synth.cancel();
      let u = new SpeechSynthesisUtterance("Listo");
      u.lang = 'es-ES';
      if (esVoice) u.voice = esVoice;
      synth.speak(u);
    }

    function saveSettings() {
      let pilot = document.getElementById('inpPilot').value || 'Roberto';
      document.getElementById('displayPilot').innerText = pilot;
      localStorage.setItem('pilotName', pilot);
      localStorage.setItem('cfgBeeps', document.getElementById('chkBeeps').checked);
      localStorage.setItem('cfgVoice', document.getElementById('chkVoice').checked);
    }

    function loadSettings() {
      let p = localStorage.getItem('pilotName') || 'Roberto';
      document.getElementById('inpPilot').value = p;
      document.getElementById('displayPilot').innerText = p;
      
      if(localStorage.getItem('cfgBeeps') !== null) document.getElementById('chkBeeps').checked = localStorage.getItem('cfgBeeps') === 'true';
      if(localStorage.getItem('cfgVoice') !== null) document.getElementById('chkVoice').checked = localStorage.getItem('cfgVoice') === 'true';
    }
    loadSettings();

    function playBeep(isRecord) {
      if (!audioCtx || !audioUnlocked || !document.getElementById('chkBeeps').checked) return;
      const osc = audioCtx.createOscillator();
      const gain = audioCtx.createGain();
      osc.connect(gain);
      gain.connect(audioCtx.destination);
      
      if (isRecord) {
        osc.type = 'square';
        osc.frequency.setValueAtTime(1046.50, audioCtx.currentTime); 
        osc.frequency.setValueAtTime(1318.51, audioCtx.currentTime + 0.15); 
      } else {
        osc.type = 'sine';
        osc.frequency.setValueAtTime(880, audioCtx.currentTime); 
      }
      
      osc.start(audioCtx.currentTime);
      gain.gain.setValueAtTime(1, audioCtx.currentTime);
      gain.gain.exponentialRampToValueAtTime(0.01, audioCtx.currentTime + 0.3);
      osc.stop(audioCtx.currentTime + 0.3);
    }

    function updateCalib() {
      let entry = parseInt(document.getElementById('slEntry').value);
      let exit = parseInt(document.getElementById('slExit').value);
      let minL = parseInt(document.getElementById('slMinLap').value);
      let del = parseInt(document.getElementById('slDelay').value);

      if (exit > entry) { exit = entry - 50; document.getElementById('slExit').value = exit; }

      document.getElementById('valEntry').innerText = entry;
      document.getElementById('valExit').innerText = exit;
      document.getElementById('valMinLap').innerText = minL + " ms";
      document.getElementById('valDelay').innerText = del + " ms";

      // Solo enviar al ESP32 si WebSocket está abierto
      if(ws.readyState === WebSocket.OPEN) {
        ws.send(JSON.stringify({action: 'set_entry', value: entry}));
        ws.send(JSON.stringify({action: 'set_exit', value: exit}));
        ws.send(JSON.stringify({action: 'set_minlap', value: minL}));
        ws.send(JSON.stringify({action: 'set_delay', value: del}));
      }
    }

    ws.onopen = () => { updateCalib(); };

    ws.onmessage = (event) => {
      let data = JSON.parse(event.data);
      
      if (data.type === 'telemetry') {
        document.getElementById('rawRssi').innerText = data.rssi;
        chartData.push(data.rssi);
        chartData.shift(); 
      } 
      else if (data.type === 'lap') {
        let currentLap = data.time;
        
        let oldBest = sessionLaps.length > 0 ? Math.min(...sessionLaps.map(l => l.time)) : currentLap;
        sessionLaps.unshift({ lap: data.lap, time: currentLap, peak: data.peak });
        
        let newBest = Math.min(...sessionLaps.map(l => l.time));
        let totalSecs = sessionLaps.reduce((sum, l) => sum + l.time, 0);
        let avgLap = totalSecs / sessionLaps.length;
        let consistency = (newBest / avgLap) * 100;

        document.getElementById('lapCount').innerText = data.lap;
        document.getElementById('lastLap').innerText = currentLap.toFixed(2);
        document.getElementById('bestLap').innerText = newBest.toFixed(2);
        
        document.getElementById('avgLap').innerText = avgLap.toFixed(2) + "s";
        document.getElementById('consistency').innerText = consistency.toFixed(1) + "%";
        document.getElementById('totalTime').innerText = formatTime(totalSecs);

        let deltaHtml = "";
        if (sessionLaps.length > 1) {
          if (currentLap === newBest) {
            let diff = oldBest - currentLap;
            deltaHtml = `<span style="color:var(--success);">▼ -${Math.abs(diff).toFixed(2)}s (PB)</span>`;
          } else {
            let diff = currentLap - newBest;
            deltaHtml = `<span style="color:var(--danger);">▲ +${Math.abs(diff).toFixed(2)}s</span>`;
          }
        } else {
          deltaHtml = `<span style="color:var(--text-muted);">Vuelta de referencia</span>`;
        }
        document.getElementById('deltaLap').innerHTML = deltaHtml;

        let box = document.getElementById('boxLast');
        box.classList.remove('flash');
        void box.offsetWidth; 
        box.classList.add('flash');

        let isPB = (currentLap === newBest);
        playBeep(isPB);

        // --- SOLUCIÓN PARA LA VOZ EN MÓVILES ---
        if (audioUnlocked && document.getElementById('chkVoice').checked && 'speechSynthesis' in window) {
          setTimeout(() => {
            synth.cancel(); 
            // TRUCO: Cambiar punto por coma para evitar cuelgues en el motor de voz en español
            let textoTiempo = currentLap.toFixed(1).replace('.', ',') + " segundos";
            
            let utter = new SpeechSynthesisUtterance(textoTiempo);
            utter.lang = 'es-ES'; 
            utter.rate = 1.1; 
            if (esVoice) utter.voice = esVoice; // Forzar la voz nativa
            
            synth.speak(utter);
          }, 400); 
        }

        renderTable();
      }
      else if (data.type === 'reset') {
        sessionLaps = [];
        document.getElementById('lapCount').innerText = '0';
        document.getElementById('lastLap').innerText = '--.--';
        document.getElementById('deltaLap').innerHTML = '-';
        document.getElementById('lapHistory').innerHTML = '';
        if(currentHeat === 1) {
            document.getElementById('bestLap').innerText = '--.--';
            document.getElementById('avgLap').innerText = '--.--';
            document.getElementById('consistency').innerText = '--%';
            document.getElementById('totalTime').innerText = '0s';
        }
      }
    };

    function renderTable() {
      let sortedUniqueTimes = [...new Set(sessionLaps.map(l => l.time))].sort((a,b) => a-b);
      let htmlTable = '';
      
      sessionLaps.forEach(l => {
        let medal = '';
        let rowClass = '';
        if (l.time === sortedUniqueTimes[0]) { medal = '🥇'; rowClass = 'row-gold'; }
        else if (l.time === sortedUniqueTimes[1] && sessionLaps.length >= 2) { medal = '🥈'; rowClass = 'row-silver'; }
        else if (l.time === sortedUniqueTimes[2] && sessionLaps.length >= 3) { medal = '🥉'; rowClass = 'row-bronze'; }

        htmlTable += `<tr class="${rowClass}">
                        <td>${l.lap}</td>
                        <td><span style="display:inline-block; width:22px;">${medal}</span> ${l.time.toFixed(3)}</td>
                        <td style="text-align:right; color:var(--text-muted); font-weight:normal;">${l.peak}</td>
                      </tr>`;
      });
      document.getElementById('lapHistory').innerHTML = htmlTable;
    }

    function nextHeat() {
      if (sessionLaps.length === 0) return;
      sessionLaps.forEach(l => allHeats.push({heat: currentHeat, ...l}));
      currentHeat++;
      document.getElementById('displayHeat').innerText = "Manga " + currentHeat;
      ws.send(JSON.stringify({ action: 'reset' }));
    }

    function resetRace() {
      if(confirm('¿Borrar TODO el historial (incluidas mangas anteriores)?')) {
        allHeats = [];
        currentHeat = 1;
        document.getElementById('displayHeat').innerText = "Manga 1";
        ws.send(JSON.stringify({ action: 'reset' }));
      }
    }

    function exportCSV() {
      let csv = "Manga,Vuelta,Tiempo(s),PicoRSSI\n";
      let exportData = [...allHeats];
      sessionLaps.forEach(l => exportData.push({heat: currentHeat, ...l}));
      
      if (exportData.length === 0) { alert("No hay datos para exportar."); return; }

      exportData.forEach(row => { csv += `${row.heat},${row.lap},${row.time},${row.peak}\n`; });
      
      let blob = new Blob([csv], { type: 'text/csv' });
      let url = URL.createObjectURL(blob);
      let a = document.createElement('a');
      a.href = url;
      let pilot = document.getElementById('inpPilot').value || 'Piloto';
      a.download = `FPV_Tiempos_${pilot}.csv`;
      a.click();
      URL.revokeObjectURL(url);
    }
  </script>º
</body>
</html>
)rawliteral";

// Función auxiliar para leer ajustes de JSON sin librerías pesadas
int getJsonVal(String msg, String key) {
  String search = "\"" + key + "\":";
  int start = msg.indexOf(search);
  if (start == -1) return -1;
  start += search.length();
  int end = msg.indexOf(",", start);
  if (end == -1) end = msg.indexOf("}", start);
  if (end == -1) return -1;
  return msg.substring(start, end).toInt();
}

void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_DATA) {
    String msg = "";
    for (size_t i = 0; i < len; i++) msg += (char)data[i];

    if (msg.indexOf("\"action\":\"set_entry\"") >= 0) entryThreshold = getJsonVal(msg, "value");
    else if (msg.indexOf("\"action\":\"set_exit\"") >= 0) exitThreshold = getJsonVal(msg, "value");
    else if (msg.indexOf("\"action\":\"set_minlap\"") >= 0) minLapTimeMs = getJsonVal(msg, "value");
    else if (msg.indexOf("\"action\":\"set_delay\"") >= 0) exitDelayMs = getJsonVal(msg, "value");
    else if (msg.indexOf("\"action\":\"reset\"") >= 0) {
      // Al reiniciar manga, se reinicia el contador pero se mantiene el mejor tiempo histórico
      lapCount = 0;
      lastPassTime = 0;
      // No borramos bestLapTime aquí, se borra desde JS si el usuario borra TODO.
      ws.textAll("{\"type\":\"reset\"}");
    }
  }
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetPinAttenuation(RSSI_PIN, ADC_11db);

  int initialRead = analogRead(RSSI_PIN);
  sampleTotal = 0;
  for (int i = 0; i < NUM_SAMPLES; i++) {
    samples[i] = initialRead;
    sampleTotal += initialRead;
  }

  WiFi.softAP("LapTimer-Pro", "12345678");

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/html", index_html);
  });

  ws.onEvent(onWsEvent);
  server.addHandler(&ws);
  server.begin();
}

unsigned long lastTelemetrySend = 0;

void loop() {
  ws.cleanupClients();

  // Filtro de media móvil procesando el array
  sampleTotal -= samples[sampleIndex];
  samples[sampleIndex] = analogRead(RSSI_PIN);
  sampleTotal += samples[sampleIndex];
  sampleIndex = (sampleIndex + 1) % NUM_SAMPLES;
  int currentRssi = sampleTotal / NUM_SAMPLES;

  unsigned long now = millis();

  // 1. Detección de ENTRADA a la puerta (Supera el umbral alto)
  if (currentRssi > entryThreshold) {
    isTracking = true;
    isExiting = false; 
    
    // Actualizar el pico más alto mientras está en la zona de detección
    if (currentRssi > peakRssi) {
      peakRssi = currentRssi;
      peakTime = now;
    }
  } 
  // 2. Intento de SALIDA (Cae por debajo del umbral bajo)
  else if (isTracking && currentRssi < exitThreshold) {
    if (!isExiting) {
      isExiting = true;
      exitStartTime = now; 
    } 
    // 3. Confirmación de SALIDA (Ha pasado el tiempo de Delay configurado)
    else if (now - exitStartTime >= exitDelayMs) {
      isTracking = false;
      isExiting = false;

      // Evaluar si la vuelta cumple el tiempo mínimo
      if (peakTime > lastPassTime && (peakTime - lastPassTime > minLapTimeMs)) {
        if (lastPassTime > 0) { 
          lapCount++;
          unsigned long lapDuration = peakTime - lastPassTime;
          
          if (bestLapTime == 0 || lapDuration < bestLapTime) {
            bestLapTime = lapDuration;
          }

          String payload = "{\"type\":\"lap\",\"lap\":" + String(lapCount) +
                           ",\"time\":" + String(lapDuration / 1000.0, 3) +
                           ",\"best\":" + String(bestLapTime / 1000.0, 3) +
                           ",\"peak\":" + String(peakRssi) + "}";
          ws.textAll(payload);
        }
        lastPassTime = peakTime; 
      }
      peakRssi = 0; 
    }
  } 
  // 4. Cancelar salida si la señal vuelve a subir antes de que acabe el delay
  else if (isTracking && currentRssi >= exitThreshold) {
    isExiting = false;
  }

  // Enviar telemetría a la web (RSSI en vivo)
  if (now - lastTelemetrySend > 60) {
    lastTelemetrySend = now;
    if (ws.count() > 0) {
      ws.textAll("{\"type\":\"telemetry\",\"rssi\":" + String(currentRssi) + "}");
    }
  }

  delay(4);
}