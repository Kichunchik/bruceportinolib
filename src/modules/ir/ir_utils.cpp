#include "ir_utils.h"

#if defined(BRUCE_INOLIB_BOARD)
void checkIrTxPin() {
    if (bruceConfigPins.irTx != 26) bruceConfigPins.setIrTxPin(26);
}
#endif

void setup_ir_pin(int pin, uint8_t mode) {
    if (bruceConfigPins.SDCARD_bus.checkConflict(pin)) sdcardSPI.end();
    gpio_reset_pin((gpio_num_t)pin);
    pinMode(pin, mode);
}
