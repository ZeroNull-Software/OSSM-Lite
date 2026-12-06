#ifndef OSSM_HTTP_SERVER_H
#define OSSM_HTTP_SERVER_H

#include <Arduino.h>

// Initialize the HTTP API server: API key storage, routes and the service
// task. Called once during startup (after WiFi manager initialization).
// The server starts accepting requests once WiFi is connected.
void initHttpServer();
bool isHttpServerInitialized();

// Route handlers (registered by initHttpServer)
void handleRoot();
void handleStatus();
void handleStop();
void handleStartStrokeEngine();
void handleStartStreaming();
void handleStartAdvancedPenetration();
void handleSetSpeed();
void handleSetMinPosition();
void handleSetMaxPosition();
void handleSetSensation();
void handleSetBuffer();
void handleSetPattern();
void handleStream();
void handleOpenAPI();

// API key management. Keys are 10 characters from the restricted character
// set ABCDEFGHJKLMNPQRSTUVWXYZ23456789-!$ and persist in NVS (namespace
// "http_api"). A key is generated on first boot and logged to serial.
// rotateApiKey() is intentionally not exposed over HTTP; it is triggered
// from the device's Settings > API Key page (double click).
String generateRandomApiKey();
void initApiKeyStorage();
bool validateApiKey(const String& token);
String getStoredApiKey();
void rotateApiKey();

#endif  // OSSM_HTTP_SERVER_H
