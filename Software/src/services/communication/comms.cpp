#include "comms.h"

#include <Arduino.h>

#include "constants/Version.h"
#include "esp_log.h"
#include "nimble.h"
#include "services/display.h"
#include "services/http_server.h"
#include "services/tasks.h"
#include "services/UserConfig.h"
#include "services/wm.h"
#include "Strings.h"
#include "ui.h"

static volatile bool commsReady = false;
static bool commsStarted = false;

/**
 * Update the centre status line of the boot banner while the communication
 * services come up. The banner itself (title, version, zeronull.io) is
 * static, so redrawing it with a new centre line is cheap and keeps the
 * splash screen informative during bring-up (same pattern as the homing
 * screen).
 */
static void showCommStatus(const char* centerText) {
    if (isDisplayAvailable() && xSemaphoreTake(displayMutex, 100) == pdTRUE) {
        ui::drawSplashBanner(display.getU8g2(), VERSION, centerText);
        refreshPage(true, true);
        xSemaphoreGive(displayMutex);
    }
}

static void communicationServicesTask(void* pvParameters) {
    ESP_LOGD("COMMS", "Initializing communication services");
    showCommStatus(ui::strings::startingUp);
    // BLE bring-up is gated by the persisted user flag (Settings menu >
    // Enable/Disable Bluetooth). When disabled, pServer stays null and
    // the BLE stack is never initialized.
    if (UserConfig::getBluetoothEnabled()) {
        initNimble();
    } else {
        ESP_LOGI("COMMS", "Bluetooth disabled by user setting, skipping BLE init");
    }
    showCommStatus(ui::strings::connectingToWiFi);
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