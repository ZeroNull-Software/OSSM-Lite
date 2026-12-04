#ifndef OSSM_COMMS_H
#define OSSM_COMMS_H

/**
 * One-shot bring-up of the communication services (BLE, WiFi, HTTP API).
 *
 * startCommunicationServices() spawns a dedicated task that runs
 * initNimble(), initWM() and initHttpServer() exactly once and returns
 * immediately. communicationServicesReady() reports when all three have
 * been initialized.
 *
 * The splash page (pages::drawHello) starts the bring-up once the splash
 * animation has rendered and settled, and holds the finished splash until
 * the services are ready before handing over to homing. This guarantees
 * the radios and the HTTP API are up before any motion mode is entered,
 * including the auto-boot straight into the stroke engine.
 */
void startCommunicationServices();
bool communicationServicesReady();

#endif  // OSSM_COMMS_H