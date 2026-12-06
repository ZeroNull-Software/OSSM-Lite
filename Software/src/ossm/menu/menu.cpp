#include "menu.h"

#include <WiFi.h>

#include "components/HeaderBar.h"
#include "ossm/state/menu.h"
#include "ossm/state/state.h"
#include "services/display.h"
#include "services/encoder.h"
#include "services/tasks.h"
#include "services/UserConfig.h"
#include "ui.h"

namespace sml = boost::sml;
using namespace sml;

namespace menu {

    // Resolve the visible item list, the matching Menu enum values and the
    // item count for the active menu. The Settings list is dynamic: WiFi Info /
    // Disconnect WiFi are only offered while connected, WiFi Setup only while
    // disconnected; Bluetooth Info is always present, followed by Disable or
    // Enable Bluetooth depending on the persisted BLE flag; Reboot is always
    // present.
    static void getMenuList(bool settingsMenu, wl_status_t wifiState,
                            bool bleEnabled, const char* const*& items,
                            const Menu*& options, int& numOptions) {
        if (settingsMenu) {
            if (wifiState == WL_CONNECTED) {
                items = bleEnabled ? settingsMenuStringsConnectedBleOn
                                   : settingsMenuStringsConnectedBleOff;
                options = bleEnabled ? settingsMenuOptionsConnectedBleOn
                                     : settingsMenuOptionsConnectedBleOff;
                numOptions = 5;
            } else {
                items = bleEnabled ? settingsMenuStringsDisconnectedBleOn
                                   : settingsMenuStringsDisconnectedBleOff;
                options = bleEnabled ? settingsMenuOptionsDisconnectedBleOn
                                     : settingsMenuOptionsDisconnectedBleOff;
                numOptions = 4;
            }
        } else {
            items = rootMenuStrings;
            options = rootMenuOptions;
            numOptions = 4;
        }
    }

    static void drawMenuTask(void *pvParameters) {
        bool isFirstDraw = true;
        const int clicksPerRow = 3;
        int lastRow = -1;  // forces the first selection sync
        wl_status_t wifiState = WL_IDLE_STATUS;
        int lastMenu = -1;  // forces the first selection sync
        // The BLE flag only changes through setBluetoothEnabled(), which
        // reboots the device, so reading it once per menu session is enough.
        const bool bleEnabled = UserConfig::getBluetoothEnabled();

        encoder.setAcceleration(0);

        showHeaderIcons = true;

        auto isInCorrectState = []() {
            return stateMachine->is("menu"_s) ||
                   stateMachine->is("menu.idle"_s) ||
                   stateMachine->is("menu.settings"_s);
        };

        while (isInCorrectState()) {
            wl_status_t newWifiState = WiFiClass::status();

            // The active menu is owned by the state machine: menu.idle is the
            // root menu, menu.settings the Settings submenu.
            const int currentMenu =
                stateMachine->is("menu.settings"_s) ? 1 : 0;

            const char* const* items = nullptr;
            const Menu* options = nullptr;
            int numOptions = 0;
            getMenuList(currentMenu == 1, newWifiState, bleEnabled, items,
                        options, numOptions);

            // Keep the encoder range in sync with the visible list.
            // Enable circle wrap so the encoder wraps around at boundaries.
            const int maxClicks = clicksPerRow * (numOptions - 1);
            encoder.setBoundaries(0, maxClicks, true);

            // A menu switch (root <-> Settings) re-seeds the selection at
            // the first item so the user always lands at the top of a menu.
            if (currentMenu != lastMenu) {
                encoder.setEncoderValue(0);
                lastRow = 0;
                menuState.currentOption = options[0];
                lastMenu = currentMenu;
                isFirstDraw = true;
            }

            bool shouldRedraw = isFirstDraw || encoder.encoderChanged() != 0 ||
                                (wifiState != newWifiState);

            if (!shouldRedraw) {
                vTaskDelay(50);
                continue;
            }

            wifiState = newWifiState;
            isFirstDraw = false;

            // Map the encoder position to a row (0..numOptions-1).
            // The Ai Esp32 Rotary Encoder library has buggy circle-wrap logic
            // (see issue #40 in the library repo). When wrapping backwards from 0,
            // it sets the encoder to maxClicks, but the raw encoder0Pos can be
            // negative. We use the raw encoder value and handle the wrap ourselves.
            int encoderVal = encoder.readEncoder();
            // The library's circle wrap can produce values outside [0, maxClicks]
            // when wrapping. Use modulo to normalize, then clamp to valid range.
            int normalizedVal = encoderVal % (maxClicks + 1);
            if (normalizedVal < 0) normalizedVal += maxClicks + 1;
            int row = normalizedVal / clicksPerRow;
            if (row > numOptions - 1) row = numOptions - 1;
            if (row < 0) row = 0;

            if (row != lastRow) {
                lastRow = row;
                menuState.currentOption = options[row];
            }

            ESP_LOGD("Menu", "row: %d, menuOption: %d, settings: %d", row,
                     (int)menuState.currentOption, currentMenu);

            if (xSemaphoreTake(displayMutex, 100) == pdTRUE) {
                ui::MenuData data{};
                data.items = items;
                data.numItems = numOptions;
                data.selectedIndex = row;

                ui::drawMenu(display.getU8g2(), data);
                refreshPage(true, true);
                xSemaphoreGive(displayMutex);
            }

            vTaskDelay(1);
        }

        vTaskDelete(nullptr);
    }

    void drawMenu() {
        if (!isDisplayAvailable()) return;
        int stackSize = 5 * configMINIMAL_STACK_SIZE;
        xTaskCreate(drawMenuTask, "drawMenuTask", stackSize, nullptr, 1,
                    &Tasks::drawMenuTaskH);
    }

}  // namespace menu
