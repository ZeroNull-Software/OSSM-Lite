#include "nimble.h"

#include "constants/Version.h"
#include "command.hpp"
#include "command/commands.hpp"
#include "config.hpp"
#include "validation.hpp"
#include "fleshy.hpp"
#include "gpio.hpp"
#include "ossm/OSSM.h"
#include "ossm/advanced_penetration/advanced_penetration.h"
#include "patterns.hpp"
#include "services/led.h"
#include "services/tasks.h"
#include "services/UserConfig.h"
#include "state.hpp"
#include "wifi.hpp"

// Define the global variables
NimBLEServer* pServer = nullptr;

static long lostConnectionTime = 0;
static int speedOnLostConnection = 0;
// Duration for speed ramp to zero
static const unsigned long RAMP_DURATION_MS = 2000;  

double easeInOutSine(double t) {
    return 0.5 * (1 + sin(3.1415926 * (t - 0.5)));
}

/** Handler class for server actions */
class ServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
        ESP_LOGI("NIMBLE", "Client connected: %s", connInfo.getAddress().toString().c_str());
        ESP_LOGI("NIMBLE", "Connection count: %d", pServer->getConnectedCount());
        ble_gattc_exchange_mtu(connInfo.getConnHandle(), nullptr, nullptr);
        lostConnectionTime = 0;
    }

    void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override {
        ESP_LOGI("NIMBLE", "Client disconnected: %s, reason: %d", connInfo.getAddress().toString().c_str(), reason);
        ESP_LOGI("NIMBLE", "Connection count: %d", pServer->getConnectedCount());

        stateMachine->process_event(ReturnToMenu{});

        // Capture current speed when connection is lost
        speedOnLostConnection = settings.speed;
        ESP_LOGI("NIMBLE", "Speed on disconnect: %d", speedOnLostConnection);

        lostConnectionTime = millis();
    }

    void onMTUChange(uint16_t MTU, NimBLEConnInfo& connInfo) override {
        ESP_LOGD("NIMBLE", "MTU changed to: %d for connection: %s", MTU,
                 connInfo.getAddress().toString().c_str());
    }
} serverCallbacks;

void notifyValue(const char* uuid, String value) {
    NimBLEService* ossmService = pServer->getServiceByUUID(OSSM_SERVICE_UUID);
    NimBLECharacteristic* noteChar = ossmService->getCharacteristic(uuid);
    if (value != noteChar->getValue()) {
        ESP_LOGD("NIMBLE", "Notifying: %s", value.c_str());
        noteChar->setValue(value);
        noteChar->notify();
        pulseForCommunication();
    }
}

void nimbleLoop(void* pvParameters) {
    NimBLEServer* pServer = (NimBLEServer*)pvParameters;
    /** Loop here and send notifications to connected peers */

    String lastState = "";
    int lastConnCount = 0;
    int lastMessageTime = 0;
    while (true) {
        // Advertise whenever no client is connected, in ANY state: the device
        // is always discoverable under its configured name. Command validity
        // is enforced per-command instead (see validation.hpp).
        if (pServer->getConnectedCount() == 0) {
            if (!pServer->getAdvertising()->isAdvertising()) {
                pServer->startAdvertising();
                ESP_LOGI("NIMBLE",
                        "No connections and not advertising, restarting "
                        "advertising");
            }

            if (lostConnectionTime > 0) {
                // Skip ramp-down if speed was already zero when connection was
                // lost
                if (speedOnLostConnection <= 0) {
                    lostConnectionTime = 0;
                    continue;
                }

                unsigned long elapsed = millis() - lostConnectionTime;

                // Wait 1 second before starting easing
                if (elapsed < 1000) {
                    vTaskDelay(pdMS_TO_TICKS(50));
                    continue;
                }

                if (elapsed > 1000 + RAMP_DURATION_MS) {
                    ESP_LOGI(
                        "NIMBLE",
                        "Speed ramp duration exceeded, setting speed to 0");
                    lostConnectionTime = 0;
                    speedOnLostConnection = 0;
                    ossm->ble_click("set:speed:0");
                    continue;
                }

                // Calculate easing factor (0 to 1) over ramp duration
                double progress = constrain(
                    (elapsed - 1000) / (double)RAMP_DURATION_MS, 0.0, 1.0);
                double t = easeInOutSine(progress);

                // Ramp from current speed to zero
                int targetSpeed = (int)(speedOnLostConnection * (1.0 - t));
                ESP_LOGI("NIMBLE", "Target speed: %d (from %d, progress: %.2f)",
                         targetSpeed, speedOnLostConnection, progress);

                ossm->ble_click("set:speed:" + String(targetSpeed));

                // Stop processing when easing is complete
                if (t >= 1) {
                    lostConnectionTime = 0;
                    continue;
                }

                vTaskDelay(pdMS_TO_TICKS(50));
                continue;
            }

            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }

        int currentConnCount = pServer->getConnectedCount();

        // Clear last state when connection count changes
        if (currentConnCount != lastConnCount) {
            lastState = "";
            lastConnCount = currentConnCount;
        }

        NimBLEService* pSvc = pServer->getServiceByUUID(LEGACY_SERVICE_UUID);
        if (!pSvc) {
            lastState = "";
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        NimBLECharacteristic* pChr = pSvc->getCharacteristic(CHARACTERISTIC_STATE_UUID);
        if (!pChr) {
            lastState = "";
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        // mannage message queue
        while (!messageQueue.empty()) {
            String cmd = messageQueue.front();
            messageQueue.pop();
            // Mode gate: a command that changes machine behaviour only
            // executes in a state where it makes sense. go:menu (emergency
            // stop) is always allowed. Validate at execution time so queued
            // commands are judged against the state they run in.
            if (comms_validation::isCommandAllowed(
                    commandFromString(cmd).command)) {
                ossm->ble_click(cmd);
                pChr->setValue("ok:" + cmd);
            } else {
                ESP_LOGW("NIMBLE", "Command rejected in current state: %s",
                         cmd.c_str());
                pChr->setValue("fail:" + cmd);
            }

            // Trigger LED communication pulse for command processing
            pulseForCommunication();
            vTaskDelay(1);
        }

        int currentTime = millis();
        String fingerprint = ossm->getStateFingerprint();
        bool stateChanged = fingerprint != lastState;
        bool timeElapsed = (currentTime - lastMessageTime) > 1000;

        if (!stateChanged && !timeElapsed) {
            vTaskDelay(100);
            continue;
        }
        lastMessageTime = currentTime;
        lastState = fingerprint;

        String currentState = ossm->getCurrentState();
        if (stateChanged) {
            ESP_LOGD("NIMBLE", "State changed to: %s", currentState.c_str());
            pChr->setValue(currentState);
            pChr->notify();
            // Trigger LED communication pulse for state update

            notifyValue(SPEED_UUID, String(settings.speed));
            notifyValue(MAXDEP_UUID, String(settings.maxPosition));
            notifyValue(MINDEP_UUID, String(settings.minPosition));
            notifyValue(SENSAT_UUID, String(settings.sensation));
            notifyValue(SENPAT_UUID, String((int)settings.pattern));

            notifyValue(STATE_UUID, ossm->getCurrentStateName());
            pulseForCommunication();
        }

        lastState = fingerprint;
        vTaskDelay(1);
    }
}

void initNimble() {
    /** Initialize NimBLE and set the device name */
    NimBLEDevice::init(UserConfig::getDeviceName());
    NimBLEDevice::setMTU(512);

    NimBLEDevice::setSecurityAuth(BLE_SM_PAIR_AUTHREQ_SC);
    pServer = NimBLEDevice::createServer();
    pServer->setCallbacks(&serverCallbacks);
 
    // Create Service
    NimBLEService* ossmService = pServer->createService(OSSM_SERVICE_UUID);
    NimBLEService* lecacyService = pServer->createService(LEGACY_SERVICE_UUID);
    NimBLEService* infoService = pServer->createService(DEVICE_INFO_SERVICE_UUID);
    NimBLEService* fleshyService = pServer->createService(FLESHY_UUID);

    // OSSM Service Items
    advanced_penetration::initNimble(ossmService);
    initCharacteristic(ossmService, NimBLEUUID(HOMING_UUID),&homingTypeConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(LENGTH_UUID),&railLengthConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(REHOME_UUID),&ReHomeConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(INVERT_UUID), &directionConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(RENAME_UUID), &renameConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(GPIO_UUID), &gpioCallbacks);
    initWiFiConfigCharacteristic(ossmService, NimBLEUUID(WIFI_UUID));
    initCharacteristic(ossmService, NimBLEUUID(MACCEL_UUID),&maxAccelerationConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(MAXRPM_UUID),&motorRPMConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(STEPPR_UUID), &motorStepsConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(PULLEY_UUID), &pulleyTeethConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(BPITCH_UUID), &beltPitchConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(SENSOR_UUID), &sensorLimitConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(SPDCRV_UUID), &speedCurveConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(SPDHOM_UUID), &homingSpeedConfigCallbacks);

    //Shared OSSM Settings
    initCharacteristic(ossmService, NimBLEUUID(SPEED_UUID), &speedCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(MAXDEP_UUID), &maxDepthCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(MINDEP_UUID), &minDepthCallbacks);
    initOffsetCharacteristic(ossmService, NimBLEUUID(OFFSET_UUID));
    initCharacteristic(ossmService, NimBLEUUID(BUFFER_UUID), &latencyCompensationConfigCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(STREAM_UUID), &streamCallbacks);

    initStateCharacteristic(ossmService, NimBLEUUID(STATE_UUID));
    initCharacteristic(ossmService, NimBLEUUID(SENSAT_UUID), &sensationCallbacks);
    initCharacteristic(ossmService, NimBLEUUID(SENPAT_UUID), &strokeEnginePatternCallbacks);
    initSimplePatternCharacteristic(ossmService, NimBLEUUID(SENPTL_UUID));

    // Lecacy Service Items
    initCommandCharacteristic(lecacyService, NimBLEUUID(LEGACY_COMMAND_UUID));
    initStateCharacteristic(lecacyService, NimBLEUUID(CHARACTERISTIC_STATE_UUID));
    initCharacteristic(lecacyService, NimBLEUUID(SPEED_KNOB_UUID), &speedKnobConfigCallbacks);
    initCharacteristic(lecacyService, NimBLEUUID(BUFFER_UUID),&latencyCompensationConfigCallbacks);
    initPatternsCharacteristic(lecacyService, NimBLEUUID(PATTERN_UUID));
    initPatternDataCharacteristic(lecacyService, NimBLEUUID(PATTERN_DATA_UUID));

    //Device info Service Items
    NimBLECharacteristic* manufacturer = infoService->createCharacteristic(MANUFACTURER_NAME_UUID, NIMBLE_PROPERTY::READ);
    manufacturer->setValue(ui::strings::kinkyMakers);
    NimBLECharacteristic* model = infoService->createCharacteristic(MODEL_UUID, NIMBLE_PROPERTY::READ);
    model->setValue(ui::strings::deviceName);
    NimBLECharacteristic* version = infoService->createCharacteristic(FIRMWARE_VERSION_UUID, NIMBLE_PROPERTY::READ);
    version->setValue(VERSION);

    initFleshyCharacteristic(fleshyService);

    // Update advertising to include new services
    NimBLEAdvertising* advert = NimBLEDevice::getAdvertising();
    advert->setName(UserConfig::getDeviceName());
    advert->addServiceUUID(ossmService->getUUID());
    advert->addServiceUUID(lecacyService->getUUID());
    advert->addServiceUUID(infoService->getUUID());
    advert->addServiceUUID(fleshyService->getUUID());
    advert->enableScanResponse(true);
    advert->start();

    xTaskCreatePinnedToCore(
        nimbleLoop, "nimbleLoop", 5 * configMINIMAL_STACK_SIZE, pServer,
        configMAX_PRIORITIES - 1, nullptr, Tasks::stepperCore);
}
