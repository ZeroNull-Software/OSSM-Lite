#include "guards.h"

#include "constants/Pins.h"
#include "ossm/homing/homing.h"
#include "ossm/state/menu.h"
#include "ossm/state/settings.h"
#include "utils/analog.h"
#include <WiFi.h>

bool ossmIsStrokeTooShort() { return homing::isStrokeTooShort(); }

bool ossmIsNotHomed() { return !calibration.isHomed; }

bool ossmIsPreflightSafe() {
    float potReading = getAnalogAveragePercent({Pins::Remote::speedPotPin, 50});

    return potReading < 1.0; //Moved to static as this is never going to change.
}

Menu ossmGetMenuOption() { return menuState.currentOption; }

bool ossmIsCalibrationOption() { return settings.pattern == StrokePatterns::Calibration; }

bool ossmIsWiFiConnected() { return WiFi.status() == WL_CONNECTED; }

bool ossmIsMenuSubmenu() { return menuState.context != MenuContextRoot; }
