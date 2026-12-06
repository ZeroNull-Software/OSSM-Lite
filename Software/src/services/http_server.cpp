// HTTP API server for OSSM Lite.
//
// Note for future developers: When HTTP API routes change, also update the
// OpenAPI specification in data/http/openapi.json to keep it accurate.
//
// Routes:
// - GET  /                          welcome page (unauthenticated)
// - GET  /status                    machine status (unauthenticated, read-only)
// - GET  /openapi.json              OpenAPI specification (unauthenticated)
// - POST /stop                      emergency stop, return to menu (authenticated, ANY state)
// - POST /start/strokeengine        start stroke engine mode (authenticated)
// - POST /start/streaming           start streaming mode (authenticated)
// - POST /start/advancedpenetration start advanced penetration mode (authenticated)
// - PUT  /speed                     set speed 0-100 (authenticated, play modes)
// - PUT  /position/min              set min position 0-100 (authenticated, play modes)
// - PUT  /position/max              set max position 0-100 (authenticated, play modes)
// - PUT  /sensation                 set sensation 0-100 (authenticated, play modes)
// - PUT  /buffer                    set latency buffer 0-100 (authenticated, streaming)
// - PUT  /pattern                   set pattern index (authenticated, stroke engine)
// - POST /stream                    queue a position target (authenticated, streaming.idle)
//
// Motion routes mirror the BLE command semantics and share the same per-state
// validity gates (services/communication/validation.hpp). Reads are always
// available; /stop is accepted in any state. All write routes require a
// Bearer API key.

#include "http_server.h"

#include <ArduinoJson.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include <chrono>
#include <cmath>

#include "esp_random.h"

#include "communication/queue.h"
#include "communication/validation.hpp"
#include "generated/openapi_spec_json.h"
#include "generated/root_page_html.h"
#include "MenuItems.h"
#include "ossm/state/comms.h"
#include "ossm/state/settings.h"
#include "ossm/state/state.h"
#include "services/encoder.h"
#include "services/led.h"
#include "services/tasks.h"
#include "services/UserConfig.h"

namespace sml = boost::sml;
using namespace sml;

// Global HTTP server instance
static WebServer httpServer(80);

// NVS namespace/key for API key storage (Preferences handles NVS init/commit)
static const char* NvsNamespace = "http_api";
static const char* ApiKeyKey = "api_key";
static const size_t ApiKeyLength = 10;

static const char* TAG = "HTTP_SERVER";

static bool httpServerInitialized = false;
static Preferences apiKeyPrefs;
static String cachedApiKey;

// ---------------------------------------------------------------------------
// State helpers
// ---------------------------------------------------------------------------

static String currentStateName() {
    String name;
    if (stateMachine != nullptr) {
        stateMachine->visit_current_states(
            [&name](auto state) { name = state.c_str(); });
    }
    return name;
}

// Per-state validity gates are shared with BLE (comms_validation namespace) so
// both interfaces accept writes in exactly the same states.

// ---------------------------------------------------------------------------
// Response helpers
// ---------------------------------------------------------------------------

static void sendJson(int code, const JsonDocument& doc) {
    String body;
    serializeJson(doc, body);
    httpServer.send(code, "application/json", body);
}

static void sendError(int code, const char* error, const String& message) {
    JsonDocument doc;
    doc["error"] = error;
    doc["message"] = message;
    doc["state"] = currentStateName();
    sendJson(code, doc);
}

// ---------------------------------------------------------------------------
// Authentication middleware
// ---------------------------------------------------------------------------

static bool authenticateRequest() {
    String authHeader = httpServer.header("Authorization");
    if (authHeader.startsWith("Bearer ")) {
        return validateApiKey(authHeader.substring(7));
    }
    return false;
}

static void handleAuthRequired() {
    sendError(401, "Unauthorized",
              "Valid API key required (Authorization: Bearer <key>)");
}

// Wrap a route handler so it only runs for authenticated requests
static WebServer::THandlerFunction withAuth(WebServer::THandlerFunction handler) {
    return [handler]() {
        if (!authenticateRequest()) {
            handleAuthRequired();
            return;
        }
        handler();
    };
}

// ---------------------------------------------------------------------------
// Request body parsing
// ---------------------------------------------------------------------------

static bool parseStrictFloat(const String& str, float& value) {
    if (str.isEmpty()) {
        return false;
    }
    char* end = nullptr;
    value = strtof(str.c_str(), &end);
    return end != str.c_str() && *end == '\0' && std::isfinite(value);
}

// Accepts a bare number (text/plain), a JSON object {"value": n}, or a form
// field value=n. Also handles curl's default `-d "50"` (urlencoded bare
// number, which WebServer parses as a valueless argument).
static bool parseNumericBody(float& value) {
    String body = httpServer.arg("plain");
    body.trim();
    if (!body.isEmpty()) {
        if (body.startsWith("{")) {
            JsonDocument doc;
            if (deserializeJson(doc, body) != DeserializationError::Ok) {
                return false;
            }
            JsonVariant variant = doc["value"];
            if (!variant.is<float>()) {
                return false;
            }
            value = variant.as<float>();
            return std::isfinite(value);
        }
        return parseStrictFloat(body, value);
    }
    if (httpServer.hasArg("value")) {
        return parseStrictFloat(httpServer.arg("value"), value);
    }
    if (httpServer.args() == 1 && httpServer.arg(0).isEmpty()) {
        return parseStrictFloat(httpServer.argName(0), value);
    }
    return false;
}

static bool parsePercentBody(float& value) {
    return parseNumericBody(value) && value >= 0.0f && value <= 100.0f;
}

// ---------------------------------------------------------------------------
// API key management (persisted in NVS via Preferences, like UserConfig)
// ---------------------------------------------------------------------------

String generateRandomApiKey() {
    // Restricted character set to avoid confusing characters (no I, O, 0, 1)
    const char charset[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789-!$";
    const size_t charsetSize = sizeof(charset) - 1;

    // Use the ESP32 hardware RNG directly. std::random_device is
    // deterministic on this toolchain (it returns the same sequence on
    // every construction, so each rotation yielded an identical key), and
    // a std::mt19937 would overflow the small buttonTask stack when the key
    // is rotated from Settings > API Key. esp_random() is stack-light and
    // truly random while WiFi/BLE are enabled. The modulo bias here is
    // negligible (~1e-8) for a 35-character alphabet.
    String apiKey;
    apiKey.reserve(ApiKeyLength);
    for (size_t i = 0; i < ApiKeyLength; i++) {
        apiKey += charset[esp_random() % charsetSize];
    }
    return apiKey;
}

void initApiKeyStorage() {
    if (!apiKeyPrefs.begin(NvsNamespace, false)) {
        ESP_LOGE(TAG, "Failed to open NVS namespace %s", NvsNamespace);
        return;
    }
    String key = apiKeyPrefs.getString(ApiKeyKey, "");
    if (key.length() == ApiKeyLength) {
        cachedApiKey = key;
    } else {
        // No valid key stored - generate one on first boot
        key = generateRandomApiKey();
        if (apiKeyPrefs.putString(ApiKeyKey, key) == ApiKeyLength) {
            cachedApiKey = key;
            // Logged so the key can be retrieved from the serial console
            ESP_LOGI(TAG, "Generated new HTTP API key: %s", key.c_str());
        } else {
            ESP_LOGE(TAG, "Failed to store API key");
        }
    }
    apiKeyPrefs.end();
}

String getStoredApiKey() {
    if (!cachedApiKey.isEmpty()) {
        return cachedApiKey;
    }
    if (apiKeyPrefs.begin(NvsNamespace, true)) {
        cachedApiKey = apiKeyPrefs.getString(ApiKeyKey, "");
        apiKeyPrefs.end();
    } else {
        ESP_LOGE(TAG, "Failed to open NVS namespace %s", NvsNamespace);
    }
    return cachedApiKey;
}

bool validateApiKey(const String& token) {
    String storedKey = getStoredApiKey();
    return !storedKey.isEmpty() && token == storedKey;
}

void rotateApiKey() {
    String newKey = generateRandomApiKey();
    if (!apiKeyPrefs.begin(NvsNamespace, false)) {
        ESP_LOGE(TAG, "Failed to open NVS namespace %s", NvsNamespace);
        return;
    }
    size_t written = apiKeyPrefs.putString(ApiKeyKey, newKey);
    apiKeyPrefs.end();
    if (written == ApiKeyLength) {
        cachedApiKey = newKey;
        ESP_LOGI(TAG, "API key rotated: %s", newKey.c_str());
    } else {
        ESP_LOGE(TAG, "Failed to store new API key");
    }
}

// ---------------------------------------------------------------------------
// Route handlers
// ---------------------------------------------------------------------------

// Self-contained dashboard: inline CSS/JS, no external assets. The page
// polls /status every 2s and renders the live machine state.
// ROOT_PAGE lives in data/http/index.html and is embedded into the
// generated header included above by pre_build_script.py on each build.

void handleRoot() {
    httpServer.send_P(200, "text/html", ROOT_PAGE);
}

void handleStatus() {
    // Same fields as the BLE state characteristic (OSSM::getCurrentState),
    // built from the global state singletons.
    JsonDocument doc;
    doc["timestamp"] = (unsigned long)millis();
    doc["state"] = currentStateName();
    doc["speed"] = settings.speed;
    doc["minPosition"] = settings.minPosition;
    doc["maxPosition"] = settings.maxPosition;
    doc["depth"] = settings.maxPosition;
    doc["stroke"] = settings.stroke;
    doc["sensation"] = settings.sensation;
    doc["buffer"] = settings.buffer;
    doc["pattern"] = static_cast<int>(settings.pattern);
    // Bluetooth device name as advertised over BLE (and whether BLE is on).
    doc["deviceName"] = UserConfig::getDeviceName().c_str();
    doc["bluetoothEnabled"] = UserConfig::getBluetoothEnabled();
    sendJson(200, doc);
}

// Mirror BLE go:<mode>: return to the menu (emergency-stopping any active
// mode), then fire the mode's explicit entry event. ReturnToMenu is the
// dedicated event for returning — LongPress would reset WiFi from wifi.idle
// or cancel calibration. The GoTo<Mode> events act only in the root menu and
// carry no shared state, so they cannot race the menu draw task.
static bool enterMode(Menu mode) {
    if (stateMachine == nullptr) {
        return false;
    }
    if (!stateMachine->is("menu.idle"_s)) {
        stateMachine->process_event(ReturnToMenu{});
    }
    if (!stateMachine->is("menu.idle"_s)) {
        return false;
    }
    settings.speedRemote = 0.0;
    switch (mode) {
        case Menu::StrokeEngine:
            stateMachine->process_event(GoToStrokeEngine{});
            break;
        case Menu::Streaming:
            stateMachine->process_event(GoToStreaming{});
            break;
        case Menu::AdvancedPenetration:
            stateMachine->process_event(GoToAdvancedPenetration{});
            break;
        default:
            return false;
    }
    return true;
}

// Emergency stop, mirroring BLE go:menu: accepted in ANY state. States with
// nothing to stop (e.g. the menu or error screen) simply ignore the event.
void handleStop() {
    if (stateMachine != nullptr) {
        stateMachine->process_event(ReturnToMenu{});
    }
    JsonDocument doc;
    doc["success"] = true;
    doc["state"] = currentStateName();
    sendJson(200, doc);
}

void handleStartStrokeEngine() {
    if (!comms_validation::inStrokeEngine()) {
        enterMode(Menu::StrokeEngine);
    }
    if (comms_validation::inStrokeEngine()) {
        JsonDocument doc;
        doc["success"] = true;
        doc["state"] = currentStateName();
        sendJson(200, doc);
    } else {
        sendError(400, "Bad Request",
                  "Cannot start stroke engine from current state");
    }
}

void handleStartStreaming() {
    if (!comms_validation::inStreaming()) {
        enterMode(Menu::Streaming);
    }
    if (comms_validation::inStreaming()) {
        JsonDocument doc;
        doc["success"] = true;
        doc["state"] = currentStateName();
        sendJson(200, doc);
    } else {
        sendError(400, "Bad Request",
                  "Cannot start streaming from current state");
    }
}

void handleStartAdvancedPenetration() {
    if (!comms_validation::inAdvancedPenetration()) {
        enterMode(Menu::AdvancedPenetration);
    }
    if (comms_validation::inAdvancedPenetration()) {
        JsonDocument doc;
        doc["success"] = true;
        doc["state"] = currentStateName();
        sendJson(200, doc);
    } else {
        sendError(400, "Bad Request",
                  "Cannot start advanced penetration from current state");
    }
}

void handleSetSpeed() {
    if (!comms_validation::inPlayMode()) {
        sendError(400, "Bad Request",
                  "Speed can only be changed in streaming or stroke engine mode");
        return;
    }
    float value;
    if (!parsePercentBody(value)) {
        sendError(400, "Bad Request", "Body must be a number between 0 and 100");
        return;
    }
    // Mirror BLE SpeedCallbacks: trusted remote speed bypasses knob smoothing
    commsState.lastSpeedCommandWasRemote = true;
    settings.speedRemote = value;
    pulseForCommunication();

    JsonDocument doc;
    doc["success"] = true;
    doc["speed"] = value;
    sendJson(200, doc);
}

void handleSetMinPosition() {
    if (!comms_validation::inPlayMode()) {
        sendError(400, "Bad Request",
                  "Position can only be changed in streaming or stroke engine mode");
        return;
    }
    float value;
    if (!parsePercentBody(value)) {
        sendError(400, "Bad Request", "Body must be a number between 0 and 100");
        return;
    }
    // Mirror BLE MinDepthCallbacks: clamp below max position
    settings.minPosition = value;
    if (settings.maxPosition < settings.minPosition) {
        settings.minPosition =
            constrain(settings.maxPosition - 1.0f, 0.0f, 100.0f);
    }
    settings.stroke = settings.maxPosition - settings.minPosition;
    settings.playControl = ui::PlayControls::MIN_POSITION;
    encoder.setEncoderValue(settings.minPosition);
    pulseForCommunication();

    JsonDocument doc;
    doc["success"] = true;
    doc["minPosition"] = settings.minPosition;
    sendJson(200, doc);
}

void handleSetMaxPosition() {
    if (!comms_validation::inPlayMode()) {
        sendError(400, "Bad Request",
                  "Position can only be changed in streaming or stroke engine mode");
        return;
    }
    float value;
    if (!parsePercentBody(value)) {
        sendError(400, "Bad Request", "Body must be a number between 0 and 100");
        return;
    }
    // Mirror BLE MaxDepthCallbacks: clamp above min position
    settings.maxPosition = value;
    if (settings.maxPosition < settings.minPosition) {
        settings.maxPosition =
            constrain(settings.minPosition + 1.0f, 0.0f, 100.0f);
    }
    settings.stroke = settings.maxPosition - settings.minPosition;
    settings.playControl = ui::PlayControls::MAX_POSITION;
    encoder.setEncoderValue(settings.maxPosition);
    pulseForCommunication();

    JsonDocument doc;
    doc["success"] = true;
    doc["maxPosition"] = settings.maxPosition;
    sendJson(200, doc);
}

void handleSetPattern() {
    if (!comms_validation::inStrokeEngine()) {
        sendError(400, "Bad Request",
                  "Pattern can only be changed in stroke engine mode");
        return;
    }
    float value;
    if (!parseNumericBody(value) || value != std::floor(value) ||
        value < 0.0f || value >= static_cast<float>(StrokePatterns::Count)) {
        sendError(400, "Bad Request",
                  "Body must be an integer pattern index (0-" +
                      String(static_cast<int>(StrokePatterns::Count) - 1) + ")");
        return;
    }
    settings.pattern = static_cast<StrokePatterns>(static_cast<int>(value));
    pulseForCommunication();

    JsonDocument doc;
    doc["success"] = true;
    doc["pattern"] = static_cast<int>(value);
    sendJson(200, doc);
}

void handleSetSensation() {
    if (!comms_validation::inPlayMode()) {
        sendError(400, "Bad Request",
                  "Sensation can only be changed in streaming or stroke engine mode");
        return;
    }
    float value;
    if (!parsePercentBody(value)) {
        sendError(400, "Bad Request", "Body must be a number between 0 and 100");
        return;
    }
    // Mirror BLE SensationCallbacks / set:sensation
    settings.sensation = value;
    settings.playControl = ui::PlayControls::SENSATION;
    encoder.setEncoderValue(settings.sensation);
    pulseForCommunication();

    JsonDocument doc;
    doc["success"] = true;
    doc["sensation"] = value;
    sendJson(200, doc);
}

void handleSetBuffer() {
    // The latency buffer is only consumed by the streaming task.
    if (!comms_validation::inStreaming()) {
        sendError(400, "Bad Request",
                  "Buffer can only be changed in streaming mode");
        return;
    }
    float value;
    if (!parsePercentBody(value)) {
        sendError(400, "Bad Request", "Body must be a number between 0 and 100");
        return;
    }
    // Mirror BLE set:buffer
    settings.buffer = value;
    settings.playControl = ui::PlayControls::BUFFER;
    encoder.setEncoderValue(settings.buffer);
    pulseForCommunication();

    JsonDocument doc;
    doc["success"] = true;
    doc["buffer"] = value;
    sendJson(200, doc);
}

void handleStream() {
    // Motion targets only make sense while the streaming task is consuming
    // the queue (mirrors BLE stream: / the Stream characteristic).
    if (!comms_validation::inStreamingIdle()) {
        sendError(400, "Bad Request",
                  "Stream targets are only accepted in streaming mode");
        return;
    }
    float position;
    float timeMs;
    String body = httpServer.arg("plain");
    body.trim();
    if (body.startsWith("{")) {
        // JSON form: {"position": 0-100, "time": milliseconds}
        JsonDocument doc;
        if (deserializeJson(doc, body) != DeserializationError::Ok ||
            !doc["position"].is<float>() || !doc["time"].is<float>()) {
            sendError(400, "Bad Request",
                      "Body must be {\"position\": 0-100, \"time\": ms}");
            return;
        }
        position = doc["position"].as<float>();
        timeMs = doc["time"].as<float>();
    } else {
        // Text form "POS:TIME", mirroring the BLE Stream characteristic
        int sep = body.indexOf(':');
        if (sep < 0 ||
            !parseStrictFloat(body.substring(0, sep), position) ||
            !parseStrictFloat(body.substring(sep + 1), timeMs)) {
            sendError(400, "Bad Request",
                      "Body must be {\"position\": 0-100, \"time\": ms} or POS:TIME");
            return;
        }
    }
    if (!(position >= 0.0f && position <= 100.0f) ||
        timeMs != std::floor(timeMs) || timeMs < 0.0f || timeMs > 65535.0f) {
        sendError(400, "Bad Request",
                  "position must be 0-100 and time an integer 0-65535 ms");
        return;
    }
    targetQueue.push({position, static_cast<uint16_t>(timeMs),
                      std::chrono::steady_clock::now(), 0});
    pulseForCommunication();

    JsonDocument doc;
    doc["success"] = true;
    doc["position"] = position;
    doc["time"] = static_cast<int>(timeMs);
    sendJson(200, doc);
}

// ---------------------------------------------------------------------------
// OpenAPI specification (source: data/http/openapi.json, embedded
// at build time; keep in sync with the routes above)
// ---------------------------------------------------------------------------

void handleOpenAPI() {
    httpServer.send_P(200, "application/json", OPENAPI_SPEC);
}

// ---------------------------------------------------------------------------
// Server task and initialization
// ---------------------------------------------------------------------------

static void httpServerTask(void* pvParameters) {
    ESP_LOGI(TAG, "Waiting for WiFi connection");
    while (WiFi.status() != WL_CONNECTED) {
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    ESP_LOGI(TAG, "HTTP API available at http://%s/",
             WiFi.localIP().toString().c_str());
    httpServer.begin();
    while (true) {
        httpServer.handleClient();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

bool isHttpServerInitialized() {
    return httpServerInitialized;
}

void initHttpServer() {
    if (httpServerInitialized) {
        return;
    }
    ESP_LOGI(TAG, "Initializing HTTP server");

    initApiKeyStorage();

    // Collect the Authorization header so Bearer tokens can be validated
    static const char* headerKeys[] = {"Authorization"};
    httpServer.collectHeaders(headerKeys, 1);

    // Unauthenticated read-only routes
    httpServer.on("/", HTTP_GET, handleRoot);
    httpServer.on("/status", HTTP_GET, handleStatus);
    httpServer.on("/openapi.json", HTTP_GET, handleOpenAPI);

    // Authenticated motion routes. /stop is accepted in any state; the rest
    // share the per-mode validity gates with BLE (comms_validation).
    httpServer.on("/stop", HTTP_POST, withAuth(handleStop));
    httpServer.on("/start/strokeengine", HTTP_POST, withAuth(handleStartStrokeEngine));
    httpServer.on("/start/streaming", HTTP_POST, withAuth(handleStartStreaming));
    httpServer.on("/start/advancedpenetration", HTTP_POST, withAuth(handleStartAdvancedPenetration));
    httpServer.on("/speed", HTTP_PUT, withAuth(handleSetSpeed));
    httpServer.on("/position/min", HTTP_PUT, withAuth(handleSetMinPosition));
    httpServer.on("/position/max", HTTP_PUT, withAuth(handleSetMaxPosition));
    httpServer.on("/sensation", HTTP_PUT, withAuth(handleSetSensation));
    httpServer.on("/buffer", HTTP_PUT, withAuth(handleSetBuffer));
    httpServer.on("/pattern", HTTP_PUT, withAuth(handleSetPattern));
    httpServer.on("/stream", HTTP_POST, withAuth(handleStream));

    httpServer.onNotFound([]() {
        sendError(404, "Not Found", "Unknown route: " + httpServer.uri());
    });

    xTaskCreatePinnedToCore(httpServerTask, "httpServer",
                            8 * configMINIMAL_STACK_SIZE, nullptr,
                            tskIDLE_PRIORITY + 2, nullptr,
                            Tasks::operationTaskCore);
    httpServerInitialized = true;
}

