#ifndef UI_MENU_ITEMS_H
#define UI_MENU_ITEMS_H

#include "Strings.h"

/**
 * Menu hierarchy:
 * [Root]
 *   [Stroke Engine]
 *   [Streaming]
 *   [Advanced Penetration]
 *   [Settings]
 *     [WiFi Info] (when connected)
 *     [Disconnect WiFi] (when connected)
 *     [WiFi Setup] (when not connected)
 *     [Bluetooth Info]
 *     [Disable Bluetooth] (when BLE enabled) / [Enable Bluetooth] (when disabled)
 *     [API Key]
 *     [Reboot]
 */
enum Menu {
    // Root menu: the three play modes followed by Settings. Keep the modes
    // first and contiguous: the preflight page indexes modeMenuStrings by
    // (option - Menu::StrokeEngine).
    StrokeEngine,
    Streaming,
    AdvancedPenetration,
    Settings,

    // Settings submenu
    WiFiInfo,
    DisconnectWiFi,
    WiFiSetup,
    BluetoothInfo,
    // One toggle item: labelled "Disable Bluetooth" when BLE is enabled
    // and "Enable Bluetooth" when disabled (see the settings arrays).
    ToggleBluetooth,
    ApiKey,
    Reboot,

    NUM_OPTIONS
};

// Root menu items
static const char* rootMenuStrings[4] = {
    ui::strings::strokeEngine,
    ui::strings::streaming,
    ui::strings::advancedPenetration,
    ui::strings::settings,
};

// Mode titles, indexed by (Menu option - Menu::StrokeEngine). Used by the
// preflight page to name the mode being started.
static const char* modeMenuStrings[3] = {
    ui::strings::strokeEngine,
    ui::strings::streaming,
    ui::strings::advancedPenetration,
};

// Settings submenu items (WiFi Setup shown when disconnected,
// WiFi Info/Disconnect shown when connected; Bluetooth Info always present;
// Disable/Enable Bluetooth depends on the persisted BLE flag; Reboot always
// present). The BLE flag only changes via a reboot, so the lists are static
// per boot.
static const char* settingsMenuStringsDisconnectedBleOn[5] = {
    ui::strings::wifiSetup,
    ui::strings::bluetoothInfo,
    ui::strings::disableBluetooth,
    ui::strings::apiKey,
    ui::strings::reboot,
};

static const char* settingsMenuStringsDisconnectedBleOff[5] = {
    ui::strings::wifiSetup,
    ui::strings::bluetoothInfo,
    ui::strings::enableBluetooth,
    ui::strings::apiKey,
    ui::strings::reboot,
};

static const char* settingsMenuStringsConnectedBleOn[6] = {
    ui::strings::wifiInfo,
    ui::strings::disconnectWiFi,
    ui::strings::bluetoothInfo,
    ui::strings::disableBluetooth,
    ui::strings::apiKey,
    ui::strings::reboot,
};

static const char* settingsMenuStringsConnectedBleOff[6] = {
    ui::strings::wifiInfo,
    ui::strings::disconnectWiFi,
    ui::strings::bluetoothInfo,
    ui::strings::enableBluetooth,
    ui::strings::apiKey,
    ui::strings::reboot,
};

// Maps encoder row index (0..n-1) to the Menu enum value for each menu.
// The draw task uses these so the state machine guards (isOption) always see
// the enum value of the visually highlighted item, whichever menu is active.
static const Menu rootMenuOptions[4] = {Menu::StrokeEngine, Menu::Streaming,
                                        Menu::AdvancedPenetration,
                                        Menu::Settings};

static const Menu settingsMenuOptionsConnectedBleOn[6] = {
    Menu::WiFiInfo, Menu::DisconnectWiFi, Menu::BluetoothInfo,
    Menu::ToggleBluetooth, Menu::ApiKey, Menu::Reboot};

static const Menu settingsMenuOptionsConnectedBleOff[6] = {
    Menu::WiFiInfo, Menu::DisconnectWiFi, Menu::BluetoothInfo,
    Menu::ToggleBluetooth, Menu::ApiKey, Menu::Reboot};

static const Menu settingsMenuOptionsDisconnectedBleOn[5] = {
    Menu::WiFiSetup, Menu::BluetoothInfo, Menu::ToggleBluetooth,
    Menu::ApiKey, Menu::Reboot};

static const Menu settingsMenuOptionsDisconnectedBleOff[5] = {
    Menu::WiFiSetup, Menu::BluetoothInfo, Menu::ToggleBluetooth,
    Menu::ApiKey, Menu::Reboot};

#endif  // UI_MENU_ITEMS_H