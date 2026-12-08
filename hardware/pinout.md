# Conexionado

## Enfoque: reutilizar la placa de un monitor FPV

En lugar de un RX5808 suelto con control de canal por SPI, se aprovecha la placa receptora de un
**monitor/receptor FPV de 5.8 GHz** (PCB `AV3002 V03`, 2018). La placa ya incluye el módulo
receptor blindado, su alimentación, el selector de canal por botón, el conector SMA de antena
y la pantalla. Del ESP32 sólo hacen falta **dos cables**: RSSI y masa.

![Módulo receptor con pines anotados](../docs/images/rx-module-pinout-annotated.jpg)

## Pines del módulo receptor (numeración de la foto)

| Pin | Función | Uso en el proyecto |
|---|---|---|
| A, C | GND (blindaje RF) | — |
| B | Entrada de antena (coaxial al SMA) | — |
| 1–5, 7–9 | Alimentación, vídeo y control del módulo (los usa la placa del monitor) | — |
| **6 (cable rojo)** | **RSSI** (tensión continua proporcional a la señal) | → GPIO34 del ESP32 |
| Carcasa | GND | → GND del ESP32 (cable negro) |

**Medidas con el multímetro (DC, pin 6 respecto a GND):**

| Condición | Tensión RSSI |
|---|---|
| Dron apagado o lejos | **≈ 0,38 V** |
| Dron junto a la antena | No registrada. Mídela antes de cambiar la atenuación del ADC (ver [calibración](../docs/rssi-calibration.md)) |

**Cómo encontrar el pin RSSI en otra placa:** con el multímetro en DC, es el pin cuya tensión
**sube al acercar un VTX encendido** en el canal sintonizado y baja al alejarlo.

## ESP32 DevKit (30 pines)

| ESP32 | Conexión | Notas |
|---|---|---|
| GPIO34 (ADC1_CH6) | RSSI del módulo | Sólo-entrada, ADC1 (compatible con WiFi) |
| GND | Masa del módulo / placa receptora | Masa común imprescindible |
| USB-C | Alimentación propia del ESP32 | La placa receptora se alimenta por su propio USB |

```
 Placa receptora FPV                     ESP32 DevKit
┌───────────────────────┐              ┌──────────────┐
│  [RX 5.8 GHz]  RSSI ──┼──── rojo ────┤ GPIO34       │
│               blindaje┼──── negro ───┤ GND          │
│  SMA ◄ antena         │              │              │
│  botón CH     USB ◄ 5V│              │   USB-C ◄ 5V │
└───────────────────────┘              └──────────────┘
```

## Alimentación y temperatura

- **Dos alimentaciones USB independientes**, una para cada placa. El único punto en común entre ellas es la **masa**
  (cable negro), imprescindible para que el ESP32 lea bien la tensión RSSI.
- El **módulo receptor se calienta** en uso continuo, así que la caja del prototipo lleva un **ventilador**.
  Hay que tenerlo en cuenta al compactar el diseño: rejilla de ventilación o disipador sobre el blindaje.

## Precauciones

- **Tensión RSSI < 3,3 V.** Medirla con el multímetro antes de conectarla. Si superase el rango,
  añade un divisor resistivo.
- **Masa común** entre las dos placas, o la lectura flota.
- Opcional: un condensador de 100 nF entre GPIO34 y GND, cerca del ESP32, filtra ruido de alta frecuencia.

## Fotos

| Toma de RSSI y masa | Cableado al ESP32 |
|---|---|
| ![](../docs/images/receiver-board-rssi-tap.jpg) | ![](../docs/images/esp32-wiring-detail.jpg) |
