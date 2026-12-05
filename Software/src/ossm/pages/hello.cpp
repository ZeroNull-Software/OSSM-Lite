#include "hello.h"

#include "components/HeaderBar.h"
#include "constants/Pins.h"
#include "constants/Version.h"
#include "ossm/Events.h"
#include "ossm/state/state.h"
#include "services/communication/comms.h"
#include "services/display.h"
#include "services/tasks.h"
#include "services/UserConfig.h"
#include "ui.h"

namespace sml = boost::sml;
using namespace sml;

namespace pages {

    /**
     * Debounced sample of the remote encoder switch, taken right after the
     * splash banner is drawn. Holding the button at that moment is the
     * factory-reset gesture. A majority vote over a few samples keeps
     * contact bounce from wiping the configuration.
     */
    static bool isRemoteButtonHeld() {
        constexpr int sampleCount = 5;
        int pressedSamples = 0;

        for (int i = 0; i < sampleCount; i++) {
            if (digitalRead(Pins::Remote::encoderSwitch) == HIGH) {
                pressedSamples++;
            }
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        return pressedSamples * 2 > sampleCount;
    }

    [[noreturn]] void runFactoryReset() {
        ESP_LOGW("Hello", "Factory reset requested, clearing UserConfig NVS");
        UserConfig::factoryReset();

        if (isDisplayAvailable() && xSemaphoreTake(displayMutex, 100) == pdTRUE) {
            ui::clearPage(display.getU8g2(), true, true);
            ui::drawWrappedText(display.getU8g2(), 0, 20,
                                ui::strings::resetOkReleaseToReboot, true);
            refreshPage(true, true);
            xSemaphoreGive(displayMutex);
        }

        // Wait for the button to be released before rebooting, so a
        // still-held button cannot immediately re-trigger the reset
        // gesture on the next boot (accidental reset loop).
        while (digitalRead(Pins::Remote::encoderSwitch) == HIGH) {
            vTaskDelay(pdMS_TO_TICKS(50));
        }
        // Let the contact settle after release.
        vTaskDelay(pdMS_TO_TICKS(100));

        ESP.restart();
    }

    static void drawHelloTask(void *pvParameters) {
        showHeaderIcons = false;

        // Draw the static branding banner once. It stays on screen until
        // the state machine leaves the hello state (the homing state does
        // not draw, so the banner is held through homing as well).
        if (isDisplayAvailable() && stateMachine->is("hello"_s)) {
            if (xSemaphoreTake(displayMutex, 100) == pdTRUE) {
                ui::drawSplashBanner(display.getU8g2(), VERSION);
                refreshPage(true, true);
                xSemaphoreGive(displayMutex);
            }
        }

        if (!stateMachine->is("hello"_s)) {
            vTaskDelete(nullptr);
        }

        // Factory-reset check: if the remote button is held when the
        // animation completes, wipe the UserConfig NVS namespace and
        // restart. The defaults are re-written on the next boot because
        // the initialization flag was cleared along with everything else.
        if (isRemoteButtonHeld()) {
            runFactoryReset();
        }

        // Bring up BLE, WiFi and the HTTP API while the banner is still on
        // screen, so the services are ready before homing (and before the
        // auto-boot into the stroke engine). If the services are still
        // coming up we hold the banner a little longer rather than moving
        // on to homing early.
        startCommunicationServices();
        while (!communicationServicesReady()) {
            // Stop waiting if the machine left hello (e.g. a factory-reset
            // long press); the impending restart tears everything down.
            if (!stateMachine->is("hello"_s)) {
                vTaskDelete(nullptr);
            }
            vTaskDelay(pdMS_TO_TICKS(50));
        }

        stateMachine->process_event(Done{});
        vTaskDelete(nullptr);
    }

    void drawHello() {
        int stackSize = 4 * configMINIMAL_STACK_SIZE;
        xTaskCreate(drawHelloTask, "drawHello", stackSize, nullptr, 1,
                    &Tasks::drawHelloTaskH);
    }

}  // namespace pages
