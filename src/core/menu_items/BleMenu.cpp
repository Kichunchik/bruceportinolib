#include "BleMenu.h"
#include "../display.h"
#include "../utils.h"
#include "../mykeyboard.h"
#include "../../modules/badusb_ble/ducky_typer.h"
#include "../../modules/ble/ble_common.h"
#include "../../modules/ble/ble_ninebot.h"
#include "../../modules/ble/ble_sniffer.h"
#include "../../modules/ble/ble_spam.h"
#if !defined(LITE_VERSION)
#include "../../modules/ble/BLE_Suite.h"
#endif
#include <globals.h>

void BleMenu::optionsMenu() {
    options.clear();
#if !defined(LITE_VERSION)
    if (BLEConnected) {
        options.push_back({"Disconnect", [=]() {
                               BLEDevice::deinit();
                               BLEConnected = false;
                               delete hid_ble;
                               hid_ble = nullptr;
                           }});
    }
#endif
    options.push_back({"BLE Scan", ble_scan});
    options.push_back({"BLE Send (UART)", disPlayBLESend});
    options.push_back({"BLE Sniffer", BLE_SnifferMenu});
#if !defined(LITE_VERSION)
    options.push_back({"Media Cmds", [=]() { MediaCommands(hid_ble, true); }});
    options.push_back({"iBeacon", [=]() {
                           ibeacon("Bruce", "e4c159a0-8c82-11e6-bdf4-0800200c9a66", 0x004C);
                       }});
    options.push_back({"Bad BLE", [=]() { ducky_setup(hid_ble, true); }});
    options.push_back({"BLE Keyboard", [=]() { ducky_keyboard(hid_ble, true); }});
#endif
    options.push_back({"BLE Spam", [=]() { spamMenu(); }});
#if !defined(LITE_VERSION)
    options.push_back({"BLE Suite", [=]() { BleSuiteMenu(); }});
    options.push_back({"Ninebot", [=]() { BLENinebot(); }});
    options.push_back({"Presenter mode", [=]() { PresenterMode(hid_ble, true); }});
#endif
    options.push_back({"Device name", [this]() { setBleNameMenu(); }});

    addOptionToMainMenu();

    loopOptions(options, MENU_TYPE_SUBMENU, "Bluetooth", 0, false);
}

void BleMenu::setBleNameMenu() {
    String name = keyboard(bruceConfigPins.bleName, 30, "BLE device name");
    if (name.length() == 0 || name == "\x1B") return;
    bruceConfigPins.setBleName(name);
    displayInfo("BLE name saved", true);
}

void BleMenu::drawIcon(float scale) {
    clearIconArea();
    const int halfH = max(14, (int)(scale * 26));
    const int halfW = max(10, (int)(scale * 20));
    const int stroke = max(2, (int)(scale * 3.0f));
    const int cx = iconCenterX;
    const int cy = iconCenterY;
    const int color = bruceConfig.priColor;

    // Correct Bluetooth rune: vertical stave plus two chevrons meeting at the
    // middle. The previous version put the middle joint below centre and ran
    // the last diagonal back to the top, which is why half the glyph looked
    // collapsed onto the other half.
    const int topX = cx, topY = cy - halfH;
    const int botX = cx, botY = cy + halfH;
    const int upX = cx + halfW, upY = cy - halfH / 2;
    const int loX = cx + halfW, loY = cy + halfH / 2;
    const int midX = cx, midY = cy;

    tft.drawWideLine(topX, topY, upX, upY, stroke, color, color);
    tft.drawWideLine(upX, upY, midX, midY, stroke, color, color);
    tft.drawWideLine(midX, midY, loX, loY, stroke, color, color);
    tft.drawWideLine(loX, loY, botX, botY, stroke, color, color);
    tft.drawWideLine(topX, topY, botX, botY, stroke, color, color);

    // Round joins hide the flat caps where the diagonals meet the stave.
    const int r = max(1, stroke / 2);
    tft.fillCircle(topX, topY, r, color);
    tft.fillCircle(upX, upY, r, color);
    tft.fillCircle(midX, midY, r, color);
    tft.fillCircle(loX, loY, r, color);
    tft.fillCircle(botX, botY, r, color);
}
