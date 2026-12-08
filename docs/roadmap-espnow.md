# Roadmap: separación en dos nodos con ESP-NOW

## Motivación

- La puerta tiene que estar **en el circuito**; el móvil y el piloto, en la zona de pilotos.
  Con un solo nodo, el WiFi del móvil limita la distancia.
- Separar el sensado (tiempo real) de la red (WiFi + web) en dos chips elimina cualquier
  interferencia del servidor web en el muestreo.
- Puerta a futuro para **varias puertas o varios pilotos**.

## Diseño

| | Nodo PUERTA (`env:gate`) | Estación BASE (`env:base`) |
|---|---|---|
| Hardware | ESP32 + RX 5.8 GHz + batería | ESP32 (USB/powerbank) |
| Código reutilizado | `RssiFilter`, `LapDetector` (sin cambios) | `data/` web, protocolo WebSocket |
| Envía | `PassEvent`, RSSI decimado (≈10 Hz), heartbeat | `config`, `next_heat`, `reset_all` |
| WiFi | `WIFI_STA` sin conectar (sólo ESP-NOW) | `WIFI_AP_STA`: AP para el móvil + ESP-NOW |

### Mensajes ESP-NOW (borrador)

```cpp
enum class MsgType : uint8_t { Pass = 1, Rssi, Heartbeat, Config, Reset, Ack };

struct __attribute__((packed)) MsgHeader {
  uint8_t  version;   // versión del protocolo
  MsgType  type;
  uint16_t seq;       // nº de secuencia para descartar duplicados
};
// + payload: PassEvent / uint16_t rssi / DetectorConfig ...
```

### Decisiones y riesgos

- **El tiempo se mide en la puerta.** El evento lleva la duración de la vuelta calculada en el nodo
  puerta, así que la latencia de ESP-NOW no afecta a la precisión.
- **Fiabilidad:** ESP-NOW no garantiza la entrega. Los `Pass` se reintentan hasta recibir un `Ack`
  y se deduplican con `seq`.
- **Canal WiFi:** ESP-NOW y el AP de la base **deben compartir canal**. Se fija el canal del AP
  (p. ej. 1) y el nodo puerta usa ese mismo canal.
- **Coexistencia RF:** el WiFi/ESP-NOW es de 2.4 GHz y el vídeo de 5.8 GHz, así que en principio
  no interfieren. Aun así, hay que comprobar el ruido que mete en el ADC el pico de consumo al transmitir
  (desacoplo, condensador en la línea RSSI).

## Tareas

- [ ] Extraer `TimerProtocol` (structs comunes gate/base) a `lib/`
- [ ] `env:gate`: muestreo + detector + envío ESP-NOW con ACK
- [ ] `env:base`: recepción ESP-NOW → WebSocket existente (la web no cambia)
- [ ] Heartbeat + indicador "puerta conectada" en la UI
- [ ] Medir pérdida de paquetes y alcance real en campo
- [ ] Caja compacta para el nodo puerta (STL en `hardware/enclosure/`)
- [ ] Alimentación por batería 1S/2S con medida de tensión
