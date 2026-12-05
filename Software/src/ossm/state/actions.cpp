#include "actions.h"

#include "ossm/advanced_penetration/advanced_penetration.h"
#include "ossm/calibration/calibration.h"
#include "ossm/homing/homing.h"
#include "ossm/menu/menu.h"
#include "ossm/pages/error.h"
#include "ossm/pages/hello.h"
#include "ossm/pages/preflight.h"
#include "ossm/pages/wifi.h"
#include "ossm/pages/wifi_info.h"
#include "ossm/pattern_controls/pattern_controls.h"
#include "ossm/play_controls/play_controls.h"
#include "ossm/state/menu.h"
#include "ossm/state/settings.h"
#include "ossm/streaming/streaming.h"
#include "ossm/stroke_engine/stroke_engine.h"
#include "services/encoder.h"
#include "services/UserConfig.h"
#include "services/stepper.h"
#include "services/wm.h"
#include "ui.h"

void ossmDrawHello() { pages::drawHello(); }

void ossmDrawMenu() { menu::drawMenu(); }

void ossmStartHoming() {
    homing::clearHoming();
    homing::startHoming();
}

void ossmReverseRail() {
    UserConfig::reverseDirection();
}

void ossmDrawPlayControls() {
    play_controls::drawPlayControls();
}

void ossmStartStreaming() {
    streaming::startStreaming();
}

void ossmDrawPatternControls() {
    pattern_controls::drawPatternControls();
}

void ossmDrawStopping() {
    stroke_engine::drawStopping();
}

void ossmStartHaltAtMin() {
    stroke_engine::startHaltAtMin();
}

void ossmDrawPreflight() { pages::drawPreflight(); }

void ossmDrawUserCalibration() {
    user_calibration::drawUserCalibration();
}

void ossmConfirmUserCalibration() {
    user_calibration::onConfirm();
}

void ossmCancelUserCalibration() {
    user_calibration::onCancel();
}

void ossmResetSettingsStrokeEngine() {
    settings.speed = 0;
    settings.speedBLE = 0;
    settings.minPosition = 0;
    settings.maxPosition = 20;
    settings.stroke = 20;
    settings.sensation = 50;
    settings.playControl = ui::PlayControls::MAX_POSITION;

    // Prepare the encoder
    encoder.setBoundaries(0, 100, false);
    encoder.setAcceleration(10);
    encoder.setEncoderValue(settings.maxPosition);
}
void ossmResetSettingsStreaming() {
    settings.speed = 0;
    settings.minPosition = 40;
    settings.maxPosition = 60;
    settings.stroke = 20;
    settings.sensation = 50;
    settings.buffer = 100;

    // Prepare the encoder
    encoder.setBoundaries(0, 100, false);
    encoder.setAcceleration(10);
    encoder.setEncoderValue(settings.maxPosition);
}

void ossmAdvancedClick() {
    advanced_penetration::advancedClick();
}

void ossmIncrementControlStrokeEngine() {
    settings.playControl = static_cast<ui::PlayControls>((int(settings.playControl) + 1) % 3);
    switch (settings.playControl) {
        case ui::PlayControls::MIN_POSITION:
            encoder.setEncoderValue(settings.minPosition);
            break;
        case ui::PlayControls::MAX_POSITION:
            encoder.setEncoderValue(settings.maxPosition);
            break;
        case ui::PlayControls::SENSATION:
            encoder.setEncoderValue(settings.sensation);
            break;
        default:
            break;
    }
}

void ossmIncrementControlStreaming() {
    settings.playControl = static_cast<ui::PlayControls>((int(settings.playControl) + 1) % 4);
    switch (settings.playControl) {
        case ui::PlayControls::MIN_POSITION:
            encoder.setEncoderValue(settings.minPosition);
            break;
        case ui::PlayControls::MAX_POSITION:
            encoder.setEncoderValue(settings.maxPosition);
            break;
        case ui::PlayControls::SENSATION:
            encoder.setEncoderValue(settings.sensation);
            break;
        case ui::PlayControls::BUFFER:
            encoder.setEncoderValue(settings.buffer);
            break;
    }
};

void ossmStartAdvancedPenetration() {
    advanced_penetration::startAdvancedPenetration();
}

void ossmStartStrokeEngine() {
    stroke_engine::startStrokeEngine();
}
void ossmEmergencyStop() {
    stepper->forceStop();
    stepper->disableOutputs();
    ossmSetNotHomed();
}

void ossmDrawWiFi() { pages::drawWiFi(); }

void ossmDrawWiFiInfo() { pages::drawWiFiInfo(); }

void ossmDrawError() { pages::drawError(); }

void ossmSetFirstHomed() {
    calibration.isFirstHomed = false;
}

void ossmSetHomed() {
    calibration.isHomed = true;
    ossmSetFirstHomed();
}

void ossmSetNotHomed() {
    if(UserConfig::getReHome()) {
        calibration.isHomed = false;
    }
}

void ossmResetWiFi() { wm.resetSettings(); }

void ossmDisconnectWiFi() {
    ESP_LOGI("WiFi", "Disconnecting WiFi and clearing saved network");
    wm.resetSettings();  // This clears the saved credentials
    WiFi.disconnect(true, true);  // true, true = save persistent, wipe flash
    ESP_LOGI("WiFi", "WiFi disconnected and credentials cleared");
}

void ossmEnterModeMenu() {
    menuState.context = MenuContextMode;
    menuState.currentOption = Menu::StrokeEngine;  // Default to first mode
    ESP_LOGI("Menu", "Entering Mode menu");
}

void ossmEnterSettingsMenu() {
    menuState.context = MenuContextSettings;
    // Set default based on WiFi connection state
    if (WiFi.status() == WL_CONNECTED) {
        menuState.currentOption = Menu::WiFiInfo;
    } else {
        menuState.currentOption = Menu::WiFiSetup;
    }
    ESP_LOGI("Menu", "Entering Settings menu");
}

void ossmReturnToSettingsMenu() {
    menuState.context = MenuContextSettings;
    ESP_LOGI("Menu", "Returning to Settings menu");
}

void ossmReturnToRootMenu() {
    menuState.context = MenuContextRoot;
    menuState.currentOption = Menu::RootMode;
    ESP_LOGI("Menu", "Returning to Root menu");
}

void ossmFactoryReset() { pages::runFactoryReset(); }

void ossmRestart() { ESP.restart(); }
