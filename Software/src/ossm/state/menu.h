#ifndef OSSM_STATE_MENU_H
#define OSSM_STATE_MENU_H

#include "MenuItems.h"

/**
 * Menu state - tracks current menu selection.
 *
 * Which menu is visible (root vs Settings) is owned by the state machine
 * ("menu.idle" vs "menu.settings"); only the highlighted option lives here.
 */
struct MenuState {
    Menu currentOption = Menu::StrokeEngine;
};

extern MenuState menuState;

#endif  // OSSM_STATE_MENU_H
