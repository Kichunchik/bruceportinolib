#include "startup_app.h"

#include "settings.h"
#include <globals.h>

StartupApp::StartupApp() { _startupApps["Clock"] = []() { runClockLoop(); }; }

bool StartupApp::startApp(const String &appName) const {
    auto it = _startupApps.find(appName);
    if (it == _startupApps.end()) {
        Serial.println("Invalid startup app: " + appName);
        return false;
    }

    it->second();
    delay(200);
    tft.fillScreen(bruceConfig.bgColor);
    return true;
}

std::vector<String> StartupApp::getAppNames() const {
    std::vector<String> keys;
    for (const auto &pair : _startupApps) keys.push_back(pair.first);
    return keys;
}
