#include "wifi_info.h"

#include <WiFi.h>

#include "components/HeaderBar.h"
#include "ossm/state/state.h"
#include "services/display.h"
#include "ui.h"

namespace pages {

    void drawWiFiInfo() {
        if (!isDisplayAvailable()) return;
        
        if (xSemaphoreTake(displayMutex, 200) == pdTRUE) {
            showHeaderIcons = true;
            
            // Build WiFi info text
            String infoText = "";
            
            if (WiFi.status() == WL_CONNECTED) {
                infoText += "IP: ";
                infoText += WiFi.localIP().toString().c_str();
                infoText += "\n";
                infoText += "SSID: ";
                infoText += WiFi.SSID().c_str();
                infoText += "\n";
                infoText += "RSSI: ";
                infoText += String(WiFi.RSSI());
                infoText += " dBm";
            } else {
                infoText = "Not connected to WiFi";
            }
            
            // Draw the page
            ui::TextPage page{};
            page.title = ui::strings::wifiInfo;
            page.body = infoText.c_str();
            page.bottomText = ui::strings::skip;  // "Click to exit"
            
            ui::drawTextPage(display.getU8g2(), page);
            refreshPage(true, true);
            
            xSemaphoreGive(displayMutex);
        }
    }

}  // namespace pages
