#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include "core/display.h"
#include <globals.h>
#include <interface.h>
#include "hal/bright/bright.h"

namespace {
constexpr int kTouchPins[4] = {13, 14, 27, 32}; // left, up, right, down
constexpr int kBootPin = 0;
constexpr int kIrTxPin = 26;
constexpr int kBacklightPin = 17;

float touchBaseline[4] = {50, 50, 50, 50};
uint8_t touchDebounce[4] = {0, 0, 0, 0};
bool touchLatched[4] = {false, false, false, false};
unsigned long touchReleasedAt[4] = {0, 0, 0, 0};
bool bootWasDown = false;
bool bootLongPressSent = false;
unsigned long bootDownAt = 0;

int readTouchMedian(int pin) {
    int samples[5];
    for (int i = 0; i < 5; ++i) {
        samples[i] = touchRead(pin);
        delayMicroseconds(200);
    }
    for (int i = 1; i < 5; ++i) {
        int value = samples[i];
        int j = i - 1;
        while (j >= 0 && samples[j] > value) {
            samples[j + 1] = samples[j];
            --j;
        }
        samples[j + 1] = value;
    }
    return samples[2];
}

void calibrateCapacitiveKeys() {
    for (int i = 0; i < 4; ++i) {
        uint32_t sum = 0;
        int valid = 0;
        for (int n = 0; n < 12; ++n) {
            int value = readTouchMedian(kTouchPins[i]);
            if (value > 5) { sum += value; ++valid; }
            delay(5);
        }
        touchBaseline[i] = valid ? (float)sum / valid : 50.0f;
    }
}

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
} // namespace

void _setup_gpio() {
    bruceConfigPins.rotation = ROTATION;
    bruceConfigPins.irTx = kIrTxPin;
    bruceConfigPins.irRx = GPIO_NUM_NC;
    bruceConfigPins.rfTx = GPIO_NUM_NC;
    bruceConfigPins.rfRx = GPIO_NUM_NC;
    bruceConfigPins.i2c_bus = {(gpio_num_t)21, (gpio_num_t)22};
    bruceConfigPins.sys_i2c = {(gpio_num_t)21, (gpio_num_t)22};
    bruceConfigPins.uart_bus = {(gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC};
    bruceConfigPins.gps_bus = {(gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC};
    bruceConfigPins.badusb_bus = {(gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC};
    bruceConfigPins.outer_bus = {(gpio_num_t)18, (gpio_num_t)19, (gpio_num_t)23, (gpio_num_t)GPIO_NUM_NC};
    bruceConfigPins.CC1101_bus = {
        (gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC,
        (gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC
    };
    bruceConfigPins.NRF24_bus = {
        (gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC,
        (gpio_num_t)GPIO_NUM_NC, (gpio_num_t)GPIO_NUM_NC
    };
    pinMode(kBootPin, INPUT_PULLUP);
    pinMode(kBacklightPin, OUTPUT);
    pinMode(kIrTxPin, OUTPUT);
    digitalWrite(kIrTxPin, LOW);
    calibrateCapacitiveKeys();
}

void _post_setup_gpio() {
    hal_bright_attach(kBacklightPin);
    hal_bright_set(kBacklightPin, 100);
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

    for (int i = 0; i < 4; ++i) {
        const int value = readTouchMedian(kTouchPins[i]);
        const int threshold = max(5, (int)(touchBaseline[i] * 0.48f));
        if (value >= 2 && value < threshold) {
            if (touchDebounce[i] < 8) ++touchDebounce[i];
            if (touchDebounce[i] == 3 && !touchLatched[i] && now - touchReleasedAt[i] > 220) {
                touchLatched[i] = true;
                sendKeyEvent(i);
            }
        } else {
            touchDebounce[i] = 0;
            if (touchLatched[i] && value > threshold + 5) {
                touchLatched[i] = false;
                touchReleasedAt[i] = now;
            } else if (!touchLatched[i] && value > touchBaseline[i] * 0.75f) {
                touchBaseline[i] = touchBaseline[i] * 0.985f + (float)value * 0.015f;
            }
        }
    }
}

int getBattery() { return 0; }
bool isCharging() { return false; }
void powerOff() { esp_deep_sleep_start(); }
void goToDeepSleep() { esp_deep_sleep_start(); }
void checkReboot() {}
