// HTTP API server for OSSM Lite.
//
// Note for future developers: When HTTP API routes change, also update the
// OpenAPI specification in handleOpenAPI() to keep it accurate.
//
// Routes:
// - GET  /                    welcome page (unauthenticated)
// - GET  /status              machine status (unauthenticated, read-only)
// - GET  /openapi.json        OpenAPI specification (unauthenticated)
// - POST /start/strokeengine  start stroke engine mode (authenticated)
// - POST /start/streaming     start streaming mode (authenticated)
// - PUT  /speed               set speed 0-100 (authenticated, motion states)
// - PUT  /position/min        set min position 0-100 (authenticated, motion states)
// - PUT  /position/max        set max position 0-100 (authenticated, motion states)
// - PUT  /pattern             set pattern index (authenticated, stroke engine)
//
// Motion routes mirror the BLE command semantics (see
// services/communication/command.hpp) and require a Bearer API key.

#include "http_server.h"

#include <ArduinoJson.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include <cmath>
#include <random>

#include "ossm/state/ble.h"
#include "ossm/state/menu.h"
#include "ossm/state/settings.h"
#include "ossm/state/state.h"
#include "services/encoder.h"
#include "services/led.h"
#include "services/tasks.h"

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

static bool isInStreamingMode() {
    return stateMachine != nullptr && stateMachine->is("streaming.idle"_s);
}

static bool isInStrokeEngineMode() {
    return stateMachine != nullptr &&
           (stateMachine->is("strokeEngine.idle"_s) ||
            stateMachine->is("strokeEngine.pattern"_s));
}

// Speed/position updates are only safe while a motion mode is active
static bool isInMotionMode() {
    return isInStreamingMode() || isInStrokeEngineMode();
}

static bool isStreamingActive() {
    return stateMachine != nullptr &&
           (stateMachine->is("streaming"_s) ||
            stateMachine->is("streaming.idle"_s) ||
            stateMachine->is("streaming.preflight"_s));
}

static bool isStrokeEngineActive() {
    return stateMachine != nullptr &&
           (stateMachine->is("strokeEngine"_s) ||
            stateMachine->is("strokeEngine.idle"_s) ||
            stateMachine->is("strokeEngine.pattern"_s) ||
            stateMachine->is("strokeEngine.preflight"_s));
}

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

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<size_t> dis(0, charsetSize - 1);

    String apiKey;
    apiKey.reserve(ApiKeyLength);
    for (size_t i = 0; i < ApiKeyLength; i++) {
        apiKey += charset[dis(gen)];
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
static const char ROOT_PAGE[] PROGMEM = R"html(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="dark">
<title>OSSM Lite</title>
<style>
:root{--bg:#0a0e17;--card:#121828;--line:#222d45;--text:#e9edf6;--muted:#8d97ae;--a1:#6c8cff;--a2:#b06cff;--ok:#34d399;--warn:#fbbf24;--err:#f87171}
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:system-ui,-apple-system,"Segoe UI",Roboto,Arial,sans-serif;color:var(--text);min-height:100vh;padding:28px 16px 40px;background:radial-gradient(1100px 520px at 85% -10%,rgba(108,140,255,.16),transparent 60%),radial-gradient(900px 480px at -10% 110%,rgba(176,108,255,.12),transparent 55%),var(--bg)}
.wrap{max-width:760px;margin:0 auto}
header{display:flex;justify-content:space-between;align-items:flex-end;gap:16px;margin-bottom:22px}
h1{font-size:1.7rem;letter-spacing:-.02em}
h1 em{font-style:normal;background:linear-gradient(90deg,var(--a1),var(--a2));-webkit-background-clip:text;background-clip:text;color:transparent}
.sub{color:var(--muted);font-size:.85rem;margin-top:3px}
.live{display:flex;align-items:center;gap:7px;font-size:.78rem;color:var(--muted);white-space:nowrap}
.dot{width:9px;height:9px;border-radius:50%;background:var(--ok);animation:pulse 2s infinite}
.live.off .dot{background:var(--err);animation:none}
@keyframes pulse{0%{box-shadow:0 0 0 0 rgba(52,211,153,.45)}70%{box-shadow:0 0 0 9px rgba(52,211,153,0)}100%{box-shadow:0 0 0 0 rgba(52,211,153,0)}}
.card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:18px 20px;box-shadow:0 10px 30px rgba(0,0,0,.25)}
.status{display:flex;justify-content:space-between;align-items:center;gap:14px;flex-wrap:wrap}
.badge{display:inline-flex;align-items:center;gap:8px;font-weight:600;font-size:.95rem;padding:7px 14px;border-radius:999px;border:1px solid}
.badge.ok{color:var(--ok);border-color:rgba(52,211,153,.35);background:rgba(52,211,153,.08)}
.badge.warn{color:var(--warn);border-color:rgba(251,191,36,.35);background:rgba(251,191,36,.08)}
.badge.err{color:var(--err);border-color:rgba(248,113,113,.35);background:rgba(248,113,113,.08)}
.badge.idle{color:var(--a1);border-color:rgba(108,140,255,.35);background:rgba(108,140,255,.08)}
.state-raw{font-family:ui-monospace,Consolas,monospace;font-size:.75rem;color:var(--muted)}
.desc{color:var(--muted);font-size:.88rem;margin-top:10px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px;margin:14px 0}
.tile{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px 16px}
.k{font-size:.72rem;text-transform:uppercase;letter-spacing:.08em;color:var(--muted)}
.v{font-size:1.45rem;font-weight:600;margin-top:5px;font-variant-numeric:tabular-nums}
.v small{font-size:.8rem;color:var(--muted);font-weight:400}
.bar{height:6px;border-radius:3px;background:#1a2338;margin-top:10px;overflow:hidden}
.bar i{display:block;height:100%;border-radius:3px;background:linear-gradient(90deg,var(--a1),var(--a2));width:0%;transition:width .5s ease}
.range{position:relative;height:10px;border-radius:5px;background:#1a2338;margin:14px 0 8px}
.range i{position:absolute;top:0;height:100%;border-radius:5px;background:linear-gradient(90deg,var(--a1),var(--a2));transition:left .5s ease,width .5s ease}
.range-labels{display:flex;justify-content:space-between;font-size:.8rem;color:var(--muted);font-variant-numeric:tabular-nums}
footer{margin-top:20px;display:flex;justify-content:space-between;gap:12px;flex-wrap:wrap;color:var(--muted);font-size:.8rem}
footer a{color:var(--a1);text-decoration:none}
footer a:hover{text-decoration:underline}
@media(max-width:520px){h1{font-size:1.35rem}.v{font-size:1.2rem}}
</style>
</head>
<body>
<div class="wrap">
<header>
<div><h1>OSSM <em>Lite</em></h1><div class="sub">HTTP control API &middot; live machine status</div></div>
<div class="live" id="live"><span class="dot"></span><span id="liveTxt">Live</span></div>
</header>
<section class="card">
<div class="status"><span class="badge idle" id="badge">Connecting&hellip;</span><span class="state-raw" id="raw"></span></div>
<div class="desc" id="desc">Fetching machine status&hellip;</div>
</section>
<div class="grid">
<div class="tile"><div class="k">Speed</div><div class="v"><span id="speed">-</span><small> %</small></div><div class="bar"><i id="speedBar"></i></div></div>
<div class="tile"><div class="k">Sensation</div><div class="v"><span id="sens">-</span><small> %</small></div><div class="bar"><i id="sensBar"></i></div></div>
<div class="tile"><div class="k">Pattern</div><div class="v" style="font-size:1.05rem;line-height:1.4" id="pattern">-</div></div>
<div class="tile"><div class="k">Stroke</div><div class="v"><span id="stroke">-</span><small> %</small></div></div>
</div>
<section class="card">
<div class="k">Position range</div>
<div class="range"><i id="rangeBar"></i></div>
<div class="range-labels"><span>min <b id="min">-</b>%</span><span>max <b id="max">-</b>%</span></div>
</section>
<footer>
<span>Uptime <span id="up">-</span> &middot; motion endpoints require an API key</span>
<span><a href="/openapi.json">OpenAPI spec</a> &middot; <a href="/status">raw JSON</a></span>
</footer>
</div>
<script>
const PATTERNS=["Simple Stroke","Teasing Pounding","Robo Stroke","Half'n Half","Half'n Out","Deeper","Stop'n Go","Insist","Progressive Stroke","Knot","Slap","Random Stroke","Point Stroke"];
const STATES={
"idle":["Starting","Booting up...","warn"],
"homing":["Homing","Calibrating the rail...","warn"],
"homing.run":["Homing","Calibrating the rail...","warn"],
"measure.run":["Measuring","Measuring stroke length...","warn"],
"menu":["Menu","Browsing the menu.","idle"],
"menu.idle":["Ready","Idle in menu - start a mode from the device or the API.","idle"],
"streaming":["Streaming","Streaming mode active.","ok"],
"streaming.idle":["Streaming","Streaming mode active - accepting position targets.","ok"],
"streaming.preflight":["Preflight","Running safety checks before streaming...","warn"],
"strokeEngine":["Stroke engine","Starting stroke engine...","ok"],
"strokeEngine.idle":["Stroke engine","Pattern playback active.","ok"],
"strokeEngine.pattern":["Stroke engine","Pattern selection.","ok"],
"strokeEngine.preflight":["Preflight","Running safety checks before playback...","warn"],
"advancedPenetration":["Advanced","Advanced penetration mode.","ok"],
"advancedPenetration.idle":["Advanced","Advanced penetration mode active.","ok"],
"advancedPenetration.preflight":["Preflight","Running safety checks...","warn"],
"advancedPenetration.presets":["Presets","Preset selection.","ok"],
"error":["Error","Machine reported an error.","err"],
"error.idle":["Error","Homing failed - check motor power and wiring, then restart.","err"],
"error.help":["Error help","Press the button again to restart.","err"],
"wifi.idle":["WiFi setup","Configuration portal active.","warn"],
"update.idle":["Update","Firmware update in progress.","warn"],
"help.idle":["Help","Showing help.","idle"]
};
const $=id=>document.getElementById(id);
function fmtUp(ms){const s=Math.floor(ms/1000),h=Math.floor(s/3600),m=Math.floor(s%3600/60);return (h?h+"h ":"")+m+"m "+(s%60)+"s";}
function render(s){
const info=STATES[s.state]||[s.state,"","warn"];
const b=$("badge");b.textContent=info[0];b.className="badge "+info[2];
$("raw").textContent=s.state;
$("desc").textContent=info[1];
$("speed").textContent=Math.round(s.speed);
$("speedBar").style.width=Math.max(0,Math.min(100,s.speed))+"%";
$("sens").textContent=Math.round(s.sensation);
$("sensBar").style.width=Math.max(0,Math.min(100,s.sensation))+"%";
$("pattern").textContent=PATTERNS[s.pattern]||("#"+s.pattern);
$("stroke").textContent=Math.round(s.stroke);
const mn=Math.max(0,Math.min(100,s.minPosition)),mx=Math.max(mn,Math.min(100,s.maxPosition));
$("min").textContent=Math.round(mn);$("max").textContent=Math.round(mx);
const r=$("rangeBar");r.style.left=mn+"%";r.style.width=(mx-mn)+"%";
$("up").textContent=fmtUp(s.timestamp);
}
function live(on){$("live").className="live"+(on?"":" off");$("liveTxt").textContent=on?"Live":"Reconnecting...";}
async function tick(){
try{const r=await fetch("/status",{cache:"no-store"});if(!r.ok)throw 0;render(await r.json());live(true);}
catch(e){live(false);}
}
tick();setInterval(tick,2000);
</script>
</body>
</html>
)html";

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
    sendJson(200, doc);
}

// Mirror BLE startStrokeEngine()/startStreaming(): return to menu, select the
// mode, then press. Only attempt this from states where the event sequence is
// safe (ButtonPress has other meanings in e.g. error.idle or homing).
static bool enterMode(Menu mode) {
    if (stateMachine == nullptr) {
        return false;
    }
    if (!stateMachine->is("menu.idle"_s)) {
        stateMachine->process_event(LongPress{});
    }
    if (!stateMachine->is("menu.idle"_s)) {
        return false;
    }
    menuState.currentOption = mode;
    settings.speedBLE = 0.0;
    stateMachine->process_event(ButtonPress{});
    return true;
}

void handleStartStrokeEngine() {
    if (!isStrokeEngineActive()) {
        enterMode(Menu::StrokeEngine);
    }
    if (isStrokeEngineActive()) {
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
    if (!isStreamingActive()) {
        enterMode(Menu::Streaming);
    }
    if (isStreamingActive()) {
        JsonDocument doc;
        doc["success"] = true;
        doc["state"] = currentStateName();
        sendJson(200, doc);
    } else {
        sendError(400, "Bad Request",
                  "Cannot start streaming from current state");
    }
}

void handleSetSpeed() {
    if (!isInMotionMode()) {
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
    bleState.lastSpeedCommandWasFromBLE = true;
    settings.speedBLE = value;
    pulseForCommunication();

    JsonDocument doc;
    doc["success"] = true;
    doc["speed"] = value;
    sendJson(200, doc);
}

void handleSetMinPosition() {
    if (!isInMotionMode()) {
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
    if (!isInMotionMode()) {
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
    if (!isInStrokeEngineMode()) {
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

// ---------------------------------------------------------------------------
// OpenAPI specification (keep in sync with the routes above)
// ---------------------------------------------------------------------------

static const char OPENAPI_SPEC[] PROGMEM = R"json({
"openapi":"3.0.3",
"info":{"title":"OSSM Lite HTTP API","version":"1.0.0","description":"HTTP control API mirroring the OSSM Lite BLE interface. Motion endpoints require a Bearer API key and are only accepted while the machine is in an appropriate state."},
"servers":[{"url":"/"}],
"components":{
"securitySchemes":{"bearerAuth":{"type":"http","scheme":"bearer","description":"10-character device API key (character set ABCDEFGHJKLMNPQRSTUVWXYZ23456789-!$), generated on first boot"}},
"schemas":{
"Status":{"type":"object","properties":{"timestamp":{"type":"integer","description":"Milliseconds since boot"},"state":{"type":"string","description":"State machine state, e.g. menu.idle, streaming.idle, strokeEngine.idle, error.idle"},"speed":{"type":"number"},"minPosition":{"type":"number"},"maxPosition":{"type":"number"},"depth":{"type":"number","description":"Alias of maxPosition (BLE compatibility)"},"stroke":{"type":"number"},"sensation":{"type":"number"},"buffer":{"type":"number"},"pattern":{"type":"integer"}}},
"Error":{"type":"object","properties":{"error":{"type":"string"},"message":{"type":"string"},"state":{"type":"string"}}},
"PercentBody":{"type":"object","required":["value"],"properties":{"value":{"type":"number","minimum":0,"maximum":100}}}
},
"requestBodies":{"Percent":{"required":true,"content":{"text/plain":{"schema":{"type":"number","minimum":0,"maximum":100}},"application/json":{"schema":{"$ref":"#/components/schemas/PercentBody"}}}}},
"responses":{
"BadRequest":{"description":"Invalid parameter or machine not in an appropriate state","content":{"application/json":{"schema":{"$ref":"#/components/schemas/Error"}}}},
"Unauthorized":{"description":"Missing or invalid API key","content":{"application/json":{"schema":{"$ref":"#/components/schemas/Error"}}}}
}
},
"paths":{
"/":{"get":{"summary":"Status dashboard","description":"Self-contained HTML page showing live machine status (polls /status).","security":[],"responses":{"200":{"description":"HTML dashboard","content":{"text/html":{"schema":{"type":"string"}}}}}}},
"/status":{"get":{"summary":"Machine status (read-only)","security":[],"responses":{"200":{"description":"Current machine state","content":{"application/json":{"schema":{"$ref":"#/components/schemas/Status"}}}}}}},
"/openapi.json":{"get":{"summary":"This OpenAPI specification","security":[],"responses":{"200":{"description":"OpenAPI 3.0 document","content":{"application/json":{"schema":{"type":"object"}}}}}}},
"/start/strokeengine":{"post":{"summary":"Start stroke engine pattern playback","description":"Mirrors BLE go:strokeEngine. Returns 400 if the machine cannot enter the mode (e.g. homing or error state).","security":[{"bearerAuth":[]}],"responses":{"200":{"description":"Stroke engine mode active","content":{"application/json":{"schema":{"type":"object","properties":{"success":{"type":"boolean"},"state":{"type":"string"}}}}}},"400":{"$ref":"#/components/responses/BadRequest"},"401":{"$ref":"#/components/responses/Unauthorized"}}}},
"/start/streaming":{"post":{"summary":"Start streaming mode","description":"Mirrors BLE go:streaming. Returns 400 if the machine cannot enter the mode (e.g. homing or error state).","security":[{"bearerAuth":[]}],"responses":{"200":{"description":"Streaming mode active","content":{"application/json":{"schema":{"type":"object","properties":{"success":{"type":"boolean"},"state":{"type":"string"}}}}}},"400":{"$ref":"#/components/responses/BadRequest"},"401":{"$ref":"#/components/responses/Unauthorized"}}}},
"/speed":{"put":{"summary":"Set machine speed (0-100)","description":"Only accepted in streaming.idle or strokeEngine.idle/pattern states.","security":[{"bearerAuth":[]}],"requestBody":{"$ref":"#/components/requestBodies/Percent"},"responses":{"200":{"description":"Speed applied","content":{"application/json":{"schema":{"type":"object","properties":{"success":{"type":"boolean"},"speed":{"type":"number"}}}}}},"400":{"$ref":"#/components/responses/BadRequest"},"401":{"$ref":"#/components/responses/Unauthorized"}}}},
"/position/min":{"put":{"summary":"Set minimum position (0-100)","description":"Only accepted in streaming.idle or strokeEngine.idle/pattern states. Clamped below max position.","security":[{"bearerAuth":[]}],"requestBody":{"$ref":"#/components/requestBodies/Percent"},"responses":{"200":{"description":"Minimum position applied","content":{"application/json":{"schema":{"type":"object","properties":{"success":{"type":"boolean"},"minPosition":{"type":"number"}}}}}},"400":{"$ref":"#/components/responses/BadRequest"},"401":{"$ref":"#/components/responses/Unauthorized"}}}},
"/position/max":{"put":{"summary":"Set maximum position (0-100)","description":"Only accepted in streaming.idle or strokeEngine.idle/pattern states. Clamped above min position.","security":[{"bearerAuth":[]}],"requestBody":{"$ref":"#/components/requestBodies/Percent"},"responses":{"200":{"description":"Maximum position applied","content":{"application/json":{"schema":{"type":"object","properties":{"success":{"type":"boolean"},"maxPosition":{"type":"number"}}}}}},"400":{"$ref":"#/components/responses/BadRequest"},"401":{"$ref":"#/components/responses/Unauthorized"}}}},
"/pattern":{"put":{"summary":"Set stroke engine pattern","description":"Only accepted in strokeEngine.idle/pattern states. Indices: 0 SimpleStroke, 1 TeasingPounding, 2 RoboStroke, 3 HalfnHalf, 4 HalfnOut, 5 Deeper, 6 StopNGo, 7 Insist, 8 ProgressiveStroke, 9 Knot, 10 Slap, 11 RandomStroke, 12 PointStroke.","security":[{"bearerAuth":[]}],"requestBody":{"required":true,"content":{"text/plain":{"schema":{"type":"integer","minimum":0,"maximum":12}},"application/json":{"schema":{"type":"object","required":["value"],"properties":{"value":{"type":"integer","minimum":0,"maximum":12}}}}}},"responses":{"200":{"description":"Pattern applied","content":{"application/json":{"schema":{"type":"object","properties":{"success":{"type":"boolean"},"pattern":{"type":"integer"}}}}}},"400":{"$ref":"#/components/responses/BadRequest"},"401":{"$ref":"#/components/responses/Unauthorized"}}}}
}
})json";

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

    // Authenticated motion routes
    httpServer.on("/start/strokeengine", HTTP_POST, withAuth(handleStartStrokeEngine));
    httpServer.on("/start/streaming", HTTP_POST, withAuth(handleStartStreaming));
    httpServer.on("/speed", HTTP_PUT, withAuth(handleSetSpeed));
    httpServer.on("/position/min", HTTP_PUT, withAuth(handleSetMinPosition));
    httpServer.on("/position/max", HTTP_PUT, withAuth(handleSetMaxPosition));
    httpServer.on("/pattern", HTTP_PUT, withAuth(handleSetPattern));

    httpServer.onNotFound([]() {
        sendError(404, "Not Found", "Unknown route: " + httpServer.uri());
    });

    xTaskCreatePinnedToCore(httpServerTask, "httpServer",
                            8 * configMINIMAL_STACK_SIZE, nullptr,
                            tskIDLE_PRIORITY + 2, nullptr,
                            Tasks::operationTaskCore);
    httpServerInitialized = true;
}

