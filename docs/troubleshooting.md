# Problemas reales y soluciones

Problemas encontrados durante el desarrollo y cómo se resolvieron.

### 1. El audio y la voz no suenan en el móvil
**Síntoma:** los pitidos y `speechSynthesis` no hacen nada aunque el código se ejecuta.
**Causa:** la política de autoplay de los navegadores móviles bloquea `AudioContext` y la síntesis de voz hasta que el usuario toca la pantalla.
**Solución:** botón "Toca para activar audio y voz" que crea/reanuda el `AudioContext` y dice "Listo" dentro del propio evento de click.

### 2. La voz en español se atascaba o leía mal los tiempos
**Síntoma:** con `"12.3 segundos"` algunos motores TTS se quedaban callados o lo leían raro.
**Solución:** formatear con coma decimal (`"12,3"`), elegir explícitamente una voz `es-ES` y
esperar al evento `voiceschanged` porque en Android la lista de voces se carga tarde.

### 3. Un solo paso contaba como dos vueltas
**Síntoma:** al cruzar la puerta, el RSSI rebota (multipath, giro del dron) y cruza el umbral varias veces.
**Solución (v0.2):** pasar de un umbral único a **histéresis entrada/salida**, más un **retardo de
salida** y un **tiempo mínimo de vuelta**. El tiempo se toma en el pico, no en el cruce.

### 4. Margen de señal muy pequeño en las primeras pruebas
**Síntoma:** suelo ~920 y picos ~1090 cuentas, con el umbral en 1070: cualquier variación hacía fallar la detección.
**Mejoras:** filtro de media móvil, osciloscopio en la web para ver la señal en directo y
autoescala del gráfico (con escala fija 0–4095 la pasada casi no se veía).

### 5. Abrir la web en un segundo móvil borraba la calibración
**Causa (sketch original):** al conectar, cada cliente enviaba los valores por defecto de sus sliders.
**Solución (v0.3):** el ESP32 envía su configuración al conectar y es la fuente de verdad; además se guarda en NVS.

### 6. La web se quedaba "muerta" al bloquear la pantalla
**Causa:** el WebSocket se cierra al suspender el navegador y no había reconexión.
**Solución:** reconexión automática con backoff e indicador ● de conexión.

### 7. Un carácter extraño ("º") en la página
Había un carácter suelto tras `</script>` dentro del HTML embebido en `PROGMEM`, difícil de ver en un string de 500 líneas. Mover la web a archivos
propios en LittleFS hace que estos errores se vean en el editor y en los diffs.

### 8. Página en blanco tras flashear
**Causa:** se subió el firmware pero no el sistema de archivos.
**Solución:** `pio run -t uploadfs`. El firmware muestra un mensaje explicándolo si falta `index.html`.

### 9. Identificar el pin RSSI y alimentar las placas
**Problema:** la placa del monitor no está documentada.
**Solución:** con el multímetro se localizó el **pin 6** del módulo receptor, cuya tensión varía con la señal:
**≈ 0,38 V** con el dron apagado o lejos. Cada placa se alimenta por **su propio USB**, y se une la masa con un
cable soldado al blindaje del módulo. Sin masa común, la lectura del ADC flota.

### 10. El receptor se calentaba
**Síntoma:** el módulo receptor de 5.8 GHz se calienta en uso continuo dentro de la caja cerrada.
**Solución:** un **ventilador** en la caja del prototipo. Es un requisito para la futura caja compacta:
ventilación o disipador sobre el blindaje del módulo.
