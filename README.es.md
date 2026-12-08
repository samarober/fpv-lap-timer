<div align="center">

# ⏱️ Helicrono — FPV Lap Timer DIY

[English](README.md) · **Español**

**Cronómetro de vueltas para drones FPV con ESP32: detecta el paso del dron por la señal de vídeo de 5.8 GHz y canta los tiempos en voz alta en tu móvil.**

[![build](https://github.com/samarober/fpv-lap-timer/actions/workflows/build.yml/badge.svg)](https://github.com/samarober/fpv-lap-timer/actions/workflows/build.yml)
![ESP32](https://img.shields.io/badge/ESP32-Arduino%20%7C%20FreeRTOS-E7352C?logo=espressif&logoColor=white)
![PlatformIO](https://img.shields.io/badge/PlatformIO-orange?logo=platformio&logoColor=white)
![License](https://img.shields.io/badge/license-MIT-blue)

<img src="docs/images/demo-v1-flight-test.gif" height="420" alt="Prueba de vuelo: las vueltas aparecen en el móvil en tiempo real">
&nbsp;
<img src="docs/images/ui-timing.png" height="420" alt="Interfaz de cronometraje">
&nbsp;
<img src="docs/images/ui-calibration.png" height="420" alt="Osciloscopio RSSI y calibración">

</div>

---

## 🎯 El problema

Para entrenar vueltas con un whoop o un cinewhoop necesitas saber tus tiempos, pero:

- Los sistemas de cronometraje de carreras son **caros** o están pensados para **varios nodos y pilotos**.
- Los transpondedores (IR/RF) implican **montar hardware extra en cada dron**.
- Vuelas con **gafas FPV puestas**: no puedes mirar una pantalla, necesitas **oír** el tiempo.

## 💡 La solución

- **Sin nada en el dron.** El cronómetro escucha el **vídeo analógico de 5.8 GHz** que el dron ya emite.
  Cuando pasa por la puerta, la intensidad de señal (RSSI) hace un pico, y ese pico marca la vuelta.
- **Sin instalar apps.** El ESP32 crea su propia red WiFi y sirve una **web móvil** con los datos en tiempo real por WebSocket.
- **Pensado para volar con gafas.** **Voz en español** que canta cada tiempo, **pitidos** distintos para vuelta y récord, y anuncio de salida.
- **Hardware reutilizado.** La parte de RF es la **placa de un monitor FPV**, con su receptor, selector de canal y antena. Sólo hacen falta **2 cables** al ESP32.

## ✨ Funcionalidades

| Cronometraje | Calibración | Avisos |
|---|---|---|
| Última vuelta con diferencia frente al récord | **Osciloscopio RSSI** en vivo con autoescala | 🔊 Pitido por vuelta (Web Audio API) |
| **Récord absoluto** entre mangas | Umbrales de **entrada/salida** (histéresis) en vivo | 🎺 Arpegio especial al batir el récord |
| Media, consistencia y tiempo de vuelo | Tiempo mínimo de vuelta y retardo anti-dobles | 🗣️ Tiempos cantados en español (Web Speech API) |
| Mangas, medallas 🥇🥈🥉 y **exportación CSV** | Ajustes **guardados en el ESP32** y sincronizados entre móviles | 📢 "Salida" al iniciar el crono |
| Historial persistente (sobrevive a recargas) | Indicador de pico para calibrar | Modo claro automático a pleno sol |

## 🏗️ Arquitectura

```mermaid
flowchart LR
    VTX["📡 Dron<br/>VTX 5.8 GHz"] -.RF.-> RX["Receptor 5.8 GHz<br/>(placa monitor FPV)"]
    RX -- RSSI analógico --> ADC
    subgraph ESP32
        ADC["ADC1 · GPIO34<br/>250 Hz"] --> F["Media móvil"] --> D["LapDetector<br/>histéresis + pico"]
        D -- cola FreeRTOS --> N["Servidor<br/>HTTP + WebSocket"]
    end
    N <-- JSON --> UI["📱 Web móvil"]
    UI --> A["🔊 Voz + pitidos"]
```

- **Muestreo en tiempo real desacoplado de la red.** Una tarea FreeRTOS fija en el core 1 lee el ADC cada 4 ms con `vTaskDelayUntil`.
  Los eventos de vuelta llegan a la capa de red por una cola, así que el WiFi no afecta a la medida.
- **El detector de vueltas es C++ puro** (`lib/LapDetector`), sin dependencias de Arduino y **con tests unitarios** que se ejecutan en el PC.
  El futuro nodo ESP-NOW lo reutilizará tal cual.
- **El ESP32 es la fuente de verdad** de la calibración, que se guarda en NVS. La web es una SPA ligera en módulos ES servida desde LittleFS.

Más detalle: [docs/architecture.md](docs/architecture.md) · [protocolo WebSocket](docs/websocket-protocol.md)

## 🔌 Hardware

| Componente | Detalle |
|---|---|
| Microcontrolador | ESP32 DevKit 30 pines (ESP-WROOM-32) |
| Receptor | Placa de monitor FPV 5.8 GHz (`AV3002`) con módulo RX blindado |
| Conexión | **Pin 6 del módulo (RSSI) → GPIO34** (ADC1, atenuación 11 dB) · **GND común** (blindaje del módulo) |
| Alimentación | Independiente: ESP32 y placa receptora, cada uno por su USB |
| Refrigeración | Ventilador en la caja: el módulo receptor se calentaba en uso continuo |
| Probado con | BETAFPV Air65 II (whoop de 65 mm) en interior |

<img src="docs/images/rx-module-pinout-annotated.jpg" width="280" alt="Pines del módulo receptor"> <img src="docs/images/esp32-wiring-overview.jpg" width="280" alt="Cableado ESP32"> <img src="docs/images/enclosure-prototype.jpg" width="200" alt="Prototipo en caja con ventilador">

Medido con el multímetro: **RSSI ≈ 0,38 V con el dron apagado o lejos**, bien dentro del rango del ADC.

¿Por qué GPIO34? Pertenece al **ADC1**, que sigue funcionando con el WiFi activo (el ADC2 no). Además es un pin
sólo de entrada y sin resistencias de pull, perfecto para una señal analógica.
Conexionado completo y precauciones: [hardware/pinout.md](hardware/pinout.md) · [lista de materiales](hardware/bom.md)

## 📶 Detección y calibración del RSSI

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Idle
    Idle --> InGate: rssi > entrada
    InGate --> Exiting: rssi < salida
    Exiting --> InGate: rebote
    Exiting --> Idle: retardo cumplido → ¡vuelta!
```

- **Histéresis** (dos umbrales) en lugar de uno solo: el ruido alrededor del umbral no genera detecciones dobles.
- El tiempo se mide **en el pico de señal**, no en el cruce del umbral, así que la vuelta casi no depende de dónde pongas el umbral.
- **Media móvil** de 32 muestras (~128 ms). Su retardo es el mismo en cada pase y se cancela al calcular la vuelta.
- **Tiempo mínimo de vuelta** y **retardo de salida** filtran los rebotes por multipath.

Guía paso a paso y datos medidos: [docs/rssi-calibration.md](docs/rssi-calibration.md)

## 🚀 Puesta en marcha

Requisitos: [PlatformIO](https://platformio.org/) (CLI o extensión de VS Code).

```bash
git clone https://github.com/samarober/fpv-lap-timer.git
cd fpv-lap-timer/firmware
cp include/secrets.example.h include/secrets.h   # nombre y clave de la WiFi
pio run -t upload       # firmware
pio run -t uploadfs     # interfaz web (LittleFS)
```

1. Conéctate con el móvil a la WiFi del cronómetro y abre **http://192.168.4.1**.
2. Pulsa **"Toca para activar audio y voz"**: los navegadores móviles lo exigen.
3. Ve a **Calibración**, sigue la [guía](docs/rssi-calibration.md) y ¡a volar!

> **Estado:** la versión probada en vuelo es la **v0.2** ([`legacy/helicrono_v0.2.ino`](legacy/helicrono_v0.2.ino), Arduino IDE, un solo archivo).
> La **v0.3** de `firmware/` es una refactorización de esa misma lógica: módulos, tests y correcciones (ver [CHANGELOG](CHANGELOG.md)).
> Todavía no está validada en vuelo. Si la pruebas, ¡se agradece un issue con tu experiencia!

**Desarrollar la web sin hardware:** `python tools/mock_server.py` simula el ESP32 con el mismo protocolo.
**Tests:** `pio test -e native`.

## 🧠 Problemas reales y lo que aprendí

| Problema | Solución |
|---|---|
| Un paso por la puerta contaba **dos vueltas** (rebotes de señal) | Umbral único → **histéresis**, retardo de salida y tiempo mínimo de vuelta |
| **Poco margen de señal** en las primeras pruebas (suelo ~920, pico ~1090) | Filtro de media móvil, osciloscopio en vivo y calibración guiada |
| El **audio y la voz no sonaban** en el móvil | Política de autoplay: desbloqueo con un toque del usuario |
| El TTS en español **se atascaba** leyendo "12.3" | Coma decimal y voz `es-ES` elegida explícitamente |
| Un segundo móvil **pisaba la calibración** | El ESP32 es la fuente de verdad, guarda en NVS y sincroniza a todos los clientes |
| Variables compartidas entre el callback del WebSocket y `loop()` | Tarea dedicada, cola FreeRTOS, `std::atomic` y `portMUX` |

Todos los casos, con detalle: [docs/troubleshooting.md](docs/troubleshooting.md)

## ⚠️ Limitaciones

Es un **cronómetro de entrenamiento para un solo piloto**, no un sistema de cronometraje de carreras. Conviene conocer sus límites antes de montarlo:

- **Circuitos con puertas muy juntas.** El RSSI sube siempre que el dron está cerca de la antena, no solo cuando cruza la puerta.
  En circuitos compactos de whoop, otros tramos pueden pasar lo bastante cerca como para generar **vueltas falsas**. La histéresis y el tiempo
  mínimo de vuelta reducen las detecciones dobles, pero no pueden distinguir puertas que están físicamente demasiado cerca. Coloca el cronómetro
  donde el circuito pase lejos de otros tramos; una antena direccional o un blindaje ayudan a estrechar la zona de detección.
- **Un piloto, un canal.** Hay un único receptor, sintonizado con el botón de canal de la placa del monitor. No admite varios pilotos a la vez.
- **Solo vídeo analógico.** Se ha diseñado y probado únicamente con vídeo analógico de 5.8 GHz. Los sistemas digitales no están probados.
- **Hay que recalibrar para cada dron y cada sitio.** La potencia del VTX, la antena y el entorno cambian mucho los niveles de RSSI.
- **Sin validar frente a un cronómetro de referencia.** El muestreo es cada 4 ms, pero no se ha medido la precisión real de los tiempos de vuelta.
- **El firmware v0.3 aún no se ha probado en vuelo** (ver *Puesta en marcha*). La versión probada en vuelo es el sketch v0.2 de `legacy/`.
- **Solo en español:** la interfaz web y la voz están en español por ahora.
- **El historial se guarda en el navegador** (`localStorage`): cada móvil tiene su propia copia de las vueltas.

Para carreras o circuitos muy técnicos, mira cronómetros RSSI de varios nodos como **RotorHazard**, o **apps de cronometraje por cámara**.

## 🗺️ Roadmap

- [x] Prototipo de un nodo con web en tiempo real
- [x] Histéresis, mangas, CSV, voz y récords
- [x] Refactor: PlatformIO, módulos, tests, CI, NVS
- [ ] Gráfica de calibración con datos reales
- [ ] **Dos nodos con ESP-NOW**: puerta (sensor) + estación base (web). [Diseño](docs/roadmap-espnow.md)
- [ ] Caja compacta para el nodo puerta y alimentación por batería
- [ ] Varios pilotos/canales

## 📁 Estructura

```
firmware/        Proyecto PlatformIO
  src/main.cpp     Tareas, servidor web, protocolo
  lib/             LapDetector y RssiFilter (C++ puro, testeable)
  data/            Interfaz web (HTML, CSS, módulos JS)
  test/            Tests unitarios (Unity, entorno native)
hardware/        Conexionado y lista de materiales
docs/            Arquitectura, protocolo, calibración, troubleshooting, roadmap
tools/           Servidor simulado, logger y gráficas de RSSI
```

## 🙏 Referencias

Inspirado en proyectos de cronometraje FPV por RSSI de código abierto, como RotorHazard y Delta5.
Este proyecto es una implementación propia y simplificada para entrenar con un solo piloto.

## 📄 Licencia

[MIT](LICENSE): úsalo, cópialo y mejóralo libremente. Los issues y pull requests son bienvenidos.

---

Hecho por **Roberto Samaniego** · [@samarober](https://github.com/samarober)
