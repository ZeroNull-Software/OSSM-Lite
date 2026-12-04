#include "comms.h"

#include <Arduino.h>

#include "esp_log.h"
#include "nimble.h"
#include "services/http_server.h"
#include "services/tasks.h"
#include "services/wm.h"

static volatile bool commsReady = false;
static bool commsStarted = false;

static void communicationServicesTask(void* pvParameters) {
    ESP_LOGD("COMMS", "Initializing communication services");
    initNimble();
    initWM();
    initHttpServer();
    commsReady = true;
    vTaskDelete(nullptr);
}

void startCommunicationServices() {
    if (commsStarted) {
        return;
    }
    commsStarted = true;
    // Same stack size, priority and core as the legacy menu-gated init
    // task: the BLE stack setup is stack-hungry and must not run on the
    // splash task itself.
    xTaskCreatePinnedToCore(communicationServicesTask, "initCommsTask",
                            32 * configMINIMAL_STACK_SIZE, nullptr,
                            configMAX_PRIORITIES - 1, nullptr,
                            Tasks::operationTaskCore);
}

bool communicationServicesReady() {
    return commsReady;
}