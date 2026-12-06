#ifndef OSSM_PAGES_API_KEY_H
#define OSSM_PAGES_API_KEY_H

namespace pages {

/**
 * Draw the API key page showing the current HTTP API key.
 * Click (or long press) exits back to the menu; double click rotates
 * the key (persisted in NVS) and redraws this page with the new key.
 */
void drawApiKey();

}  // namespace pages

#endif  // OSSM_PAGES_API_KEY_H