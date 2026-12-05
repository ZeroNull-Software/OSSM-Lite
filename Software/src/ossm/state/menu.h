#ifndef OSSM_STATE_MENU_H
#define OSSM_STATE_MENU_H

#include "MenuItems.h"

/**
 * Menu state - tracks current menu selection
 */
enum MenuContext {
    MenuContextRoot,
    MenuContextMode,
    MenuContextSettings
};

struct MenuState {
    Menu currentOption = Menu::RootMode;
    MenuContext context = MenuContextRoot;
};

extern MenuState menuState;

#endif  // OSSM_STATE_MENU_H
