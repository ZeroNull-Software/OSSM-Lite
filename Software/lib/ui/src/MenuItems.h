#ifndef UI_MENU_ITEMS_H
#define UI_MENU_ITEMS_H

#include "Strings.h"

/**
 * Menu hierarchy:
 * [Root]
 *   [Mode]
 *     [Stroke Engine]
 *     [Streaming]
 *     [Advanced Penetration]
 *   [Settings]
 *     [WiFi Info] (when connected)
 *     [Disconnect WiFi] (when connected)
 *     [WiFi Setup] (when not connected)
 *     [Reboot]
 */
enum Menu {
    // Root menu
    RootMode,
    RootSettings,

    // Mode submenu
    StrokeEngine,
    Streaming,
    AdvancedPenetration,

    // Settings submenu
    WiFiInfo,
    DisconnectWiFi,
    WiFiSetup,
    Reboot,

    NUM_OPTIONS
};

// Root menu items
static const char* rootMenuStrings[2] = {
    ui::strings::mode,
    ui::strings::settings,
};

// Mode submenu items
static const char* modeMenuStrings[3] = {
    ui::strings::strokeEngine,
    ui::strings::streaming,
    ui::strings::advancedPenetration,
};

// Settings submenu items (WiFi Setup shown when disconnected,
// WiFi Info/Disconnect shown when connected; Reboot always present)
static const char* settingsMenuStringsDisconnected[2] = {
    ui::strings::wifiSetup,
    ui::strings::reboot,
};

static const char* settingsMenuStringsConnected[3] = {
    ui::strings::wifiInfo,
    ui::strings::disconnectWiFi,
    ui::strings::reboot,
};

// Maps encoder row index (0..n-1) to the Menu enum value for each context.
// The draw task uses these so the state machine guards (isOption) always see
// the enum value of the visually highlighted item, whatever the context.
static const Menu rootMenuOptions[2] = {Menu::RootMode, Menu::RootSettings};

static const Menu modeMenuOptions[3] = {Menu::StrokeEngine, Menu::Streaming,
                                        Menu::AdvancedPenetration};

static const Menu settingsMenuOptionsConnected[3] = {Menu::WiFiInfo,
                                                     Menu::DisconnectWiFi,
                                                     Menu::Reboot};

static const Menu settingsMenuOptionsDisconnected[2] = {Menu::WiFiSetup,
                                                        Menu::Reboot};

#endif  // UI_MENU_ITEMS_H