#ifndef OSSM_STATE_ACTIONS_H
#define OSSM_STATE_ACTIONS_H

// Forward declarations for action implementations (defined in actions.cpp)
void ossmDrawHello();
void ossmDrawMenu();
void ossmStartHoming();
void ossmReverseRail();
void ossmDrawPlayControls();
void ossmStartStreaming();
void ossmDrawPatternControls();
void ossmDrawStopping();
void ossmStartHaltAtMin();
void ossmDrawPreflight();
void ossmDrawUserCalibration();
void ossmConfirmUserCalibration();
void ossmCancelUserCalibration();
void ossmResetSettingsStrokeEngine();
void ossmResetSettingsStreaming();
void ossmAdvancedClick();
void ossmIncrementControlStrokeEngine();
void ossmIncrementControlStreaming();
void ossmStartAdvancedPenetration();
void ossmStartStrokeEngine();
void ossmEmergencyStop();
void ossmDrawWiFi();
void ossmDrawWiFiInfo();
void ossmDrawBluetoothInfo();
void ossmToggleBluetooth();
void ossmDrawApiKey();
void ossmRotateApiKey();
void ossmDrawError();
void ossmSetHomed();
void ossmSetFirstHomed();
void ossmSetNotHomed();
void ossmResetWiFi();
void ossmDisconnectWiFi();
void ossmFactoryReset();
void ossmRestart();

namespace actions {
    constexpr auto drawHello = []() { ossmDrawHello(); };

    constexpr auto drawMenu = []() { ossmDrawMenu(); };

    constexpr auto startHoming = []() { ossmStartHoming(); };

    constexpr auto reverseRail = []() { ossmReverseRail(); };

    constexpr auto drawPlayControls = []() { ossmDrawPlayControls(); };

    constexpr auto startStreaming = []() { ossmStartStreaming(); };

    constexpr auto drawPatternControls = []() { ossmDrawPatternControls(); };

    constexpr auto drawStopping = []() { ossmDrawStopping(); };

    constexpr auto startHaltAtMin = []() { ossmStartHaltAtMin(); };

    constexpr auto drawPreflight = []() { ossmDrawPreflight(); };

    constexpr auto drawUserCalibration = []() { ossmDrawUserCalibration(); };

    constexpr auto confirmUserCalibration = []() { ossmConfirmUserCalibration(); };

    // Cancel only signals the calibration task, which owns the stepper and
    // performs the ordered stop + hand-off. That keeps this cheap enough for
    // the button task's small stack.
    constexpr auto cancelUserCalibration = []() { ossmCancelUserCalibration(); };

    constexpr auto resetSettingsStrokeEngine = []() {
        ossmResetSettingsStrokeEngine();
    };

    constexpr auto resetSettingsStreaming = []() {
        ossmResetSettingsStreaming();
    };

    constexpr auto incrementControlStrokeEngine = []() {
        ossmIncrementControlStrokeEngine();
    };

    constexpr auto incrementControlStreaming = []() {
        ossmIncrementControlStreaming();
    };

    constexpr auto advancedClick = []() { ossmAdvancedClick(); };

    constexpr auto startAdvancedPenetration = []() {
        ossmStartAdvancedPenetration();
    };

    constexpr auto startStrokeEngine = []() { ossmStartStrokeEngine(); };

    constexpr auto emergencyStop = []() { ossmEmergencyStop(); };

    constexpr auto drawWiFi = []() { ossmDrawWiFi(); };

    constexpr auto drawWiFiInfo = []() { ossmDrawWiFiInfo(); };

    constexpr auto drawBluetoothInfo = []() { ossmDrawBluetoothInfo(); };

    // Persists the inverted BLE flag and reboots (the setter never
    // returns), so the "restart" target state is only a formality.
    constexpr auto toggleBluetooth = []() { ossmToggleBluetooth(); };

    constexpr auto drawApiKey = []() { ossmDrawApiKey(); };

    // Double click on the API key page: generates a new HTTP API key and
    // persists it in NVS; the machine then re-enters the apiKey state so
    // the page redraws with the new key. Runs on the small buttonTask
    // stack, so the key generator must stay stack-light (no std::mt19937).
    constexpr auto rotateKey = []() { ossmRotateApiKey(); };

    constexpr auto stopWifiPortal = []() {};

    constexpr auto resetWiFi = []() { ossmResetWiFi(); };

    constexpr auto disconnectWiFi = []() { ossmDisconnectWiFi(); };

    // Clears the persisted user configuration, shows a confirmation on
    // the display and waits for the remote button to be released before
    // rebooting (pages::runFactoryReset never returns). The "restart"
    // target state is only a formality.
    constexpr auto factoryReset = []() { ossmFactoryReset(); };

    constexpr auto drawError = []() { ossmDrawError(); };

    constexpr auto setHomed = []() { ossmSetHomed(); };

    constexpr auto setFirstHomed = []() { ossmSetFirstHomed(); };

    constexpr auto setNotHomed = []() { ossmSetNotHomed(); };

    constexpr auto restart = []() { ossmRestart(); };

}  // namespace actions

#endif  // OSSM_STATE_ACTIONS_H
