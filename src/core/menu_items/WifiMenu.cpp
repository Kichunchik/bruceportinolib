#include "WifiMenu.h"
#include "../display.h"
#include "../scrollableTextArea.h"
#include "../settings.h"
#include "../utils.h"
#include "../wifi/webInterface.h"
#include "../wifi/wg.h"
#include "../wifi/wifi_common.h"
#include "../wifi/wifi_mac.h"
#include "../../modules/wifi/ap_info.h"
#include "../../modules/wifi/clients.h"
#include "../../modules/wifi/evil_portal.h"
#include "../../modules/wifi/karma_attack.h"
#include "../../modules/wifi/netcut.h"
#include "../../modules/wifi/responder.h"
#include "../../modules/wifi/sdr.h"
#include "../../modules/wifi/sniffer.h"
#include "../../modules/wifi/wifite.h"
#include "../../modules/wifi/wifi_atks.h"

#ifndef LITE_VERSION
#include "../../modules/pwnagotchi/pwnagotchi.h"
#include "../../modules/wifi/channel_analyzer.h"
#if defined(CONFIG_IDF_TARGET_ESP32C5)
#include "../../modules/wifi/dual_band_analyzer.h"
#endif
#include "../../modules/wifi/jam_detect.h"
#include "../../modules/wifi/wifi_recover.h"
#endif

#include "../../modules/wifi/socks4_proxy.h"
#include "../../modules/wifi/tcp_utils.h"

// global toggle - controls whether scanNetworks includes hidden SSIDs
bool showHiddenNetworks = false;

void WifiMenu::optionsMenu() {
    returnToMenu = false;
    options.clear();

    // Port-specific quick scan (kept from the InoLib build)
    options.push_back({"Scan WiFi", [=]() {
                           wifi_mode_t previousMode = WiFi.getMode();
                           if (previousMode == WIFI_MODE_NULL) WiFi.mode(WIFI_MODE_STA);
                           displayTextLine("Scanning WiFi...");
                           int count = WiFi.scanNetworks(false, showHiddenNetworks);
                           if (count <= 0) {
                               WiFi.scanDelete();
                               if (previousMode == WIFI_MODE_NULL) WiFi.mode(WIFI_MODE_NULL);
                               displayInfo(count == 0 ? "No networks found" : "WiFi scan failed", true);
                               return;
                           }

                           std::vector<Option> networks;
                           networks.reserve(count);
                           for (int i = 0; i < count; ++i) {
                               String ssid = WiFi.SSID(i);
                               if (ssid.isEmpty()) ssid = "<hidden>";
                               String bssid = WiFi.BSSIDstr(i);
                               int rssi = WiFi.RSSI(i);
                               int channel = WiFi.channel(i);
                               wifi_auth_mode_t auth = WiFi.encryptionType(i);
                               String security;
                               switch (auth) {
                                   case WIFI_AUTH_OPEN: security = "Open"; break;
                                   case WIFI_AUTH_WEP: security = "WEP"; break;
                                   case WIFI_AUTH_WPA_PSK: security = "WPA"; break;
                                   case WIFI_AUTH_WPA2_PSK: security = "WPA2"; break;
                                   case WIFI_AUTH_WPA_WPA2_PSK: security = "WPA/WPA2"; break;
                                   case WIFI_AUTH_WPA3_PSK: security = "WPA3"; break;
                                   case WIFI_AUTH_WPA2_WPA3_PSK: security = "WPA2/WPA3"; break;
                                   default: security = "Other"; break;
                               }
                               String label = ssid + "  " + String(rssi) + "dBm CH" + String(channel);
                               String details = "SSID: " + ssid + "\nBSSID: " + bssid + "\nSignal: " +
                                                String(rssi) + " dBm\nChannel: " + String(channel) +
                                                "\nSecurity: " + security;
                               networks.push_back({label.c_str(), [details]() {
                                                       ScrollableTextArea area("WiFi network");
                                                       area.fromString(details);
                                                       area.show();
                                                   }});
                           }
                           WiFi.scanDelete();
                           if (previousMode == WIFI_MODE_NULL) WiFi.mode(WIFI_MODE_NULL);
                           loopOptions(networks, MENU_TYPE_SUBMENU, "WiFi Scan");
                       }});

    if (!WiFi.isConnected() && !WiFi.AP.started()) {
        options.push_back({"Connect to Wifi", lambdaHelper(wifiConnectMenu, WIFI_STA)});
        options.push_back({"Start WiFi AP", [=]() {
                               wifiConnectMenu(WIFI_AP);
                               displayInfo("pwd: " + bruceConfig.wifiAp.pwd, true);
                           }});
    }
    if (WiFi.getMode() != WIFI_MODE_NULL) options.push_back({"Turn Off WiFi", wifiDisconnect});
    if ((WiFi.getMode() & WIFI_MODE_STA) && WiFi.isConnected())
        options.push_back({"AP info", displayAPInfo});

    options.push_back({"Wifi Atks", wifi_atk_menu});
    options.push_back({"Evil Portal", [=]() { EvilPortal(); }});
    options.push_back({"NetCut", [=]() { netcutMenu(); }});

#ifndef LITE_VERSION
    options.push_back({"Listen TCP", listenTcpPort});
    options.push_back({"Client TCP", clientTCP});
    options.push_back({"SOCKS4 Proxy", []() { socks4Proxy(1080); }});
    options.push_back({"TelNET", telnet_setup});
    options.push_back({"SSH", lambdaHelper(ssh_setup, String(""))});
    options.push_back({"Sniffer", sniffer_setup});
    options.push_back({"Channel Analyzer", channel_analyzer_setup});
#if defined(CONFIG_IDF_TARGET_ESP32C5)
    options.push_back({"Dual Band Analyzer", dual_band_analyzer_setup});
#endif
    options.push_back({"Jam Detect", jam_detect_setup});
#if defined(CONFIG_IDF_TARGET_ESP32S3) && !defined(BRUCE_NO_SDR_JAMMER)
    options.push_back({"SDR", sdr_menu});
#endif
#if !defined(BRUCE_DISABLE_WIREGUARD)
    options.push_back({"Wireguard", wg_setup});
#endif
    options.push_back({"Responder", responder});
    options.push_back({"Brucegotchi", brucegotchi_start});
#if defined(CONFIG_IDF_TARGET_ESP32S3)
    options.push_back({"WiFite", wifite_menu});
#endif
    options.push_back({"WiFi Pass Recovery", wifi_recover_menu});
#endif

    options.push_back({"Config", [this]() { configMenu(); }});

    addOptionToMainMenu();

    loopOptions(options, MENU_TYPE_SUBMENU, "WiFi");

    options.clear();
}

void WifiMenu::configMenu() {
    std::vector<Option> wifiOptions;

    wifiOptions.push_back({"Change MAC", wifiMACMenu});
    wifiOptions.push_back({"Add Evil Wifi", addEvilWifiMenu});
    wifiOptions.push_back({"Remove Evil Wifi", removeEvilWifiMenu});
    wifiOptions.push_back({bruceConfig.TerminalLog ? "SSH/Telnet Log OFF" : "SSH/Telnet Log ON", [this]() {
                               bruceConfig.setTerminalLog(!bruceConfig.TerminalLog);
                               configMenu();
                           }});

    // Evil Wifi Settings submenu
    wifiOptions.push_back({"Evil Wifi Settings", [this]() {
                               std::vector<Option> evilOptions;

                               evilOptions.push_back({"Set Gateway IP", setEvilGatewayIp});
                               evilOptions.push_back({"Password Mode", setEvilPasswordMode});
                               evilOptions.push_back({"Rename /creds", setEvilEndpointCreds});
                               evilOptions.push_back({"Allow /creds access", setEvilAllowGetCreds});
                               evilOptions.push_back({"Rename /ssid", setEvilEndpointSsid});
                               evilOptions.push_back({"Allow /ssid access", setEvilAllowSetSsid});
                               evilOptions.push_back({"Display endpoints", setEvilAllowEndpointDisplay});
                               evilOptions.push_back({"Back", [this]() { configMenu(); }});
                               loopOptions(evilOptions, MENU_TYPE_SUBMENU, "Evil Wifi Settings");
                           }});

    {
        String hidden__wifi_option = String("Hidden Networks:") + (showHiddenNetworks ? "ON" : "OFF");

        Option opt(hidden__wifi_option.c_str(), [this]() {
            showHiddenNetworks = !showHiddenNetworks;
            displayInfo(String("Hidden Networks:") + (showHiddenNetworks ? "ON" : "OFF"), true);
            configMenu();
        });

        wifiOptions.push_back(opt);
    }
    wifiOptions.push_back({"Back", [this]() { optionsMenu(); }});
    loopOptions(wifiOptions, MENU_TYPE_SUBMENU, "WiFi Config");
}

void WifiMenu::drawIcon(float scale) {
    clearIconArea();
    int deltaY = scale * 20;
    int radius = scale * 6;

    tft.fillCircle(iconCenterX, iconCenterY + deltaY, radius, bruceConfig.priColor);
    tft.drawArc(
        iconCenterX,
        iconCenterY + deltaY,
        deltaY + radius,
        deltaY,
        130,
        230,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );
    tft.drawArc(
        iconCenterX,
        iconCenterY + deltaY,
        2 * deltaY + radius,
        2 * deltaY,
        130,
        230,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );
}
