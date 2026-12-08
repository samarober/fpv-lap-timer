# Protocolo WebSocket (`ws://192.168.4.1/ws`)

Mensajes JSON de texto. El **servidor (ESP32) es la fuente de verdad** de la calibración y
del número de manga; el navegador guarda el historial de vueltas.

## Servidor → cliente

| `type` | Campos | Cuándo |
|---|---|---|
| `config` | `enter`, `exit`, `minLap`, `exitDelay`, `heat` | Al conectar y tras cualquier cambio (se envía a todos los clientes) |
| `rssi` | `v` (RSSI filtrado, 0–4095) | ~16 Hz; se omite si un cliente va lento |
| `start` | `peak` | Primer paso de la manga: empieza el crono |
| `lap` | `lap` (nº), `ms` (duración), `peak` | Vuelta completada |
| `heat` | `heat`, `clear` (bool) | Cambio de manga (`clear=true` → borrar todo) |

```json
{"type":"config","enter":1500,"exit":1350,"minLap":2500,"exitDelay":200,"heat":1}
{"type":"rssi","v":1032}
{"type":"start","peak":1688}
{"type":"lap","lap":3,"ms":5423,"peak":1702}
{"type":"heat","heat":2,"clear":false}
```

Los tiempos viajan en **milisegundos enteros** (antes eran segundos con 3 decimales en
coma flotante).

## Cliente → servidor

| `action` | Campos | Efecto |
|---|---|---|
| `config` | cualquier subconjunto de `enter`, `exit`, `minLap`, `exitDelay` | Se valida y limita en el servidor, se guarda en NVS (con 2 s de retardo) y se reenvía `config` a todos |
| `next_heat` | — | `heat++`, reset del detector, se envía `heat` |
| `reset_all` | — | `heat = 1`, reset del detector, se envía `heat` con `clear: true` |

```json
{"action":"config","enter":1480,"exit":1320}
{"action":"next_heat"}
```

## Reglas de validación (servidor)

- `exit < enter` siempre (si no, `exit = enter - 1`).
- `minLap` ∈ [500, 60000] ms, `exitDelay` ≤ 2000 ms.
- Si el JSON no es válido, llega fragmentado o no es texto, se ignora.

## Desarrollo sin hardware

`tools/mock_server.py` implementa este mismo protocolo con un RSSI sintético:

```bash
pip install aiohttp && python tools/mock_server.py   # http://localhost:8080
```
