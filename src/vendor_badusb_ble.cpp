// Shim so arduino-cli compiles the Bad_Usb_Lib sources that live outside src/.
// The project already uses this pattern (src/vendor_tft_espi.cpp, etc.).
#include "../libraries/Bad_Usb_Lib/BleKeyboard.cpp"
