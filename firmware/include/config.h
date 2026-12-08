#pragma once
// Configuración de hardware y parámetros por defecto.
// Los umbrales se ajustan en vivo desde la web y se guardan en NVS (flash);
// estos valores sólo se usan la primera vez o tras borrar la flash.

#include <Arduino.h>

namespace cfg {

// --- Hardware -------------------------------------------------------------
// GPIO34 pertenece al ADC1: sigue funcionando con WiFi activo (ADC2 no).
// Es sólo-entrada y sin pull-up/down internos: ideal para una señal analógica.
constexpr uint8_t RSSI_PIN = 34;

// 11 dB → rango útil ~150–2450 mV. Si mides con el multímetro que el RSSI
// máximo (dron pegado a la antena) no pasa de ~1,7 V, prueba ADC_6db para
// ganar resolución. Al cambiarlo hay que recalibrar los umbrales.
constexpr adc_attenuation_t RSSI_ADC_ATTEN = ADC_11db;

// --- Muestreo y filtro ----------------------------------------------------
// Muestreo periódico en una tarea FreeRTOS dedicada (no depende del WiFi).
constexpr uint32_t SAMPLE_PERIOD_MS = 4;     // 250 Hz
constexpr size_t   FILTER_SAMPLES   = 32;    // ventana ≈ 128 ms

// --- Valores por defecto del detector ---------------------------------------
constexpr uint16_t DEFAULT_ENTER_THRESHOLD = 1500;
constexpr uint16_t DEFAULT_EXIT_THRESHOLD  = 1350;
constexpr uint32_t DEFAULT_MIN_LAP_MS      = 2500;
constexpr uint32_t DEFAULT_EXIT_DELAY_MS   = 200;

// Límites aceptados desde la web (validación en el servidor).
constexpr uint16_t RSSI_MIN = 0;
constexpr uint16_t RSSI_MAX = 4095;
constexpr uint32_t MIN_LAP_MS_MIN = 500,  MIN_LAP_MS_MAX = 60000;
constexpr uint32_t EXIT_DELAY_MS_MAX = 2000;

// --- Red ------------------------------------------------------------------
constexpr uint32_t TELEMETRY_PERIOD_MS = 60;   // ~16 Hz de RSSI a la web
constexpr uint32_t SETTINGS_SAVE_DELAY_MS = 2000;  // agrupa escrituras en flash

// --- Depuración -------------------------------------------------------------
// 1 = imprime "ms,raw,filtrado" por Serie en cada muestra (para tools/rssi_logger.py)
#ifndef RSSI_SERIAL_LOG
#define RSSI_SERIAL_LOG 0
#endif

}  // namespace cfg
