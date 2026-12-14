#ifndef __MAIN_MENU_H__
#define __MAIN_MENU_H__

#include <MenuItemInterface.h>

#include "menu_items/BleMenu.h"
#include "menu_items/ClockMenu.h"
#include "menu_items/ConfigMenu.h"
#include "menu_items/FileMenu.h"
#include "menu_items/IRMenu.h"
#include "menu_items/NRF24Menu.h"
#include "menu_items/OthersMenu.h"
#include "menu_items/ScriptsMenu.h"
#include "menu_items/WifiMenu.h"

class MainMenu {
public:
    FileMenu fileMenu;
    ScriptsMenu scriptsMenu;
    BleMenu bleMenu;
    ClockMenu clockMenu;
    ConfigMenu configMenu;
    IRMenu irMenu;
    NRF24Menu nrf24Menu;
    OthersMenu othersMenu;
    WifiMenu wifiMenu;

    MainMenu();
    ~MainMenu();

    void begin(void);
    std::vector<MenuItemInterface *> getItems(void) { return _menuItems; }
    void hideAppsMenu();

    void drawGrid(int index);
    int gridIndexOf(MenuItemInterface *item);
    bool handleGridPageTap(int x, int y, int currentIndex, int &newIndex);

private:
    struct GridLayout {
        int x = 0;
        int y = 0;
        int cellW = 0;
        int cellH = 0;
        int cols = 1;
        int rows = 1;
        int visibleRows = 1;
        int iconBox = 0;
        int labelSize = 1;
    };

    void buildGridLayout(int itemCount);
    void drawGridCell(int index, bool selected);
    void drawGridScrollBar();

    int _currentIndex = 0;
    int _totalItems = 0;
    std::vector<MenuItemInterface *> _menuItems;

    GridLayout _grid;
    int _gridItemCount = 0;
    int _gridScroll = 0;
    int _gridLastIndex = -1;
    uint8_t _gridRotation = ROTATION;
    bool _gridRedrawAll = true;
};

extern MainMenu mainMenu;

#endif
