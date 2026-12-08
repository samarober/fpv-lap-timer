#include "LapDetector.h"

void LapDetector::reset() {
  state_ = State::Idle;
  peakRssi_ = 0;
  peakTimeMs_ = 0;
  hasStart_ = false;
  lastPassMs_ = 0;
  lapCount_ = 0;
}

bool LapDetector::update(uint16_t rssi, uint32_t nowMs, PassEvent& out) {
  // Por encima del umbral de entrada: dentro de la puerta, seguir el pico.
  if (rssi > cfg_.enterThreshold) {
    if (state_ == State::Idle) peakRssi_ = 0;
    state_ = State::InGate;
    if (rssi > peakRssi_) {
      peakRssi_ = rssi;
      peakTimeMs_ = nowMs;
    }
    return false;
  }

  if (state_ == State::Idle) return false;

  // Entre exit y enter: zona de histéresis. Si estábamos saliendo, era un
  // rebote de señal (multipath, giro del dron): seguimos dentro.
  if (rssi >= cfg_.exitThreshold) {
    state_ = State::InGate;
    return false;
  }

  // Por debajo de exit: empezar o continuar la salida.
  if (state_ == State::InGate) {
    state_ = State::Exiting;
    exitStartMs_ = nowMs;
    return false;
  }

  // State::Exiting
  if (nowMs - exitStartMs_ < cfg_.exitDelayMs) return false;

  state_ = State::Idle;
  return confirmPass(out);
}

bool LapDetector::confirmPass(PassEvent& out) {
  const uint32_t passMs = peakTimeMs_;
  const uint16_t peak = peakRssi_;
  peakRssi_ = 0;

  if (!hasStart_) {
    hasStart_ = true;
    lastPassMs_ = passMs;
    out = {PassType::Start, 0, 0, passMs, peak};
    return true;
  }

  // Resta con aritmética sin signo: correcta aunque millis() desborde (~49 días).
  const uint32_t lapMs = passMs - lastPassMs_;
  if (lapMs <= cfg_.minLapMs) {
    // Demasiado pronto: rebote o paso cercano a la puerta. Se ignora y la
    // referencia NO se mueve.
    return false;
  }

  lapCount_++;
  lastPassMs_ = passMs;
  out = {PassType::Lap, lapCount_, lapMs, passMs, peak};
  return true;
}
