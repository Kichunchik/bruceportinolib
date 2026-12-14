#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include "core/display.h"
#include <globals.h>
#include <interface.h>
#include "hal/bright/bright.h"

namespace {
// Physical left/up/right/down tactile buttons, then OK and Back.
constexpr int kButtonPins[6] = {13, 14, 27, 32, 25, 33};
constexpr int kBootPin = 0;
constexpr int kIrTxPin = 26;
constexpr int kBacklightPin = 17;
constexpr unsigned long kDebounceMs = 25; // стабильность входа

struct ButtonState {
    bool raw = false;     // last sample
    bool stable = false;  // debounced state
    unsigned long changedAt = 0;
};
ButtonState buttons[6];

bool bootWasDown = false;
bool bootLongPressSent = false;
unsigned long bootDownAt = 0;

void sendKeyEvent(int index) {
    // The pin order is physical: left, top, right, bottom. Rotate its logical
    // direction with the landscape display so the controls stay intuitive.
    switch (bruceConfigPins.rotation & 0x03) {
        case 1:
            if (index == 0) DownPress = true;
            else if (index == 1) PrevPress = true;
            else if (index == 2) UpPress = true;
            else NextPress = true;
            break;
        case 2:
            if (index == 0) NextPress = true;
            else if (index == 1) DownPress = true;
            else if (index == 2) PrevPress = true;
            else UpPress = true;
            break;
        case 3:
            if (index == 0) DownPress = true;
            else if (index == 1) PrevPress = true;
            else if (index == 2) UpPress = true;
            else NextPress = true;
            break;
        default:
            if (index == 0) PrevPress = true;
            else if (index == 1) UpPress = true;
            else if (index == 2) NextPress = true;
            else DownPress = true;
            break;
    }
    AnyKeyPress = true;
    wakeUpScreen();
}

void sendButtonEvent(int index) {
    if (index < 4) {
        sendKeyEvent(index);
        return;
    }
    if (index == 4) SelPress = true;
    else EscPress = true;
    AnyKeyPress = true;
    wakeUpScreen();
}
} // namespace

void _setup_gpio() {
    bruceConfigPins.rotation = ROTATION;
    bruceConfigPins.irTx = kIrTxPin;
    bruceConfigPins.irRx = GPIO_NUM_NC;
    bruceConfigPins.rfTx = GPIO_NUM_NC;
    bruceConfigPins.rfRx = GPIO_NUM_NC;
    bruceConfigPins.i2c_bus = {(gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC};
    bruceConfigPins.sys_i2c = {(gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC};
    bruceConfigPins.uart_bus = {(gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC};
    bruceConfigPins.gps_bus = {(gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC};
    bruceConfigPins.badusb_bus = {(gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC};
    bruceConfigPins.outer_bus = {(gpio_num_t)18, (gpio_num_t)19, (gpio_num_t)23, (gpio_num_t)GPIO_NUM_NC};
    bruceConfigPins.CC1101_bus = {
        (gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC,
        (gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC
    };
    // NRF24L01+PA+LNA on its own HSPI bus: sck 22, miso 34, mosi 21, cs 15, ce 2.
    bruceConfigPins.NRF24_bus = {
        (gpio_num_t)22, (gpio_num_t)34, (gpio_num_t)21, (gpio_num_t)15, (gpio_num_t)2
    };
    pinMode(kBootPin, INPUT_PULLUP);
    pinMode(kBacklightPin, OUTPUT);
    pinMode(kIrTxPin, OUTPUT);
    digitalWrite(kIrTxPin, LOW);
    for (int i = 0; i < 6; ++i) { pinMode(kButtonPins[i], INPUT_PULLUP); }
}

void _post_setup_gpio() {
    hal_bright_attach(kBacklightPin);
    hal_bright_set(kBacklightPin, 100);

    // An earlier build persisted the wrong NRF24 pins (the display bus, 18/19/23)
    // into /brucePins.conf, and that file overrides the board defaults at boot.
    // Migrate exactly that stale set to the real HSPI wiring once.
    if (bruceConfigPins.NRF24_bus.sck == (gpio_num_t)18 &&
        bruceConfigPins.NRF24_bus.miso == (gpio_num_t)19 &&
        bruceConfigPins.NRF24_bus.mosi == (gpio_num_t)23) {
        bruceConfigPins.NRF24_bus = {
            (gpio_num_t)22, (gpio_num_t)34, (gpio_num_t)21, (gpio_num_t)15, (gpio_num_t)2
        };
        bruceConfigPins.saveFile();
    }

    // NRF24 owns GPIO21/22 on this board (HSPI MOSI/SCK). An older config may
    // still have the system/ Grove I2C bus on the same pins, which would fight
    // the radio, so clear it once and persist.
    const bool i2cOnNrf =
        (bruceConfigPins.i2c_bus.sda == (gpio_num_t)21 && bruceConfigPins.i2c_bus.scl == (gpio_num_t)22) ||
        (bruceConfigPins.i2c_bus.sda == (gpio_num_t)22 && bruceConfigPins.i2c_bus.scl == (gpio_num_t)21);
    if (i2cOnNrf) {
        bruceConfigPins.i2c_bus = {(gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC};
        bruceConfigPins.sys_i2c = {(gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC};
        bruceConfigPins.saveFile();
    }

    // This board spent a while with noisy button wires, and phantom presses
    // could flip "InstaBoot" on by accident. That setting skips the whole boot
    // animation, so the device only showed the "Booting" text and jumped
    // straight to the menu. Undo it exactly once: the marker file keeps a later
    // deliberate choice intact.
    static const char *kSplashMarker = "/bootsplash.v1";
    if (!LittleFS.exists(kSplashMarker)) {
        if (bruceConfig.instantBoot) {
            bruceConfig.instantBoot = 0;
            bruceConfig.saveFile();
        }
        File marker = LittleFS.open(kSplashMarker, FILE_WRITE);
        if (marker) {
            marker.print("1");
            marker.close();
        }
    }
}

void _setBrightness(uint8_t percent) { hal_bright_set(kBacklightPin, percent); }

void InputHandler(void) {
    const unsigned long now = millis();
    const bool bootPressed = digitalRead(kBootPin) == LOW;
    if (bootPressed && !bootWasDown) {
        bootWasDown = true;
        bootLongPressSent = false;
        bootDownAt = now;
    } else if (bootPressed && bootWasDown && !bootLongPressSent && now - bootDownAt >= 650) {
        bootLongPressSent = true;
        EscPress = true;
        LongPress = true;
        AnyKeyPress = true;
    } else if (!bootPressed && bootWasDown) {
        bootWasDown = false;
        if (!bootLongPressSent && now - bootDownAt >= 35) {
            SelPress = true;
            AnyKeyPress = true;
            wakeUpScreen();
        }
    }

    for (int i = 0; i < 6; ++i) {
        const bool raw = digitalRead(kButtonPins[i]) == LOW;
        ButtonState &st = buttons[i];
        if (raw != st.raw) {
            st.raw = raw;
            st.changedAt = now;
        }

        // Plain debounce: the buttons are soldered now, so the aggressive
        // periodic-noise detector is gone and short taps stay responsive.
        if (now - st.changedAt < kDebounceMs || raw == st.stable) continue;
        st.stable = raw;
        if (raw) sendButtonEvent(i);
    }
}

int getBattery() { return 0; }
bool isCharging() { return false; }
void powerOff() { esp_deep_sleep_start(); }
void goToDeepSleep() { esp_deep_sleep_start(); }
void checkReboot() {}
