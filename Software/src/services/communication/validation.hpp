#ifndef OSSM_COMMUNICATION_VALIDATION_HPP
#define OSSM_COMMUNICATION_VALIDATION_HPP

#include "ossm/state/state.h"
#include "command/commands.hpp"

/**
 * Per-command validity gates shared by the remote interfaces (BLE and HTTP).
 *
 * The device is always reachable; instead of hiding the interfaces, each
 * command/write that changes machine behaviour is validated against the
 * current state. Reads are never gated. Emergency stops (BLE go:menu /
 * HTTP POST /stop) always pass.
 *
 * The state names are flat dotted strings (not composite states), so each
 * sub-state of a mode must be listed explicitly.
 */
namespace comms_validation {

// True while the Stroke Engine owns the machine (any sub-state). Parameter
// writes are safe in all of them: the engine task picks settings up when it
// next runs.
inline bool inStrokeEngine() {
    using namespace sml;
    return stateMachine != nullptr &&
           (stateMachine->is("strokeEngine"_s) ||
            stateMachine->is("strokeEngine.preflight"_s) ||
            stateMachine->is("strokeEngine.idle"_s) ||
            stateMachine->is("strokeEngine.stopping"_s) ||
            stateMachine->is("strokeEngine.pattern"_s) ||
            stateMachine->is("strokeEngine.speedCheck"_s));
}

// True while Streaming owns the machine (any sub-state).
inline bool inStreaming() {
    using namespace sml;
    return stateMachine != nullptr &&
           (stateMachine->is("streaming"_s) ||
            stateMachine->is("streaming.preflight"_s) ||
            stateMachine->is("streaming.idle"_s));
}

// Motion targets are only accepted once the streaming task is actually
// consuming the queue, so they never pile up while preflight is pending.
inline bool inStreamingIdle() {
    using namespace sml;
    return stateMachine != nullptr && stateMachine->is("streaming.idle"_s);
}

// True while Advanced Penetration owns the machine (any sub-state).
inline bool inAdvancedPenetration() {
    using namespace sml;
    return stateMachine != nullptr &&
           (stateMachine->is("advancedPenetration"_s) ||
            stateMachine->is("advancedPenetration.preflight"_s) ||
            stateMachine->is("advancedPenetration.idle"_s) ||
            stateMachine->is("advancedPenetration.presets"_s));
}

inline bool inPlayMode() { return inStrokeEngine() || inStreaming(); }

// True while the device is sitting in either menu (root or Settings).
inline bool inMenu() {
    using namespace sml;
    return stateMachine != nullptr &&
           (stateMachine->is("menu.idle"_s) ||
            stateMachine->is("menu.settings"_s));
}

/**
 * Whether a legacy-channel command may execute in the current state.
 * Reads are not commands and are never gated.
 */
inline bool isCommandAllowed(Commands command) {
    switch (command) {
        case Commands::goToMenu:
            // Emergency stop: accepted from any state.
            return true;
        case Commands::goToStrokeEngine:
        case Commands::goToStreaming:
        case Commands::goToAdvancedPenetration:
            // Mode selection mirrors a menu button press.
            return inMenu();
        case Commands::setSpeed:
        case Commands::setMaxPosition:
        case Commands::setMinPosition:
        case Commands::setDepth:
        case Commands::setStroke:
        case Commands::setSensation:
            return inPlayMode();
        case Commands::setPattern:
            return inStrokeEngine();
        case Commands::setBuffer:
            // The latency buffer is only consumed by the streaming task.
            return inStreaming();
        case Commands::streamPosition:
            return inStreamingIdle();
        case Commands::setWifi:
            // Ignored on the command channel (use the WiFi characteristic).
            return true;
        case Commands::ignore:
            // Malformed or out-of-range values that slipped past the grammar.
            return false;
    }
    return false;
}

}  // namespace comms_validation

#endif  // OSSM_COMMUNICATION_VALIDATION_HPP