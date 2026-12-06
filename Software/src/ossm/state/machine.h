#ifndef OSSM_STATE_MACHINE_H
#define OSSM_STATE_MACHINE_H

#include "../Events.h"
#include "actions.h"
#include "boost/sml.hpp"
#include "guards.h"

namespace sml = boost::sml;

struct OSSMStateMachine {
    auto operator()() const {
        using namespace sml;
        using namespace actions;
        using namespace guards;

        return make_transition_table(
            // clang-format off
            *"idle"_s + done / drawHello = "hello"_s,

            // Splash screen. Once the static banner is drawn the hello task
            // samples the remote button: held means factory reset (clear
            // the UserConfig NVS namespace + restart, defaults are
            // re-written on boot); otherwise it starts the communication
            // services (BLE/WiFi/HTTP) and posts done once they are ready,
            // so the machine moves on to homing with the radios already
            // up. The long press transition covers the case where the
            // banner hold outlasts the OneButton long-press threshold
            // (~800 ms).
            "hello"_s + longPress / factoryReset = "restart"_s,
            "hello"_s + done = "homing"_s,

            "homing"_s / startHoming = "homing.run"_s,
            "homing.run"_s + error = "error"_s,
            // Emergency stop (e.g. BLE go:menu) works from anywhere, including
            // mid-homing/measuring. The homing task re-checks the state before
            // issuing further motion.
            "homing.run"_s + returnToMenu / emergencyStop = "menu"_s,
            "measure.run"_s + returnToMenu / emergencyStop = "menu"_s,
            "homing.run"_s + done[isFirstHomed] / startHoming = "measure.run"_s,
            "homing.run"_s + done[(isOption(Menu::AdvancedPenetration))] / setHomed = "advancedPenetration"_s,
            "homing.run"_s + done[(isOption(Menu::StrokeEngine))] / setHomed = "strokeEngine"_s,
            "homing.run"_s + done[(isOption(Menu::Streaming))] / setHomed = "streaming"_s,
            "homing.run"_s + done / setHomed = "menu"_s,

            "measure.run"_s + error = "error"_s,
            "measure.run"_s + done[(isStrokeTooShort)] = "error"_s,
            // Boot always passes through measure.run (isFirstHomed is true on a
            // fresh start), so this is the post-boot destination: drop the
            // user straight into the stroke engine instead of the main menu.
            // The menu is still reachable with the usual long-press from any
            // strokeEngine sub-state.
            "measure.run"_s + done / setHomed = "strokeEngine"_s,

            "menu"_s / (drawMenu) = "menu.idle"_s,

            // Root menu: the three play modes plus Settings. Returning from a
            // mode lands back here ("menu"_s above), at the root menu.
            "menu.idle"_s + buttonPress[(isOption(Menu::StrokeEngine))] = "strokeEngine"_s,
            "menu.idle"_s + buttonPress[(isOption(Menu::Streaming))] = "streaming"_s,
            "menu.idle"_s + buttonPress[(isOption(Menu::AdvancedPenetration))] = "advancedPenetration"_s,
            "menu.idle"_s + buttonPress[(isOption(Menu::Settings))] = "menu.settings"_s,
            "menu.idle"_s + doubleBoardPress / reverseRail = "menu.idle"_s,
            // Long press at the root menu is a no-op.

            // Remote mode entry (BLE go:<mode> / HTTP /start/<mode>): explicit
            // events, independent of the menu's highlighted selection.
            "menu.idle"_s + goToStrokeEngine = "strokeEngine"_s,
            "menu.idle"_s + goToStreaming = "streaming"_s,
            "menu.idle"_s + goToAdvancedPenetration = "advancedPenetration"_s,

            // Settings submenu, modelled as its own state. The menu draw task
            // keeps running across menu.idle <-> menu.settings transitions and
            // re-seeds the selection at the first item of the new menu.
            "menu.settings"_s + buttonPress[(isOption(Menu::WiFiSetup))] = "wifi"_s,
            "menu.settings"_s + buttonPress[(isOption(Menu::WiFiInfo))] = "wifiInfo"_s,
            "menu.settings"_s + buttonPress[(isOption(Menu::DisconnectWiFi))] / disconnectWiFi = "menu.settings"_s,
            "menu.settings"_s + buttonPress[(isOption(Menu::BluetoothInfo))] = "bluetoothInfo"_s,
            // Toggling BLE persists the inverted flag and reboots inside the
            // action; "restart" is only a formality (same as factoryReset).
            // The item is labelled Disable/Enable Bluetooth per the flag.
            "menu.settings"_s + buttonPress[(isOption(Menu::ToggleBluetooth))] / toggleBluetooth = "restart"_s,
            "menu.settings"_s + buttonPress[(isOption(Menu::ApiKey))] = "apiKey"_s,
            "menu.settings"_s + buttonPress[(isOption(Menu::Reboot))] = "restart"_s,
            "menu.settings"_s + doubleBoardPress / reverseRail = "menu.settings"_s,
            // Long press inside Settings goes back to the root menu.
            "menu.settings"_s + longPress = "menu.idle"_s,
            "menu.settings"_s + returnToMenu = "menu.idle"_s,

            "advancedPenetration"_s [isNotHomed] = "homing"_s,
            "advancedPenetration"_s [isPreflightSafe] / (startAdvancedPenetration) = "advancedPenetration.idle"_s,
            "advancedPenetration"_s / drawPreflight = "advancedPenetration.preflight"_s,

            "advancedPenetration.preflight"_s + done / (startAdvancedPenetration) = "advancedPenetration.idle"_s,
            "advancedPenetration.preflight"_s + longPress / emergencyStop = "menu"_s,
            "advancedPenetration.preflight"_s + returnToMenu/ emergencyStop = "menu"_s,

            "advancedPenetration.idle"_s + longPress / emergencyStop = "menu"_s,
            "advancedPenetration.idle"_s + buttonPress / advancedClick = "advancedPenetration.idle"_s,
            "advancedPenetration.idle"_s + doublePress = "advancedPenetration.presets"_s,
            "advancedPenetration.idle"_s + returnToMenu / emergencyStop = "menu"_s,

            "advancedPenetration.presets"_s + longPress / emergencyStop = "menu"_s,
            "advancedPenetration.presets"_s + buttonPress / advancedClick = "advancedPenetration.presets"_s,
            "advancedPenetration.presets"_s + doublePress / advancedClick = "advancedPenetration.idle"_s,
            "advancedPenetration.presets"_s + done = "advancedPenetration.idle"_s,
            "advancedPenetration.presets"_s + returnToMenu / emergencyStop = "menu"_s,

            "strokeEngine"_s [isNotHomed] = "homing"_s,
            "strokeEngine"_s [isPreflightSafe] / (resetSettingsStrokeEngine, drawPlayControls, startStrokeEngine) = "strokeEngine.idle"_s,
            "strokeEngine"_s / drawPreflight = "strokeEngine.preflight"_s,

            "strokeEngine.preflight"_s + done / (resetSettingsStrokeEngine, drawPlayControls, startStrokeEngine) = "strokeEngine.idle"_s,
            "strokeEngine.preflight"_s + longPress / emergencyStop = "menu"_s,
            "strokeEngine.preflight"_s + returnToMenu / emergencyStop = "menu"_s,

            "strokeEngine.idle"_s + buttonPress / incrementControlStrokeEngine = "strokeEngine.idle"_s,
            "strokeEngine.idle"_s + doublePress / (drawStopping, startHaltAtMin) = "strokeEngine.stopping"_s,
            "strokeEngine.idle"_s + longPress / emergencyStop = "menu"_s,
            "strokeEngine.idle"_s + returnToMenu / emergencyStop = "menu"_s,

            "strokeEngine.stopping"_s + done / drawPatternControls = "strokeEngine.pattern"_s,
            "strokeEngine.stopping"_s + longPress / emergencyStop = "menu"_s,
            "strokeEngine.stopping"_s + returnToMenu / emergencyStop = "menu"_s,

            "strokeEngine.pattern"_s + buttonPress[isCalibrationOption] / drawUserCalibration = "usercalibration"_s,
            "strokeEngine.pattern"_s + buttonPress / drawPreflight = "strokeEngine.speedCheck"_s,
            "strokeEngine.pattern"_s + doublePress / drawPreflight = "strokeEngine.speedCheck"_s,
            "strokeEngine.pattern"_s + longPress / emergencyStop = "menu"_s,
            "strokeEngine.pattern"_s + returnToMenu / emergencyStop = "menu"_s,

            "strokeEngine.speedCheck"_s + done / (drawPlayControls, startStrokeEngine) = "strokeEngine.idle"_s,
            "strokeEngine.speedCheck"_s + longPress / emergencyStop = "menu"_s,
            "strokeEngine.speedCheck"_s + returnToMenu / emergencyStop = "menu"_s,

            "usercalibration"_s + buttonPress / confirmUserCalibration = "usercalibration"_s,
            "usercalibration"_s + done / (drawPatternControls, startStrokeEngine) = "strokeEngine.pattern"_s,
            // Cancel only signals: the calibration task brings the rail to rest
            // and restarts the stroke engine itself once the motor has stopped.
            // Stopping or restarting from here would race that task for the
            // stepper, and emergencyStop would also mark the machine not-homed
            // while it is still tracking a valid position.
            "usercalibration"_s + longPress / (cancelUserCalibration, drawPatternControls) = "strokeEngine.pattern"_s,

            "streaming"_s [isNotHomed] = "homing"_s,
            "streaming"_s [isPreflightSafe] / (resetSettingsStreaming, drawPlayControls, startStreaming) = "streaming.idle"_s,
            "streaming"_s / drawPreflight = "streaming.preflight"_s,

            "streaming.preflight"_s + done / (resetSettingsStreaming, drawPlayControls, startStreaming) = "streaming.idle"_s,
            "streaming.preflight"_s + longPress = "menu"_s,
            "streaming.preflight"_s + returnToMenu / emergencyStop = "menu"_s,

            "streaming.idle"_s + buttonPress / incrementControlStreaming = "streaming.idle"_s,
            "streaming.idle"_s + longPress / emergencyStop = "menu"_s,
            "streaming.idle"_s + returnToMenu / emergencyStop = "menu"_s,

            "wifi"_s / drawWiFi = "wifi.idle"_s,
            "wifi.idle"_s + done / stopWifiPortal = "menu"_s,
            "wifi.idle"_s + buttonPress / stopWifiPortal = "menu"_s,
            "wifi.idle"_s + longPress / resetWiFi = "restart"_s,
            "wifi.idle"_s + returnToMenu / stopWifiPortal = "menu"_s,
            
            "wifiInfo"_s / drawWiFiInfo = "wifiInfo.idle"_s,
            "wifiInfo.idle"_s + buttonPress = "menu"_s,
            "wifiInfo.idle"_s + longPress = "menu"_s,
            "wifiInfo.idle"_s + returnToMenu = "menu"_s,

            "bluetoothInfo"_s / drawBluetoothInfo = "bluetoothInfo.idle"_s,
            "bluetoothInfo.idle"_s + buttonPress = "menu"_s,
            "bluetoothInfo.idle"_s + longPress = "menu"_s,
            "bluetoothInfo.idle"_s + returnToMenu = "menu"_s,

            "apiKey"_s / drawApiKey = "apiKey.idle"_s,
            "apiKey.idle"_s + buttonPress = "menu"_s,
            // Double click generates a new key (persisted in NVS) and
            // re-enters apiKey so the page redraws with the new key.
            "apiKey.idle"_s + doublePress / rotateKey = "apiKey"_s,
            // Long press exits like the other info pages.
            "apiKey.idle"_s + longPress = "menu"_s,
            "apiKey.idle"_s + returnToMenu = "menu"_s,

            "error"_s / drawError = "error.idle"_s,
            "error.idle"_s + buttonPress / restart = X,

            "restart"_s / restart = X);

        // clang-format on
    }
};

#endif  // OSSM_STATE_MACHINE_H
