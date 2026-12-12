// Shim so arduino-cli compiles the BruceHAL SD card implementation that lives
// outside src/ (libraries/HAL/sd_card). Same pattern as vendor_tft_espi.cpp.
// USE_SD_MMC is intentionally not defined, so SD.cpp is the SPI variant.
#include "../libraries/HAL/sd_card/SD.cpp"
