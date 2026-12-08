#pragma once
// Media móvil de N muestras con suma acumulada: O(1) por muestra.
// C++ puro, testeable en el PC.

#include <stddef.h>
#include <stdint.h>

template <size_t N>
class MovingAverage {
  static_assert(N > 0, "N must be > 0");

 public:
  // Rellena la ventana con un valor (evita el arranque desde 0).
  void prime(uint16_t value) {
    for (size_t i = 0; i < N; i++) buf_[i] = value;
    sum_ = static_cast<uint32_t>(value) * N;
    idx_ = 0;
  }

  uint16_t push(uint16_t sample) {
    sum_ -= buf_[idx_];
    buf_[idx_] = sample;
    sum_ += sample;
    idx_ = (idx_ + 1) % N;
    return value();
  }

  uint16_t value() const { return static_cast<uint16_t>(sum_ / N); }

 private:
  uint16_t buf_[N] = {};
  uint32_t sum_ = 0;
  size_t idx_ = 0;
};
