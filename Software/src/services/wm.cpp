#include "wm.h"

#include <ArduinoJson.h>
#include "UserConfig.h"
#include "WiFi.h"
#include "esp_log.h"
#include "esp_wifi.h"

WiFiManager wm;

void initWM() {
    WiFi.useStaticBuffers(true);
    WiFi.setAutoReconnect(false);
    esp_wifi_set_ps(WIFI_PS_MAX_MODEM);

    // The captive portal is for WiFi setup only: no OTA firmware update UI
    // (the firmware ships a single factory app, see min_spiffs.csv).
    wm.setShowInfoUpdate(false);
    const char* portalMenu[] = {"wifi", "info", "exit"};
    wm.setMenu(portalMenu, 3);

    // WiFiManager hard-wires its splash/menu page and OTA upload routes
    // (the /update page and the /u upload endpoint) into its portal server.
    // This callback runs right after the server is created but before those
    // routes are registered, and WebServer dispatches to the first matching
    // handler, so registering replacements here shadows them entirely.
    wm.setWebServerCallback([]() {
        // Skip the splash/menu page: go straight to the "connect to network"
        // page. The absolute URL also covers OS captive-portal probes, which
        // arrive with their own Host header (e.g. captive.apple.com) and
        // would otherwise never reach the device IP.
        wm.server->on("/", HTTP_ANY, []() {
            wm.server->sendHeader(
                "Location", "http://" + WiFi.softAPIP().toString() + "/wifi",
                true);
            // Empty body means no Content-Length, so close the socket
            // ourselves (same pattern as WiFiManager's captivePortal()).
            wm.server->send(302, "text/plain", "");
            wm.server->client().stop();
        });
        wm.server->on("/update", HTTP_ANY, []() {
            wm.server->send(404, "text/plain", "Not found");
        });
        wm.server->on("/u", HTTP_ANY, []() {
            wm.server->send(404, "text/plain", "Not found");
        });
    });

    wm.setSaveConfigCallback([]() {
        ESP_LOGI("WM", "WiFi credentials saved to NVS");
    });

    WiFi.begin();
    ESP_LOGI("WM", "WiFi initialization complete, status: %d", WiFi.status());
}

bool connectWiFi(const String& ssid, const String& password) {
    if (ssid.length() == 0) {
        ESP_LOGW("WM", "No SSID found");
        return false;
    }

    ESP_LOGI("WM", "Attempting to connect to WiFi: %s", ssid.c_str());

    // Disconnect if already connected
    if (WiFi.status() == WL_CONNECTED) {
        WiFi.disconnect();
        delay(100);
    }

    // Begin connection
    WiFi.begin(ssid.c_str(), password.c_str());

    // Wait for connection (timeout after 10 seconds)
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        attempts++;
        ESP_LOGD("WM", "Connecting... attempt %d/20", attempts);
    }

    if (WiFi.status() == WL_CONNECTED) {
        ESP_LOGI("WM", "Connected to WiFi. IP: %s", WiFi.localIP().toString().c_str());
        return true;
    } else {
        ESP_LOGW("WM", "Failed to connect to WiFi. Status: %d", WiFi.status());
        return false;
    }
}

String getWiFiStatus() {
    JsonDocument doc;
    
    bool connected = (WiFi.status() == WL_CONNECTED);
    doc["connected"] = connected;

    if (connected) {
        doc["ssid"] = WiFi.SSID();
        doc["ip"] = WiFi.localIP().toString();
        doc["rssi"] = WiFi.RSSI();
    }

    String output;
    serializeJson(doc, output);
    return output;
}
