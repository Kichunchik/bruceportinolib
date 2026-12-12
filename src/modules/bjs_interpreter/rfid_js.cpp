// RFID / SRIX JS bindings.
//
// This port has no RFID hardware interface (REMOVE_RFID_HW_INTERFACE) and the
// TagOMatic / SRIXTool implementations are not part of it. Keep the native
// entry points as no-ops so the pre-generated mquickjs stdlib still links.
#if !defined(LITE_VERSION) && !defined(DISABLE_INTERPRETER)

#include "rfid_js.h"

#define RFID_JS_STUB(name)                                                                        \
    extern "C" JSValue name(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {         \
        (void)ctx;                                                                                \
        (void)this_val;                                                                           \
        (void)argc;                                                                               \
        (void)argv;                                                                               \
        return JS_NewBool(false);                                                                 \
    }

RFID_JS_STUB(native_rfidRead)
RFID_JS_STUB(native_rfidReadUID)
RFID_JS_STUB(native_rfidWrite)
RFID_JS_STUB(native_rfidSave)
RFID_JS_STUB(native_rfidLoad)
RFID_JS_STUB(native_rfidClear)
RFID_JS_STUB(native_rfid_AddMifareKey)
RFID_JS_STUB(native_srixRead)
RFID_JS_STUB(native_srixWrite)
RFID_JS_STUB(native_srixSave)
RFID_JS_STUB(native_srixLoad)
RFID_JS_STUB(native_srixClear)
RFID_JS_STUB(native_srixWriteBlock)

#undef RFID_JS_STUB

#endif
