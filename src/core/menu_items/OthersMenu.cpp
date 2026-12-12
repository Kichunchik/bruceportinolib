#include "OthersMenu.h"

#include "../display.h"
#include "../utils.h"
#include "../../modules/others/qrcode_menu.h"
#include "../../modules/others/timer.h"
#include <globals.h>

void OthersMenu::optionsMenu() {
    options = {
        {"QR Codes", qrcode_menu},
        {"Timer", []() { Timer(); }},
    };
    addOptionToMainMenu();
    loopOptions(options, MENU_TYPE_SUBMENU, "Other");
}

void OthersMenu::drawIcon(float scale) {
    clearIconArea();
    const int radius = max(5, (int)(scale * 8));
    const int color = bruceConfig.priColor;
    tft.drawCircle(iconCenterX, iconCenterY, radius * 2, color);
    tft.drawCircle(iconCenterX, iconCenterY, radius, color);
    tft.drawLine(iconCenterX - radius / 2, iconCenterY, iconCenterX + radius / 2, iconCenterY, color);
    tft.drawLine(iconCenterX, iconCenterY - radius / 2, iconCenterX, iconCenterY + radius / 2, color);
}
