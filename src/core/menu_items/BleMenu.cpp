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
    const int halfH = max(12, (int)(scale * 25));
    const int halfW = max(8, (int)(scale * 15));
    const int stroke = max(1, (int)(scale * 2.2f));
    const int cx = iconCenterX;
    const int cy = iconCenterY;
    const int color = bruceConfig.priColor;

    // Compact, right-facing Bluetooth rune with balanced strokes.
    tft.drawWideLine(cx, cy - halfH, cx, cy + halfH, stroke, color, color);
    tft.drawWideLine(cx, cy - halfH, cx + halfW, cy - halfH / 3, stroke, color, color);
    tft.drawWideLine(cx + halfW, cy - halfH / 3, cx, cy + halfH / 3, stroke, color, color);
    tft.drawWideLine(cx, cy + halfH / 3, cx + halfW, cy + halfH, stroke, color, color);
    tft.drawWideLine(cx + halfW, cy + halfH, cx, cy - halfH, stroke, color, color);
}
