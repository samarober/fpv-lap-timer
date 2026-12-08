# Changelog

## [0.3.0] — Refactorización (pendiente de validar en vuelo)
- Firmware migrado a PlatformIO y dividido en módulos (`LapDetector`, `RssiFilter`).
- Muestreo del ADC en tarea FreeRTOS dedicada a 250 Hz fijos, desacoplado del WiFi.
- Calibración persistente en NVS; el servidor es la fuente de verdad y sincroniza a todos los clientes.
- Validación de parámetros en el servidor y parseo con ArduinoJson.
- Primer paso de la manga emitido como evento `start` (antes se perdía si ocurría < `minLap` tras arrancar).
- Web separada en HTML/CSS/JS (módulos ES) servida desde LittleFS.
- WebSocket con reconexión automática e indicador de conexión.
- Récord absoluto real entre mangas; aviso de PB corregido.
- Historial persistente en `localStorage`; osciloscopio con autoescala.
- Tests unitarios del detector (`pio test -e native`) y CI en GitHub Actions.
- Servidor simulado (`tools/mock_server.py`) para desarrollar la web sin hardware.

## [0.2.0] — "Helicrono Pro"
- Histéresis con umbral de entrada y salida, retardo anti-dobles y tiempo mínimo de vuelta.
- Interfaz con pestañas: cronometraje, calibración (osciloscopio RSSI) y ajustes.
- Mangas, medallas, media, consistencia y exportación a CSV.
- Voz en español (Web Speech API) y pitidos con arpegio para récord (Web Audio API).

## [0.1.0] — Prototipo
- Umbral único ajustable, barra de señal, historial de vueltas y mejor vuelta.
- Primeras pruebas de vuelo con whoop en interior.
