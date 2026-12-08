# Calibración de la señal RSSI

## Qué se mide

El módulo receptor de 5.8 GHz saca una tensión continua (RSSI) que sube cuanto más fuerte llega
el vídeo del canal sintonizado. Al pasar el dron por la puerta, la antena del cronómetro ve un
**pico**; el resto del circuito el nivel es más bajo y ruidoso.

```
ADC
 │            ╭╮
 │ enter ─ ─ ─┼┼─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─
 │ exit  ─ ─ ─┼┼─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─
 │~~~~~~~~~~~~╯╰~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ ← suelo (dron lejos)
 └────────────────────────────────────────────────────── t
```

Para obtener una gráfica real de tus pasadas:

```bash
pio run -e standalone_rssilog -t upload
python tools/rssi_logger.py /dev/ttyUSB0 -o pasadas.csv
python tools/plot_rssi.py pasadas.csv --enter 1500 --exit 1350 -o rssi-pass.png
```

## Cadena de adquisición

| Etapa | Valor | Motivo |
|---|---|---|
| Pin | GPIO34 (ADC1_CH6) | El ADC2 no funciona con WiFi activo; GPIO34 es sólo-entrada, sin pull-ups |
| Atenuación | 11 dB (~150–2450 mV útiles) | Rango holgado; ver nota de resolución abajo |
| Resolución | 12 bits (0–4095) | — |
| Muestreo | 250 Hz fijos (tarea FreeRTOS) | Periodo estable; resolución temporal de ±4 ms |
| Filtro | Media móvil de 32 muestras (~128 ms) | Quita el ruido del ADC y del propio vídeo FM |

**Retardo del filtro.** La media móvil retrasa la señal ~64 ms (la mitad de la ventana), pero ese
retardo es **el mismo en cada pase**, así que se cancela al restar dos pasos: no afecta al tiempo
de vuelta. Lo que sí hace es "aplanar" el pico: un whoop rápido que pasa en 100 ms deja un pico
filtrado más bajo que el real. Si los pasos rápidos no se detectan, baja `FILTER_SAMPLES` (16)
en `include/config.h`.

**Resolución del ADC.** En las primeras pruebas el suelo estaba en ~920 y los picos en ~1090:
sólo ~170 cuentas de margen. Si con el multímetro compruebas que el RSSI nunca pasa de ~1,7 V
(dron pegado a la antena), cambiar a `ADC_6db` da más cuentas por voltio. Hay que recalibrar después.

## Procedimiento

1. **Mide el suelo.** Dron encendido en el canal correcto, en el punto más lejano del circuito.
   Pestaña *Calibración* → anota el valor "Actual".
2. **Mide el pico.** Pulsa *Reiniciar pico* y haz 3–4 pasadas normales por la puerta.
   Anota el "Pico" más bajo de ellas (el peor caso).
3. **Umbral de entrada** ≈ suelo + 60–70 % de (pico − suelo).
4. **Umbral de salida** ≈ suelo + 40–50 % de (pico − suelo). La diferencia es la histéresis.
5. **Tiempo mínimo de vuelta** ≈ 50–60 % de tu vuelta más rápida esperada.
6. **Anti-dobles (`exitDelay`)**: 150–300 ms. Súbelo si un mismo pase cuenta dos veces.
7. Vuela 5 vueltas y compara la columna *Pico RSSI* del historial: si alguna está muy cerca
   del umbral de entrada, bájalo.

Los valores se guardan en el ESP32 (NVS) y se mantienen tras apagarlo.

## Datos medidos

**Medida eléctrica:** pin RSSI (pin 6) ≈ **0,38 V** con el dron apagado o lejos (multímetro, DC).

| Prueba | Dron | Lugar | Suelo (ADC) | Pico típico (ADC) | Umbrales | Resultado |
|---|---|---|---|---|---|---|
| v0.1 | BETAFPV Air65 II | Interior | ~920 | ~1090 | 1070 (umbral único) | Detecta vueltas de 3,4–6,7 s, pero con muy poco margen |
| v0.2 | BETAFPV Air65 II | Interior | — | — | 1500 / 1350 por defecto, ajustados en vivo | Se añaden histéresis y retardo anti-dobles para evitar vueltas dobles |

El suelo de la v0.1 (~920) está por encima del que corresponde a 0,38 V porque se midió con el dron
encendido dentro de la misma sala. Es lo normal en interior, donde el dron nunca está "lejos".

## Factores que cambian el RSSI

- **Potencia del VTX** (25 mW de un whoop frente a 200–600 mW de un cinewhoop): cambia mucho el suelo y el pico.
  Hay que recalibrar al cambiar de dron.
- **Distancia y altura** de la antena del cronómetro respecto a la línea de vuelo.
- **Antena**: una antena direccional o una lámina metálica que tape la antena del receptor
  estrecha la zona de detección y hace el pico más afilado.
- **Pit mode / VTX a baja potencia** en interiores: el suelo baja, pero el pico también.
