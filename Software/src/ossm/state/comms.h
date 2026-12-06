#ifndef OSSM_STATE_COMMS_H
#define OSSM_STATE_COMMS_H

#include <Arduino.h>

/**
 * Communication state shared by the remote interfaces (BLE and HTTP).
 * Tracks whether the speed setpoint was last commanded by a remote client
 * (trusted, bypasses knob smoothing) rather than the physical speed knob.
 */
struct CommsState {
    bool lastSpeedCommandWasRemote = false;
};

extern CommsState commsState;

// Helpers for querying/clearing the remote-speed provenance flag
inline bool wasLastSpeedCommandFromRemote(bool andReset = false) {
    if (andReset) {
        bool temp = commsState.lastSpeedCommandWasRemote;
        commsState.lastSpeedCommandWasRemote = false;
        return temp;
    }
    return commsState.lastSpeedCommandWasRemote;
}

inline void resetLastSpeedCommandWasRemote() {
    commsState.lastSpeedCommandWasRemote = false;
}

#endif  // OSSM_STATE_COMMS_H
