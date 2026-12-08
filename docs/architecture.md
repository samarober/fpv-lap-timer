# Arquitectura

## Visión general (v0.3, nodo único)

```mermaid
flowchart LR
    VTX["📡 VTX del dron<br/>5.8 GHz"] -.RF.-> RX["Módulo RX 5.8 GHz<br/>(placa de monitor FPV)"]
    RX -- "RSSI analógico" --> ADC["ESP32 ADC1<br/>GPIO34 · 11 dB"]

    subgraph ESP32["ESP32 (firmware/)"]
        direction LR
        ADC --> F["MovingAverage&lt;32&gt;"]
        F --> D["LapDetector<br/>(máquina de estados)"]
        D -- "PassEvent<br/>(FreeRTOS queue)" --> L["loop()"]
        F -- "atomic latestRssi" --> L
        L --> WS["AsyncWebSocket /ws"]
        NVS[("NVS<br/>calibración")] <--> L
        FS[("LittleFS<br/>HTML/CSS/JS")] --> HTTP["AsyncWebServer"]
    end

    WS <-- "JSON" --> UI["📱 Navegador móvil<br/>WiFi AP 192.168.4.1"]
    HTTP --> UI
    UI --> AUD["🔊 Web Audio + Web Speech"]
```

## Concurrencia en el ESP32

| Contexto | Core | Qué hace | Por qué |
|---|---|---|---|
| Tarea `sampler` (prio 3) | 1 | `analogRead` cada 4 ms con `vTaskDelayUntil`, filtro y detector | Periodo de muestreo **fijo** e independiente de la carga de red; la marca de tiempo de cada pase sale de aquí |
| `loop()` (prio 1) | 1 | Vacía la cola de eventos, envía telemetría (~16 Hz), guarda ajustes en NVS | Toda la red fuera del camino crítico |
| `async_tcp` | — | Callbacks de WebSocket (config, mangas) | Sólo escribe estado compartido protegido (`portMUX`, `std::atomic`) |
| WiFi / lwIP | 0 | Pila de red del sistema | — |

**Comunicación entre tareas:**

- `sampler` → `loop`: `QueueHandle_t` de `PassEvent` (no bloqueante) + `std::atomic<uint16_t>` con el último RSSI.
- WebSocket → `sampler`: la config va en una estructura protegida por `portMUX` con un flag `configDirty`; el reset de manga es un `std::atomic<bool>`.

En el sketch original todo corría en `loop()` con `delay(4)` y los callbacks del WebSocket
modificaban las variables del detector directamente desde otra tarea (condición de carrera).

## Detector de pasos

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> InGate: rssi > enter
    InGate --> InGate: rssi > enter / actualizar pico
    InGate --> Exiting: rssi < exit
    Exiting --> InGate: rssi ≥ exit (rebote)
    Exiting --> Idle: t ≥ exitDelay → confirmar paso
```

- **Instante del paso = pico de RSSI**, no el cruce del umbral. Así el tiempo de vuelta
  apenas depende de dónde pongas el umbral.
- **Histéresis** (`enter` > `exit`): evita que el ruido alrededor de un único umbral genere
  varias detecciones.
- **`exitDelay`**: la señal tiene que quedarse por debajo de `exit` un tiempo para dar el paso por terminado.
- **`minLap`**: descarta pasos demasiado cercanos (rebotes, pasar rozando la puerta).
- El primer paso de cada manga es la **salida** (evento `start`); los siguientes son vueltas.

La lógica es C++ puro (`lib/LapDetector`), sin Arduino, con tests en el PC (`pio test -e native`).

## Arquitectura objetivo (ESP-NOW)

Ver [roadmap-espnow.md](roadmap-espnow.md).

```mermaid
flowchart LR
    subgraph Gate["Nodo PUERTA (env:gate)"]
        RX2[RX 5.8 GHz] --> A2[ADC] --> F2[Filtro] --> D2[LapDetector]
    end
    subgraph Base["Estación BASE (env:base)"]
        WS2[WebSocket + Web] 
    end
    D2 -- "ESP-NOW<br/>PassEvent / RSSI" --> WS2
    WS2 -- "ESP-NOW<br/>config / reset" --> D2
    WS2 <--> Phone[📱 Móvil]
```

Como `LapDetector`, `RssiFilter` y `PassEvent` no saben nada de la red, el nodo puerta reutiliza
exactamente el mismo código; sólo cambia el transporte (WebSocket → ESP-NOW).
