// Tests de LapDetector y MovingAverage en el PC: pio test -e native
#include <unity.h>

#include "LapDetector.h"
#include "RssiFilter.h"

static DetectorConfig cfgDefault() {
  DetectorConfig c;
  c.enterThreshold = 1500;
  c.exitThreshold = 1350;
  c.minLapMs = 2500;
  c.exitDelayMs = 200;
  return c;
}

// Simula una pasada: sube hasta `peak` en `peakAt`, y vuelve al suelo.
// Alimenta el detector a 250 Hz (cada 4 ms) entre t0 y t1.
struct Sim {
  LapDetector det;
  PassEvent last{};
  int events = 0;

  void run(uint32_t t0, uint32_t t1, uint16_t (*signal)(uint32_t)) {
    for (uint32_t t = t0; t < t1; t += 4) {
      PassEvent ev;
      if (det.update(signal(t), t, ev)) {
        last = ev;
        events++;
      }
    }
  }
};

// Picos triangulares de 300 ms centrados en 1000, 6000, 11000 ms.
static uint16_t threePasses(uint32_t t) {
  const uint32_t centers[] = {1000, 6000, 11000};
  for (uint32_t c : centers) {
    int32_t d = (int32_t)t - (int32_t)c;
    if (d > -150 && d < 150) return 1700 - (uint16_t)(abs(d) * 4);  // 1100..1700
  }
  return 1000;
}

void test_first_pass_is_start_then_laps() {
  Sim s;
  s.det.setConfig(cfgDefault());
  s.run(0, 1500, threePasses);
  TEST_ASSERT_EQUAL(1, s.events);
  TEST_ASSERT_EQUAL((int)PassType::Start, (int)s.last.type);

  s.run(1500, 7000, threePasses);
  TEST_ASSERT_EQUAL(2, s.events);
  TEST_ASSERT_EQUAL((int)PassType::Lap, (int)s.last.type);
  TEST_ASSERT_EQUAL(1, s.last.lapNumber);
  // El tiempo se mide pico a pico: 6000 - 1000 = 5000 ms (±1 muestra)
  TEST_ASSERT_UINT32_WITHIN(4, 5000, s.last.lapMs);

  s.run(7000, 12000, threePasses);
  TEST_ASSERT_EQUAL(2, s.last.lapNumber);
  TEST_ASSERT_UINT32_WITHIN(4, 5000, s.last.lapMs);
}

void test_start_pass_right_after_boot_is_not_lost() {
  // Bug del sketch original: un paso antes de minLapMs desde el arranque se perdía.
  Sim s;
  s.det.setConfig(cfgDefault());
  s.run(0, 1500, threePasses);  // pico en t=1000 < minLap 2500
  TEST_ASSERT_EQUAL(1, s.events);
}

static uint16_t bouncy(uint32_t t) {
  // Pico en 1000 y un "rebote" de señal en 1400 (multipath).
  if (t > 900 && t < 1100) return 1700;
  if (t > 1350 && t < 1450) return 1600;
  return 1000;
}

void test_bounce_within_min_lap_is_ignored() {
  Sim s;
  DetectorConfig c = cfgDefault();
  c.exitDelayMs = 0;  // forzar que el rebote se vea como un paso separado
  s.det.setConfig(c);
  s.run(0, 3000, bouncy);
  TEST_ASSERT_EQUAL(1, s.events);  // sólo la salida; el rebote < minLap se descarta
}

void test_exit_delay_merges_dip_inside_gate() {
  // Caída breve por debajo de exit (80 ms < exitDelay 200 ms) en mitad del pase.
  Sim s;
  s.det.setConfig(cfgDefault());
  s.run(0, 3000, [](uint32_t t) -> uint16_t {
    if (t > 900 && t < 1000) return 1700;
    if (t >= 1000 && t < 1080) return 1200;  // bache
    if (t >= 1080 && t < 1200) return 1800;  // pico real
    return 1000;
  });
  TEST_ASSERT_EQUAL(1, s.events);
  TEST_ASSERT_EQUAL(1800, s.last.peakRssi);
}

void test_reset_starts_new_heat() {
  Sim s;
  s.det.setConfig(cfgDefault());
  s.run(0, 7000, threePasses);
  TEST_ASSERT_EQUAL(1, s.det.lapCount());
  s.det.reset();
  s.run(7000, 12000, threePasses);
  TEST_ASSERT_EQUAL((int)PassType::Start, (int)s.last.type);
  TEST_ASSERT_EQUAL(0, s.det.lapCount());
}

void test_moving_average() {
  MovingAverage<4> f;
  f.prime(100);
  TEST_ASSERT_EQUAL(100, f.value());
  f.push(200);
  TEST_ASSERT_EQUAL(125, f.value());
  f.push(200);
  f.push(200);
  f.push(200);
  TEST_ASSERT_EQUAL(200, f.value());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_pass_is_start_then_laps);
  RUN_TEST(test_start_pass_right_after_boot_is_not_lost);
  RUN_TEST(test_bounce_within_min_lap_is_ignored);
  RUN_TEST(test_exit_delay_merges_dip_inside_gate);
  RUN_TEST(test_reset_starts_new_heat);
  RUN_TEST(test_moving_average);
  return UNITY_END();
}
