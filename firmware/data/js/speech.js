// Cantar tiempos en voz alta con Web Speech API (se vuela con gafas puestas).

const synth = window.speechSynthesis;
let voice = null;

function pickVoice() {
  if (!synth) return;
  const voices = synth.getVoices();
  voice = voices.find((v) => /es[-_]ES/i.test(v.lang))
       || voices.find((v) => v.lang.toLowerCase().startsWith('es'))
       || null;
}

// Muchos navegadores móviles cargan la lista de voces de forma asíncrona.
if (synth) {
  pickVoice();
  synth.addEventListener?.('voiceschanged', pickVoice);
}

export const isSupported = () => !!synth;

export function speak(text, { rate = 1.1 } = {}) {
  if (!synth) return;
  synth.cancel(); // si llega otra vuelta, no encolar: lo último es lo que importa
  const u = new SpeechSynthesisUtterance(text);
  u.lang = 'es-ES';
  u.rate = rate;
  if (voice) u.voice = voice;
  synth.speak(u);
}

// "12.345" → "12,3": con punto, algunos motores TTS en español leen
// "doce punto tres" de forma rara o se atascan; con coma suena natural.
export function secondsToSpeech(ms) {
  return (ms / 1000).toFixed(1).replace('.', ',');
}
