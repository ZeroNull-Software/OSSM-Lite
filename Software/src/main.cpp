#include "Arduino.h"
#include "OneButton.h"
#include "components/HeaderBar.h"
#include "ossm/state/state.h"
#include "services/board.h"
#include "services/display.h"
#include "services/led.h"

/*
 *  ██████╗ ███████╗███████╗███╗   ███╗    ██╗     ██╗████████╗███████╗
 * ██╔═══██╗██╔════╝██╔════╝████╗ ████║    ██║     ██║╚══██╔══╝██╔════╝
 * ██║   ██║███████╗███████╗██╔████╔██║    ██║     ██║   ██║   █████╗
 * ██║   ██║╚════██║╚════██║██║╚██╔╝██║    ██║     ██║   ██║   ██╔══╝
 * ╚██████╔╝███████║███████║██║ ╚═╝ ██║    ███████╗██║   ██║   ███████╗
 *  ╚═════╝ ╚══════╝╚══════╝╚═╝     ╚═╝    ╚══════╝╚═╝   ╚═╝   ╚══════╝

 *
 * Welcome to the open source sex machine, lite edition!
 * This is fork of the OSSM and is licensed under the MIT license.
 *
 * The primary goal is to remove some of the heavy integration with R+D
 * systems, simplify the user experience, and clean up unused code.
 */

OneButton remote(Pins::Remote::encoderSwitch, false);
OneButton button(Pins::ControlBoard::button, false);

void __attribute__((weak)) setup() {
    // Suppress verbose GPIO configuration logs
    esp_log_level_set("gpio", ESP_LOG_WARN);

    /** Board setup */
    initBoard();
    ESP_LOGD("MAIN", "Starting OSSM");

    // Display
    initDisplay();
    ESP_LOGD("Main", "Display %s", isDisplayAvailable() ? "connected":"disconnected");

    // Initialize header bar task
    initHeaderBar();

    // Initialize state machine after global state is set up
    initStateMachine();

    // ialize LED for BLE and machine status indication
    ESP_LOGI("MAIN", "LED initialized for BLE and machine status indication");
    updateLEDForMachineStatus();  // Set initial LED state

    // // link functions to be called on events.
    remote.attachClick([]() { stateMachine->process_event(ButtonPress{}); });
    remote.attachDoubleClick([]() { stateMachine->process_event(DoublePress{}); });
    remote.attachLongPressStart([]() { stateMachine->process_event(LongPress{}); });

    button.attachClick([]() { stateMachine->process_event(ReturnToMenu{}); });
    button.attachDoubleClick([]() { stateMachine->process_event(DoubleBoardPress{}); });

    xTaskCreatePinnedToCore(
        [](void *pvParameters) {
            while (true) {
                remote.tick();
                button.tick();
                vTaskDelay(25 / portTICK_PERIOD_MS);
            }
        },
        "buttonTask", 4 * configMINIMAL_STACK_SIZE, nullptr,
        configMAX_PRIORITIES - 1, nullptr, 0);

    // Communication services (BLE, WiFi, HTTP API) are brought up by the
    // splash page (pages::drawHello) before the machine heads into homing,
    // so they are available in every mode - including the auto-boot
    // straight into the stroke engine.
};

void __attribute__((weak)) loop() { vTaskDelete(nullptr); };

