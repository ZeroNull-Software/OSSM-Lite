#ifndef OSSM_COMMUNICATION_COMMAND_HPP
#define OSSM_COMMUNICATION_COMMAND_HPP

// #include <queue>
#include <regex>

#include "ossm/state/comms.h"
#include "ossm/state/settings.h"
#include "ossm/state/state.h"
#include "queue.h"
#include "services/encoder.h"
#include "services/led.h"
#include "validation.hpp"

static const std::regex commandRegex(
    R"(go:(strokeEngine|streaming|advancedPenetration|menu)|set:(max|min|speed|stroke|depth|sensation|buffer|pattern):(\d|\.)+|set:wifi:[^|]+\|.+|stream:(\d|\.)+:\d+)");

/** Handler class for characteristic actions */
class CharacteristicCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        std::string cmd = pCharacteristic->getValue();
        if (!std::regex_match(cmd, commandRegex)) {
            ESP_LOGD("NIMBLE_COMMAND", "Invalid command: %s", cmd.c_str());
            pCharacteristic->setValue("fail:" + String(cmd.c_str()));
            return;
        }
        messageQueue.push(String(cmd.c_str()));
        pulseForCommunication();
    }

    void onStatus(NimBLECharacteristic* pCharacteristic, int code) override {
        ESP_LOGV("NIMBLE_COMMAND",
                 "Notification/Indication return code: %d, %s", code,
                 NimBLEUtils::returnCodeToString(code));
    }
} inline chrCallbacks;

inline NimBLECharacteristic* initCommandCharacteristic(NimBLEService* pService, NimBLEUUID uuid) {
    NimBLECharacteristic* pChar = pService->createCharacteristic(uuid, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE_NR);
    pChar->setCallbacks(&chrCallbacks);
    return pChar;
}

NimBLECharacteristic* initCharacteristic(NimBLEService* pService, std::string uuid, NimBLECharacteristicCallbacks* callbacks) {
    NimBLECharacteristic* pChar = pService->createCharacteristic(uuid, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    pChar->setCallbacks(callbacks);
    return pChar;
}

class SpeedCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        // Speed only means something while a play mode owns the machine.
        // Reject elsewhere and restore the live value so reads stay truthful.
        if (!comms_validation::inPlayMode()) {
            ESP_LOGW("NIMBLE", "Speed write rejected outside a play mode");
            pCharacteristic->setValue(String(settings.speed));
            return;
        }
        float value = std::stof(pCharacteristic->getValue());
        commsState.lastSpeedCommandWasRemote = true;
        settings.speedRemote = constrain(value, 0.0, 100.0);
        pulseForCommunication();
    }
    void onRead(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        pCharacteristic->setValue(String(settings.speed));
    }
} inline speedCallbacks;

class MaxDepthCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        if (!comms_validation::inPlayMode()) {
            ESP_LOGW("NIMBLE", "Max depth write rejected outside a play mode");
            pCharacteristic->setValue(String(settings.maxPosition));
            return;
        }
        float value = std::stof(pCharacteristic->getValue());
        settings.maxPosition = constrain(value, 0.0, 100.0);
        if (settings.maxPosition < settings.minPosition) {
            settings.maxPosition = constrain(settings.minPosition + 1.0, 0.0, 100.0);
        }
        settings.playControl = ui::PlayControls::MAX_POSITION;
        encoder.setEncoderValue(settings.maxPosition);
        pulseForCommunication();
    }
    void onRead(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        pCharacteristic->setValue(String(settings.maxPosition));
    }
} inline maxDepthCallbacks;

class MinDepthCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        if (!comms_validation::inPlayMode()) {
            ESP_LOGW("NIMBLE", "Min depth write rejected outside a play mode");
            pCharacteristic->setValue(String(settings.minPosition));
            return;
        }
        float value = std::stof(pCharacteristic->getValue());
        settings.minPosition = constrain(value, 0.0, 100.0);
        if (settings.maxPosition < settings.minPosition) {
            settings.minPosition = constrain(settings.maxPosition - 1.0, 0.0, 100.0);
        }
        settings.playControl = ui::PlayControls::MIN_POSITION;
        encoder.setEncoderValue(settings.minPosition);
        pulseForCommunication();
    }
    void onRead(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        pCharacteristic->setValue(String(settings.minPosition));
    }
} inline minDepthCallbacks;

class SensationCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        if (!comms_validation::inPlayMode()) {
            ESP_LOGW("NIMBLE", "Sensation write rejected outside a play mode");
            pCharacteristic->setValue(String(settings.sensation));
            return;
        }
        float value = std::stof(pCharacteristic->getValue());
        settings.sensation = constrain(value, 0.0, 100.0);
        settings.playControl = ui::PlayControls::SENSATION;
        encoder.setEncoderValue(settings.sensation);
        pulseForCommunication();
    }
    void onRead(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        pCharacteristic->setValue(String(settings.sensation));
    }
} inline sensationCallbacks;

class StrokeEnginePatternCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        // Pattern selection only applies to the Stroke Engine; enter the mode
        // explicitly (go:strokeEngine) first. No mode-switching side effect.
        if (!comms_validation::inStrokeEngine()) {
            ESP_LOGW("NIMBLE", "Pattern write rejected outside Stroke Engine mode");
            pCharacteristic->setValue(String((int)settings.pattern));
            return;
        }
        int value = std::stoi(pCharacteristic->getValue());
        settings.pattern = static_cast<StrokePatterns>((int)value % (int)StrokePatterns::Count);
        pulseForCommunication();
    }
    void onRead(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        // Reads are always allowed and side-effect free.
        pCharacteristic->setValue(String((int)settings.pattern));
    }
} inline strokeEnginePatternCallbacks;

class OffsetCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        pCharacteristic->setValue(String(settings.buffer));
    }
} inline offsetCallbacks;

NimBLECharacteristic* initOffsetCharacteristic(NimBLEService* pService, std::string uuid) {
    NimBLECharacteristic* pChar = pService->createCharacteristic(uuid, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    pChar->setCallbacks(&offsetCallbacks);
    return pChar;
}

class StreamCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        // Motion targets only make sense while the streaming task is running;
        // enter the mode explicitly (go:streaming) first. No mode-switching
        // side effect, and no queueing of targets that would go stale.
        if (!comms_validation::inStreamingIdle()) {
            ESP_LOGW("NIMBLE", "Stream write rejected outside streaming.idle");
            pCharacteristic->setValue("fail:not_streaming");
            return;
        }
        String cmd = pCharacteristic->getValue();
        uint8_t split = cmd.indexOf(':');
        float pos = constrain(cmd.substring(0,split).toFloat(), 0.0, 100.0);
        uint16_t time = cmd.substring(split+1).toInt();
        ESP_LOGI("STREAM", "Move to: %f in %d", pos, time);
        targetQueue.push({pos,time,std::chrono::steady_clock::now(), 0});
        pCharacteristic->setValue(String("Ready"));
        pulseForCommunication();
    }

    void onRead(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        // Reads are always allowed and side-effect free. Report the outcome
        // of the last write ("Ready" or "fail:not_streaming") so rejections
        // stay visible.
        if (pCharacteristic->getValue().size() == 0) {
            pCharacteristic->setValue(String("Ready"));
        }
    }

    void onStatus(NimBLECharacteristic* pCharacteristic, int code) override {
        ESP_LOGV("NIMBLE_COMMAND", "Notification/Indication return code: %d, %s", code, NimBLEUtils::returnCodeToString(code));
    }
} inline streamCallbacks;

#endif  // OSSM_COMMUNICATION_COMMAND_HPP
