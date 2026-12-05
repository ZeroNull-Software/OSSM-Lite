#include "menu.h"

#include <WiFi.h>

#include "components/HeaderBar.h"
#include "ossm/state/menu.h"
#include "ossm/state/state.h"
#include "services/display.h"
#include "services/encoder.h"
#include "services/tasks.h"
#include "ui.h"

namespace sml = boost::sml;
using namespace sml;

namespace menu {

    // Resolve the visible item list, the matching Menu enum values and the
    // item count for the current menu context. The Settings list is dynamic:
    // WiFi Info / Disconnect WiFi are only offered while connected, WiFi Setup
    // only while disconnected; Reboot is always present.
    static void getMenuList(MenuContext context, wl_status_t wifiState,
                            const char* const*& items, const Menu*& options,
                            int& numOptions) {
        switch (context) {
            case MenuContextMode:
                items = modeMenuStrings;
                options = modeMenuOptions;
                numOptions = 3;
                break;
            case MenuContextSettings:
                if (wifiState == WL_CONNECTED) {
                    items = settingsMenuStringsConnected;
                    options = settingsMenuOptionsConnected;
                    numOptions = 3;
                } else {
                    items = settingsMenuStringsDisconnected;
                    options = settingsMenuOptionsDisconnected;
                    numOptions = 2;
                }
                break;
            case MenuContextRoot:
            default:
                items = rootMenuStrings;
                options = rootMenuOptions;
                numOptions = 2;
                break;
        }
    }

    static void drawMenuTask(void *pvParameters) {
        bool isFirstDraw = true;
        const int clicksPerRow = 3;
        int lastRow = -1;  // forces the first selection sync
        wl_status_t wifiState = WL_IDLE_STATUS;
        MenuContext lastContext = (MenuContext)-1;  // forces initial setup

        encoder.setAcceleration(0);

        showHeaderIcons = true;

        auto isInCorrectState = []() {
            return stateMachine->is("menu"_s) ||
                   stateMachine->is("menu.idle"_s);
        };

        while (isInCorrectState()) {
            wl_status_t newWifiState = WiFiClass::status();

            const char* const* items = nullptr;
            const Menu* options = nullptr;
            int numOptions = 0;
            getMenuList(menuState.context, newWifiState, items, options,
                        numOptions);

            // Keep the encoder range in sync with the visible list.
            // Enable circle wrap so the encoder wraps around at boundaries.
            const int maxClicks = clicksPerRow * (numOptions - 1);
            encoder.setBoundaries(0, maxClicks, true);

            // A context switch (root <-> submenu) re-seeds the selection at
            // the first item so the user always lands at the top of a menu.
            if (menuState.context != lastContext) {
                encoder.setEncoderValue(0);
                lastRow = 0;
                menuState.currentOption = options[0];
                lastContext = menuState.context;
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

            ESP_LOGD("Menu", "row: %d, menuOption: %d, context: %d", row,
                     (int)menuState.currentOption, (int)menuState.context);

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
