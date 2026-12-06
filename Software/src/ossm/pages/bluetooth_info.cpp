#include "bluetooth_info.h"

#include "components/HeaderBar.h"
#include "ossm/state/state.h"
#include "services/display.h"
#include "services/UserConfig.h"
#include "ui.h"

namespace pages {

    void drawBluetoothInfo() {
        if (!isDisplayAvailable()) return;

        if (xSemaphoreTake(displayMutex, 200) == pdTRUE) {
            showHeaderIcons = true;

            // Build Bluetooth info text
            String infoText = "Name: ";
            infoText += UserConfig::getDeviceName().c_str();
            infoText += "\n";
            infoText += "Bluetooth: ";
            infoText += UserConfig::getBluetoothEnabled() ? "Enabled"
                                                          : "Disabled";

            // Draw the page
            ui::TextPage page{};
            page.title = ui::strings::bluetoothInfo;
            page.body = infoText.c_str();
            page.bottomText = ui::strings::skip;  // "Click to exit"

            ui::drawTextPage(display.getU8g2(), page);
            refreshPage(true, true);

            xSemaphoreGive(displayMutex);
        }
    }

}  // namespace pages