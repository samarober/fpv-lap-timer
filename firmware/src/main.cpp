// FPV Lap Timer — firmware de nodo único (ESP32 + receptor 5.8 GHz).
//
// Arquitectura (ver docs/architecture.md):
//
//   [tarea sampler, core 1, 250 Hz]           [loop() / async_tcp]
//   ADC GPIO34 → media móvil → LapDetector ──queue──► WebSocket → navegador
//                     │                                  ▲
//                     └── atomic latestRssi ─────────────┘ (telemetría 16 Hz)
//
// La tarea de muestreo no toca la red: así el timing no depende del WiFi y el
// día que se separe en dos nodos (ESP-NOW) sólo cambia el transporte.

#include <Arduino.h>
#include <AsyncTCP.h>
#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <WiFi.h>

#include <atomic>

#include "LapDetector.h"
#include "RssiFilter.h"
#include "config.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "Usando secrets.example.h: copia include/secrets.example.h a include/secrets.h"
#include "secrets.example.h"
#endif

// ---------------------------------------------------------------------------
// Estado compartido entre tareas
// ---------------------------------------------------------------------------
static portMUX_TYPE configMux = portMUX_INITIALIZER_UNLOCKED;
static DetectorConfig sharedConfig;          // protegido por configMux
static std::atomic<bool> configDirty{false};  // sampler debe recargar config
static std::atomic<bool> resetRequested{false};
static std::atomic<uint16_t> latestRssi{0};
static std::atomic<uint16_t> heatNumber{1};

static QueueHandle_t passQueue;  // PassEvent: sampler → loop

static AsyncWebServer server(80);
static AsyncWebSocket ws("/ws");
static Preferences prefs;
static std::atomic<uint32_t> settingsChangedAt{0};  // escrito desde async_tcp
static std::atomic<bool> settingsPending{false};

// ---------------------------------------------------------------------------
// Configuración persistente (NVS)
// ---------------------------------------------------------------------------
static DetectorConfig loadConfig() {
  DetectorConfig c;
  prefs.begin("laptimer", true);
  c.enterThreshold = prefs.getUShort("enter", cfg::DEFAULT_ENTER_THRESHOLD);
  c.exitThreshold = prefs.getUShort("exit", cfg::DEFAULT_EXIT_THRESHOLD);
  c.minLapMs = prefs.getULong("minLap", cfg::DEFAULT_MIN_LAP_MS);
  c.exitDelayMs = prefs.getULong("exitDelay", cfg::DEFAULT_EXIT_DELAY_MS);
  prefs.end();
  return c;
}

static void saveConfig(const DetectorConfig& c) {
  prefs.begin("laptimer", false);
  prefs.putUShort("enter", c.enterThreshold);
  prefs.putUShort("exit", c.exitThreshold);
  prefs.putULong("minLap", c.minLapMs);
  prefs.putULong("exitDelay", c.exitDelayMs);
  prefs.end();
}

static DetectorConfig getConfig() {
  portENTER_CRITICAL(&configMux);
  DetectorConfig c = sharedConfig;
  portEXIT_CRITICAL(&configMux);
  return c;
}

static void setConfig(const DetectorConfig& c) {
  portENTER_CRITICAL(&configMux);
  sharedConfig = c;
  portEXIT_CRITICAL(&configMux);
  configDirty = true;
}

// ---------------------------------------------------------------------------
// Tarea de muestreo + detección (tiempo real "blando", sin red)
// ---------------------------------------------------------------------------
static void samplerTask(void*) {
  MovingAverage<cfg::FILTER_SAMPLES> filter;
  filter.prime(analogRead(cfg::RSSI_PIN));

  LapDetector detector;
  detector.setConfig(getConfig());

  TickType_t lastWake = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(cfg::SAMPLE_PERIOD_MS));

    if (configDirty.exchange(false)) detector.setConfig(getConfig());
    if (resetRequested.exchange(false)) detector.reset();

    const uint32_t now = millis();
    const uint16_t raw = analogRead(cfg::RSSI_PIN);
    const uint16_t rssi = filter.push(raw);
    latestRssi = rssi;

#if RSSI_SERIAL_LOG
    Serial.printf("%lu,%u,%u\n", (unsigned long)now, raw, rssi);
#endif

    PassEvent ev;
    if (detector.update(rssi, now, ev)) {
      xQueueSend(passQueue, &ev, 0);  // si la cola está llena, se pierde (no bloquea)
    }
  }
}

// ---------------------------------------------------------------------------
// Protocolo WebSocket (ver docs/websocket-protocol.md)
// ---------------------------------------------------------------------------
static String configJson() {
  const DetectorConfig c = getConfig();
  JsonDocument doc;
  doc["type"] = "config";
  doc["enter"] = c.enterThreshold;
  doc["exit"] = c.exitThreshold;
  doc["minLap"] = c.minLapMs;
  doc["exitDelay"] = c.exitDelayMs;
  doc["heat"] = heatNumber.load();
  String out;
  serializeJson(doc, out);
  return out;
}

static void broadcastHeat(bool clearAll) {
  char buf[64];
  snprintf(buf, sizeof(buf), "{\"type\":\"heat\",\"heat\":%u,\"clear\":%s}",
           heatNumber.load(), clearAll ? "true" : "false");
  ws.textAll(buf);
}

static void handleConfigMessage(JsonObjectConst msg) {
  DetectorConfig c = getConfig();
  if (msg["enter"].is<uint16_t>()) c.enterThreshold = msg["enter"];
  if (msg["exit"].is<uint16_t>()) c.exitThreshold = msg["exit"];
  if (msg["minLap"].is<uint32_t>()) c.minLapMs = msg["minLap"];
  if (msg["exitDelay"].is<uint32_t>()) c.exitDelayMs = msg["exitDelay"];

  // Validación en el servidor: nunca confiar en el cliente.
  c.enterThreshold = constrain(c.enterThreshold, cfg::RSSI_MIN + 1, cfg::RSSI_MAX);
  if (c.exitThreshold >= c.enterThreshold) c.exitThreshold = c.enterThreshold - 1;
  c.minLapMs = constrain(c.minLapMs, cfg::MIN_LAP_MS_MIN, cfg::MIN_LAP_MS_MAX);
  c.exitDelayMs = min(c.exitDelayMs, cfg::EXIT_DELAY_MS_MAX);

  setConfig(c);
  settingsPending = true;
  settingsChangedAt = millis();
  ws.textAll(configJson());  // sincroniza todos los móviles conectados
}

static void onWsEvent(AsyncWebSocket*, AsyncWebSocketClient* client,
                      AwsEventType type, void* arg, uint8_t* data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    client->text(configJson());  // el cliente se inicializa con el estado real
    return;
  }
  if (type != WS_EVT_DATA) return;

  // Sólo mensajes de texto completos en un único frame (los nuestros son cortos).
  auto* info = static_cast<AwsFrameInfo*>(arg);
  if (!info->final || info->index != 0 || info->len != len || info->opcode != WS_TEXT) return;

  JsonDocument doc;
  if (deserializeJson(doc, data, len)) return;  // JSON inválido: ignorar
  const char* action = doc["action"] | "";

  if (strcmp(action, "config") == 0) {
    handleConfigMessage(doc.as<JsonObjectConst>());
  } else if (strcmp(action, "next_heat") == 0) {
    heatNumber++;
    resetRequested = true;
    broadcastHeat(false);
  } else if (strcmp(action, "reset_all") == 0) {
    heatNumber = 1;
    resetRequested = true;
    broadcastHeat(true);
  }
}

static void sendPassEvent(const PassEvent& ev) {
  char buf[128];
  if (ev.type == PassType::Start) {
    snprintf(buf, sizeof(buf), "{\"type\":\"start\",\"peak\":%u}", ev.peakRssi);
  } else {
    snprintf(buf, sizeof(buf), "{\"type\":\"lap\",\"lap\":%u,\"ms\":%lu,\"peak\":%u}",
             ev.lapNumber, (unsigned long)ev.lapMs, ev.peakRssi);
  }
  ws.textAll(buf);
  Serial.println(buf);
}

// ---------------------------------------------------------------------------
// Setup / loop
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);

  analogReadResolution(12);
  analogSetPinAttenuation(cfg::RSSI_PIN, cfg::RSSI_ADC_ATTEN);

  setConfig(loadConfig());
  passQueue = xQueueCreate(8, sizeof(PassEvent));

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  Serial.printf("AP \"%s\" → http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());

  const bool fsOk = LittleFS.begin(false);
  if (fsOk && LittleFS.exists("/index.html")) {
    server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
  } else {
    // Error típico: flashear el firmware y olvidar subir la web.
    server.on("/", HTTP_GET, [](AsyncWebServerRequest* r) {
      r->send(500, "text/plain",
              "Interfaz web no encontrada en LittleFS.\n"
              "Ejecuta: pio run -t uploadfs");
    });
  }

  ws.onEvent(onWsEvent);
  server.addHandler(&ws);
  server.begin();

  // Core 1 (el WiFi corre en el core 0), prioridad por encima de loop().
  xTaskCreatePinnedToCore(samplerTask, "sampler", 4096, nullptr, 3, nullptr, 1);
}

void loop() {
  static uint32_t lastTelemetry = 0;
  const uint32_t now = millis();

  PassEvent ev;
  while (xQueueReceive(passQueue, &ev, 0) == pdTRUE) sendPassEvent(ev);

  if (now - lastTelemetry >= cfg::TELEMETRY_PERIOD_MS) {
    lastTelemetry = now;
    // availableForWriteAll(): si un móvil va lento, se salta un frame de
    // telemetría en vez de llenar su cola (los eventos de vuelta sí se envían).
    if (ws.count() > 0 && ws.availableForWriteAll()) {
      char buf[40];
      snprintf(buf, sizeof(buf), "{\"type\":\"rssi\",\"v\":%u}", latestRssi.load());
      ws.textAll(buf);
    }
  }

  if (settingsPending && now - settingsChangedAt >= cfg::SETTINGS_SAVE_DELAY_MS) {
    settingsPending = false;
    saveConfig(getConfig());  // escritura agrupada: no gastar flash al arrastrar sliders
  }

  ws.cleanupClients();
  delay(5);
}
