#ifndef UI_STRINGS_H
#define UI_STRINGS_H

#include "Progmem.h"

namespace ui {
    namespace strings {

        // ============================================================
        // Branding
        // ============================================================
        static const char deviceName[] PROGMEM = "OSSM Lite";
        static const char kinkyMakers[] PROGMEM = "Kinky Makers";

        // ============================================================
        // Branding banner (see ui::drawSplashBanner)
        // ============================================================
        // Drawn as two words with the plain collab 'x' mark between
        // them (as in the docs logo), not as one string.
        static const char splashTitleLeft[] PROGMEM = "CYBORGTOP";
        static const char splashTitleRight[] PROGMEM = "OSSM";
        static const char splashUrl[] PROGMEM = "zeronull.io";

        // ============================================================
        // General UI labels
        // ============================================================
        static const char error[] PROGMEM = "Error";
        static const char homing[] PROGMEM = "Homing...";
        static const char startingUp[] PROGMEM = "Starting Up...";
        static const char connectingToWiFi[] PROGMEM = "Connecting WiFi...";
        static const char idle[] PROGMEM = "Initializing";
        static const char restart[] PROGMEM = "Restart";
        static const char reboot[] PROGMEM = "Reboot";
        static const char settings[] PROGMEM = "Settings";
        static const char skip[] PROGMEM = "Click to exit";
        static const char resetOkReleaseToReboot[] PROGMEM =
            "Reset ok. Release button to reboot.";

        // ============================================================
        // Menu items / operation modes
        // ============================================================
        static const char advancedPenetration[] PROGMEM =
            "Advanced Penetration";
        static const char strokeEngine[] PROGMEM = "Stroke Engine";
        static const char streaming[] PROGMEM = "Streaming";
        static const char deepThroatTrainerSync[] PROGMEM =
            "DeepThroat Sync";
        static const char wifi[] PROGMEM = "Wi-Fi";

        // ============================================================
        // Play controls
        // ============================================================
        static const char speed[] PROGMEM = "Speed";
        static const char stroke[] PROGMEM = "Stroke";
        static const char sensation[] PROGMEM = "Sensation";
        static const char depth[] PROGMEM = "Depth";
        static const char buffer[] PROGMEM = "Buffer";
        static const char accel[] PROGMEM = "Accel";
        static const char max[] PROGMEM = "Max";
        static const char min[] PROGMEM = "Min";

        // ============================================================
        // Warnings / errors
        // ============================================================
        static const char speedWarning[] PROGMEM =
            "Decrease the speed to begin playing.";
        static const char stopping[] PROGMEM = "Stopping";
        static const char stoppingAtMinDepth[] PROGMEM =
            "Returning to min depth";
        static const char homingTookTooLong[] PROGMEM =
            "Homing took too long. Please check your wiring and try again.";
        static const char strokeTooShort[] PROGMEM =
            "Stroke too short. Please check you drive belt.";
        static const char inDevelopment[] PROGMEM =
            "This feature is in development.";
        static const char noInternalLoop[] PROGMEM =
            "No display handler implemented.";
        static const char stateNotImplemented[] PROGMEM =
            "State: %u not implemented.";
        static const char youShouldNotBeHere[] PROGMEM =
            "You should not be here.";
        static const char measuringRail[] PROGMEM = "Measuring Rail...";
        static const char noDescription[] PROGMEM =
            "No description available";

        // ============================================================
        // WiFi pages
        // ============================================================
        static const char wifiSetup[] PROGMEM = "Wi-Fi Setup";
        static const char wifiInfo[] PROGMEM = "Wi-Fi Info";
        static const char disconnectWiFi[] PROGMEM = "Disconnect Wi-Fi";
        static const char wifiBody[] PROGMEM =
            "Connect to\n setup network";
        static const char wifiBottom[] PROGMEM = "Restart";
        // Fixed captive-portal SSID. Not derived from the (random) device
        // name: it must always match the network encoded in wifiQr below.
        static const char wifiPortalSsid[] PROGMEM = "OSSM Setup";
        static const char wifiQr[] PROGMEM =
            "WIFI:S:OSSM Setup;T:nopass;;";
        static const char wifiConnected[] PROGMEM =
            "You are now connected to WiFi!";
        static const char longPressReset[] PROGMEM =
            "Long press to reset WiFi";

        // ============================================================
        // Bluetooth pages / menu items
        // ============================================================
        static const char bluetoothInfo[] PROGMEM = "Bluetooth Info";
        static const char disableBluetooth[] PROGMEM = "Disable Bluetooth";
        static const char enableBluetooth[] PROGMEM = "Enable Bluetooth";

        // ============================================================
        // HTTP API key page
        // ============================================================
        static const char apiKey[] PROGMEM = "API Key";
        static const char apiKeyHint[] PROGMEM =
            "Click: back  Double: new key";
        static const char apiKeyMissing[] PROGMEM = "No key stored";

        // ============================================================
        // Stroke Engine pattern names
        // ============================================================
        static const char patternName0[] PROGMEM = "Simple Stroke";
        static const char patternName1[] PROGMEM = "Teasing Pounding";
        static const char patternName2[] PROGMEM = "Robo Stroke";
        static const char patternName3[] PROGMEM = "Half'n'Half";
        static const char patternName4[] PROGMEM = "Half'n'Out";
        static const char patternName5[] PROGMEM = "Deeper";
        static const char patternName6[] PROGMEM = "Stop'n'Go";
        static const char patternName7[] PROGMEM = "Insist";
        static const char patternName8[] PROGMEM = "Progressive Stroke";
        static const char patternName9[] PROGMEM = "Knot Stroke";
        static const char patternName10[] PROGMEM = "Slap Stroke";
        static const char patternName11[] PROGMEM = "Random Stroke";
        static const char patternName12[] PROGMEM = "Go to Point";
        static const char patternName13[] PROGMEM = "Stroke Calibration";

        static const char* const strokeEngineNames[14] = {
                patternName0, patternName1, patternName2,
                patternName3, patternName4, patternName5,
                patternName6, patternName7, patternName8,
                patternName9, patternName10,patternName11,
                patternName12,
                patternName13,
        };

        // ============================================================
        // Stroke Engine pattern descriptions
        // ============================================================
        static const char patternDesc0[] PROGMEM =
            "Acceleration, coasting, deceleration equally split; "
            " Sensation adds randomness in stroke.";
        static const char patternDesc1[] PROGMEM =
            "Speed shifts with sensation; balances faster strokes.";
        static const char patternDesc2[] PROGMEM =
            "Sensation varies acceleration; from robotic to gradual.";
        static const char patternDesc3[] PROGMEM =
            "Full and half depth strokes alternate; sensation affects speed.";
        static const char patternDesc4[] PROGMEM =
            "Full and half depth strokes alternate on pull out; sensation affects speed.";
        static const char patternDesc5[] PROGMEM =
            "Stroke depth increases per cycle; sensation sets count.";
        static const char patternDesc6[] PROGMEM =
            "Pauses between strokes; sensation adjusts length.";
        static const char patternDesc7[] PROGMEM =
            "Stroke length decreaes per cycle to set depth; sensation sets count.";
        static const char patternDesc8[] PROGMEM =
            "Strokes are made of substrokes controlled by sensation.";
        static const char patternDesc9[] PROGMEM =
            "Splits stroke into three parts by sensation.";
        static const char patternDesc10[] PROGMEM =
            "Slapping style stroke with a delay determined by sensation.";
        static const char patternDesc11[] PROGMEM =
            "Random Stroke. Sensation controls maximum randomness from current location.";
        static const char patternDesc12[] PROGMEM =
            "Moves to a point between depth and stroke based on sensation.";
        static const char patternDesc13[] PROGMEM =
            "Calibrate your min and max stroke positions.";

        static const char* const strokeEngineDescriptions[14] = {
                patternDesc0, patternDesc1, patternDesc2,
                patternDesc3, patternDesc4, patternDesc5,
                patternDesc6, patternDesc7, patternDesc8,
                patternDesc9, patternDesc10,patternDesc11,
                patternDesc12,
                patternDesc13,
        };

    }  // namespace strings
}  // namespace ui

#endif  // UI_STRINGS_H
