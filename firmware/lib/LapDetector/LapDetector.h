#pragma once
// LapDetector — detección de paso por puerta a partir de RSSI filtrado.
//
// C++ puro, sin dependencias de Arduino: se puede testear en el PC
// (pio test -e native) y reutilizar tal cual en el futuro nodo "gate" ESP-NOW.
//
// Máquina de estados con histéresis:
//
//   IDLE ──rssi > enter──► IN_GATE ──rssi < exit──► EXITING
//                             ▲                        │
//                             └──── rssi >= exit ──────┤ (rebote: cancelar)
//                                                      │ exitDelay cumplido
//                                                      ▼
//                                          paso confirmado → IDLE
//
// El instante del paso es el PICO de RSSI dentro de la ventana (no el cruce
// del umbral), lo que hace el tiempo independiente de la altura del umbral.

#include <stdint.h>

struct DetectorConfig {
  uint16_t enterThreshold = 1500;  // RSSI (raw ADC) para entrar en la puerta
  uint16_t exitThreshold  = 1350;  // RSSI para empezar a salir (< enter)
  uint32_t minLapMs       = 2500;  // vueltas más cortas se descartan
  uint32_t exitDelayMs    = 200;   // tiempo por debajo de exit para confirmar
};

enum class PassType : uint8_t {
  Start,  // primer paso tras arrancar/resetear: empieza a cronometrar
  Lap,    // vuelta completada
};

struct PassEvent {
  PassType type;
  uint16_t lapNumber;   // 0 para Start
  uint32_t lapMs;       // 0 para Start
  uint32_t passTimeMs;  // marca de tiempo del pico
  uint16_t peakRssi;
};

class LapDetector {
 public:
  enum class State : uint8_t { Idle, InGate, Exiting };

  void setConfig(const DetectorConfig& cfg) { cfg_ = cfg; }
  const DetectorConfig& config() const { return cfg_; }

  // Nueva manga: la siguiente pasada vuelve a ser la salida.
  void reset();

  // Procesa una muestra filtrada. Devuelve true y rellena `out`
  // cuando se confirma un paso válido.
  bool update(uint16_t rssi, uint32_t nowMs, PassEvent& out);

  State state() const { return state_; }
  uint16_t lapCount() const { return lapCount_; }

 private:
  DetectorConfig cfg_;
  State state_ = State::Idle;

  uint16_t peakRssi_ = 0;
  uint32_t peakTimeMs_ = 0;
  uint32_t exitStartMs_ = 0;

  bool hasStart_ = false;  // ¿ya hubo pase de salida?
  uint32_t lastPassMs_ = 0;
  uint16_t lapCount_ = 0;

  bool confirmPass(PassEvent& out);
};
