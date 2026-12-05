#ifndef OSSM_STATE_GUARDS_H
#define OSSM_STATE_GUARDS_H

#include "MenuItems.h"
#include "ossm/state/calibration.h"

// Forward declarations for guard implementations (defined in guards.cpp)
bool ossmIsStrokeTooShort();
bool ossmIsNotHomed();
bool ossmIsPreflightSafe();
Menu ossmGetMenuOption();
bool ossmIsCalibrationOption();
bool ossmIsWiFiConnected();
bool ossmIsMenuSubmenu();

namespace guards {

    // Guard for checking if stroke is too short
    constexpr auto isStrokeTooShort = []() { return ossmIsStrokeTooShort(); };

    // Guard for checking menu option - returns a lambda that checks if current
    // option matches
    constexpr auto isOption = [](Menu option) {
        return [option]() { return ossmGetMenuOption() == option; };
    };

    // Guard for routing the "User Calibration" pattern-menu option into the
    // usercalibration state.
    constexpr auto isCalibrationOption = []() { return ossmIsCalibrationOption(); };

    // Guard for checking if preflight is safe
    constexpr auto isPreflightSafe = []() { return ossmIsPreflightSafe(); };

    // Guard for checking if WiFi is connected
    constexpr auto isWiFiConnected = []() { return ossmIsWiFiConnected(); };

    // Guard for checking if the menu is showing a submenu (Mode/Settings),
    // i.e. one level below the root.
    constexpr auto isMenuSubmenu = []() { return ossmIsMenuSubmenu(); };

    constexpr auto isFirstHomed = []() { return calibration.isFirstHomed; };

    // Guard for checking if not homed
    constexpr auto isNotHomed = []() { return ossmIsNotHomed(); };

}  // namespace guards

#endif  // OSSM_STATE_GUARDS_H
