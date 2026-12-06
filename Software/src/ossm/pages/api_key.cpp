#include "api_key.h"

#include "components/HeaderBar.h"
#include "ossm/state/state.h"
#include "services/display.h"
#include "services/http_server.h"
#include "ui.h"

namespace pages {

    void drawApiKey() {
        if (!isDisplayAvailable()) return;

        if (xSemaphoreTake(displayMutex, 200) == pdTRUE) {
            showHeaderIcons = true;

            String key = getStoredApiKey();

            // Draw the page. The key goes in the subtitle slot so it is
            // rendered in the larger bold font (easier to transcribe).
            ui::TextPage page{};
            page.title = ui::strings::apiKey;
            page.subtitle = key.isEmpty() ? ui::strings::apiKeyMissing
                                          : key.c_str();
            page.bottomText = ui::strings::apiKeyHint;

            ui::drawTextPage(display.getU8g2(), page);
            refreshPage(true, true);

            xSemaphoreGive(displayMutex);
        }
    }

}  // namespace pages