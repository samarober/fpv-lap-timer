<div align="center">

# ⏱️ Helicrono — DIY FPV Lap Timer

**English** · [Español](README.es.md)

**An ESP32 lap timer for FPV drones: it detects each gate pass from the drone's own 5.8 GHz video signal and calls out your lap times on your phone.**

[![build](https://github.com/samarober/fpv-lap-timer/actions/workflows/build.yml/badge.svg)](https://github.com/samarober/fpv-lap-timer/actions/workflows/build.yml)
![ESP32](https://img.shields.io/badge/ESP32-Arduino%20%7C%20FreeRTOS-E7352C?logo=espressif&logoColor=white)
![PlatformIO](https://img.shields.io/badge/PlatformIO-orange?logo=platformio&logoColor=white)
![License](https://img.shields.io/badge/license-MIT-blue)

<img src="docs/images/demo-v1-flight-test.gif" height="420" alt="Flight test: laps show up on the phone in real time">
&nbsp;
<img src="docs/images/ui-timing.png" height="420" alt="Timing screen">
&nbsp;
<img src="docs/images/ui-calibration.png" height="420" alt="RSSI scope and calibration">

</div>

---

> 🌐 The web interface is in Spanish (its voice reads lap times in Spanish too), and so are the detailed docs in `docs/` and `hardware/`.
> The code comments are mostly in Spanish as well. Translations are welcome as pull requests!

## 🎯 The problem

When you practice laps with a whoop or a cinewhoop you want to know your times, but:

- Race timing systems are **expensive**, or built for **multiple nodes and pilots**.
- Transponders (IR/RF) mean **extra hardware on every drone**.
- You fly **wearing FPV goggles**: you can't look at a screen, you need to **hear** your time.

## 💡 The solution

- **Nothing on the drone.** The timer listens to the **5.8 GHz analog video** the drone already transmits.
  When it flies through the gate, the signal strength (RSSI) peaks, and that peak marks the lap.
- **No app to install.** The ESP32 runs its own WiFi access point and serves a **mobile web app** with real-time data over WebSocket.
- **Built for flying with goggles.** A **voice** reads out every lap time, there are different **beeps** for a lap and a personal best, and a start announcement.
- **Recycled hardware.** The RF side is the **board from an FPV monitor**, with its receiver, channel selector and antenna. Only **2 wires** go to the ESP32.

## ✨ Features

| Timing | Calibration | Alerts |
|---|---|---|
| Last lap with delta to your best | Live **RSSI scope** with auto-scaling | 🔊 Lap beep (Web Audio API) |
| **All-time best** across heats | Live **enter/exit** thresholds (hysteresis) | 🎺 Special arpeggio for a new best |
| Average, consistency and flight time | Minimum lap time and double-count protection | 🗣️ Lap times read aloud (Web Speech API) |
| Heats, 🥇🥈🥉 medals and **CSV export** | Settings **stored on the ESP32** and synced across phones | 📢 Start announcement |
| Lap history survives page reloads | Peak hold for calibration | Automatic light mode for direct sunlight |

## 🏗️ Architecture

```mermaid
flowchart LR
    VTX["📡 Drone<br/>5.8 GHz VTX"] -.RF.-> RX["5.8 GHz receiver<br/>(FPV monitor board)"]
    RX -- analog RSSI --> ADC
    subgraph ESP32
        ADC["ADC1 · GPIO34<br/>250 Hz"] --> F["Moving average"] --> D["LapDetector<br/>hysteresis + peak"]
        D -- FreeRTOS queue --> N["HTTP + WebSocket<br/>server"]
    end
    N <-- JSON --> UI["📱 Mobile web app"]
    UI --> A["🔊 Voice + beeps"]
```

- **Real-time sampling, decoupled from the network.** A FreeRTOS task pinned to core 1 reads the ADC every 4 ms with `vTaskDelayUntil`.
  Lap events reach the network layer through a queue, so WiFi load never affects the measurement.
- **The lap detector is plain C++** (`lib/LapDetector`), with no Arduino dependencies and **unit tests that run on your PC**.
  The future ESP-NOW gate node will reuse it unchanged.
- **The ESP32 is the source of truth** for calibration, which it stores in NVS. The web app is a lightweight single-page app
  built from ES modules and served from LittleFS.

More detail (Spanish): [docs/architecture.md](docs/architecture.md) · [WebSocket protocol](docs/websocket-protocol.md)

## 🔌 Hardware

| Part | Details |
|---|---|
| Microcontroller | ESP32 DevKit, 30 pins (ESP-WROOM-32) |
| Receiver | 5.8 GHz FPV monitor board (`AV3002`) with a shielded RX module |
| Wiring | **Module pin 6 (RSSI) → GPIO34** (ADC1, 11 dB attenuation) · **common GND** (module shield) |
| Power | Separate supplies: the ESP32 and the receiver board each have their own USB |
| Cooling | A fan in the enclosure, because the receiver module got hot during continuous use |
| Tested with | BETAFPV Air65 II (65 mm whoop), indoors |

<img src="docs/images/rx-module-pinout-annotated.jpg" width="280" alt="Receiver module pins"> <img src="docs/images/esp32-wiring-overview.jpg" width="280" alt="ESP32 wiring"> <img src="docs/images/enclosure-prototype.jpg" width="200" alt="Prototype enclosure with fan">

Measured with a multimeter: **RSSI ≈ 0.38 V with the drone off or far away**, well within the ADC range.

Why GPIO34? It belongs to **ADC1**, which keeps working while WiFi is on (ADC2 doesn't). It is also an input-only
pin with no pull resistors, which suits an analog signal.
Full wiring and precautions (Spanish): [hardware/pinout.md](hardware/pinout.md) · [bill of materials](hardware/bom.md)

## 📶 RSSI detection and calibration

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Idle
    Idle --> InGate: rssi > enter
    InGate --> Exiting: rssi < exit
    Exiting --> InGate: bounce
    Exiting --> Idle: delay elapsed → lap!
```

- **Hysteresis** (two thresholds instead of one): noise around a single threshold can't trigger double counts.
- The lap is timed **at the signal peak**, not at the threshold crossing, so lap times barely depend on where you set the threshold.
- **Moving average** over 32 samples (~128 ms). Its delay is the same on every pass, so it cancels out in the lap time.
- **Minimum lap time** and **exit delay** filter out multipath bounces.

Step-by-step guide and measured data (Spanish): [docs/rssi-calibration.md](docs/rssi-calibration.md)

## 🚀 Getting started

Requirements: [PlatformIO](https://platformio.org/) (CLI or VS Code extension).

```bash
git clone https://github.com/samarober/fpv-lap-timer.git
cd fpv-lap-timer/firmware
cp include/secrets.example.h include/secrets.h   # WiFi name and password
pio run -t upload       # firmware
pio run -t uploadfs     # web interface (LittleFS)
```

1. Connect your phone to the timer's WiFi and open **http://192.168.4.1**.
2. Tap **"Toca para activar audio y voz"** (*tap to enable audio and voice*). Mobile browsers require it.
3. Open the **Calibración** tab, follow the [guide](docs/rssi-calibration.md), and go fly!

> **Status:** the flight-tested version is **v0.2** ([`legacy/helicrono_v0.2.ino`](legacy/helicrono_v0.2.ino), a single Arduino IDE sketch).
> **v0.3** in `firmware/` refactors that same logic into modules, with tests and fixes (see the [CHANGELOG](CHANGELOG.md)).
> It hasn't been flight-tested yet. If you try it, please open an issue and tell me how it went!

**Work on the web app without hardware:** `python tools/mock_server.py` simulates the ESP32 using the same protocol.
**Tests:** `pio test -e native`.

## 🧠 Real problems and lessons learned

| Problem | Solution |
|---|---|
| A single gate pass counted as **two laps** (signal bounces) | Single threshold → **hysteresis**, exit delay and minimum lap time |
| **Very little signal margin** in early tests (floor ~920, peak ~1090) | Moving-average filter, live scope and guided calibration |
| **Audio and voice stayed silent** on the phone | Browser autoplay policy: unlock them with a user tap |
| Spanish text-to-speech **stalled** on "12.3" | Decimal comma and an explicitly chosen `es-ES` voice |
| Opening the app on a second phone **overwrote the calibration** | The ESP32 is the source of truth: it stores settings in NVS and syncs every client |
| Variables shared between the WebSocket callback and `loop()` | Dedicated task, FreeRTOS queue, `std::atomic` and `portMUX` |

Every case in detail (Spanish): [docs/troubleshooting.md](docs/troubleshooting.md)

## ⚠️ Limitations

This is a **practice timer for a single pilot**, not a race timing system. Know its limits before you build one:

- **Tight tracks with gates close together.** RSSI rises whenever the drone is near the antenna, not only when it passes through the gate.
  On compact whoop tracks, other parts of the course can come close enough to trigger **false laps**. Hysteresis and the minimum lap time
  reduce double counts, but they can't separate gates that are physically too close. Place the timer where the track passes far from other
  sections; a directional antenna or shielding helps narrow the detection zone.
- **One pilot, one channel.** There is a single receiver, tuned with the monitor board's channel button. Multiple pilots at once are not supported.
- **Analog video only.** It has only been designed and tested with 5.8 GHz analog video. Digital systems are untested.
- **Recalibrate per drone and location.** VTX power, antenna and environment change the RSSI levels a lot.
- **Not validated against a reference timer.** Sampling runs every 4 ms, but the end-to-end accuracy of the lap times hasn't been measured.
- **The v0.3 firmware hasn't been flight-tested yet** (see *Getting started*). The flight-tested version is the v0.2 sketch in `legacy/`.
- **Spanish only:** the web interface and the voice are in Spanish for now.
- **History lives in the browser** (`localStorage`): each phone keeps its own copy of the laps.

For racing or very technical tracks, look at multi-node RSSI timers such as **RotorHazard**, or at **camera-based lap timing apps**.

## 🗺️ Roadmap

- [x] Single-node prototype with a real-time web app
- [x] Hysteresis, heats, CSV export, voice and personal bests
- [x] Refactor: PlatformIO, modules, tests, CI, NVS
- [ ] Calibration chart from real flight data
- [ ] **Two nodes over ESP-NOW**: gate (sensor) + base station (web). [Design](docs/roadmap-espnow.md)
- [ ] Compact enclosure for the gate node, battery powered
- [ ] Multiple pilots/channels
- [ ] English UI and voice

## 📁 Repository layout

```
firmware/        PlatformIO project
  src/main.cpp     Tasks, web server, protocol
  lib/             LapDetector and RssiFilter (plain C++, testable)
  data/            Web interface (HTML, CSS, JS modules)
  test/            Unit tests (Unity, native environment)
hardware/        Wiring and bill of materials
docs/            Architecture, protocol, calibration, troubleshooting, roadmap
tools/           Mock server, RSSI logger and plotting
legacy/          Original v0.2 Arduino sketch
```

## 🙏 Credits

Inspired by open-source RSSI-based FPV timing projects such as RotorHazard and Delta5.
This project is my own simplified implementation, built for solo practice.

## 📄 License

[MIT](LICENSE): use it, copy it and improve it freely. Issues and pull requests are welcome.

---

Made by **Roberto Samaniego** · [@samarober](https://github.com/samarober)
