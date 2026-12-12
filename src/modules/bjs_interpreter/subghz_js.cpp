// SubGHz (CC1101) JS bindings.
//
// This port has no CC1101/RF module driver (ELECHOUSE_CC1101 is not vendored),
// so the native entry points are kept as no-ops. They must still exist because
// the pre-generated mquickjs stdlib references their symbols.
#if !defined(LITE_VERSION) && !defined(DISABLE_INTERPRETER)

#include "subghz_js.h"

#define SUBGHZ_STUB_BOOL(name)                                                                    \
    extern "C" JSValue name(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {         \
        (void)ctx;                                                                                \
        (void)this_val;                                                                           \
        (void)argc;                                                                               \
        (void)argv;                                                                               \
        return JS_NewBool(false);                                                                 \
    }

SUBGHZ_STUB_BOOL(native_subghzTransmitFile)
SUBGHZ_STUB_BOOL(native_subghzTransmit)
SUBGHZ_STUB_BOOL(native_subghzProtoTransmit)
SUBGHZ_STUB_BOOL(native_subghzTxSetup)
SUBGHZ_STUB_BOOL(native_subghzTxPulses)

extern "C" JSValue native_subghzRead(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    (void)ctx;
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_NewString(ctx, "");
}

extern "C" JSValue native_subghzReadRaw(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_NewString(ctx, "");
}

extern "C" JSValue native_subghzProtoInfo(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_NewString(ctx, "{}");
}

extern "C" JSValue
native_subghzProtoDecode(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_NewString(ctx, "{\"ok\":false}");
}

extern "C" JSValue
native_subghzProtoEncode(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_NewString(ctx, "{\"ok\":false}");
}

extern "C" JSValue
native_subghzSetFrequency(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    (void)ctx;
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_UNDEFINED;
}

extern "C" JSValue native_subghzTxEnd(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    (void)ctx;
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_UNDEFINED;
}

#undef SUBGHZ_STUB_BOOL

#endif
