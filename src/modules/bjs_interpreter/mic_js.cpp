// Mic JS bindings.
//
// This port has no microphone/I2S-FFT driver (the fft.h dependency is not
// vendored), so the native entry points are kept as no-ops. They must still
// exist because the pre-generated mquickjs stdlib references their symbols.
#if !defined(LITE_VERSION) && !defined(DISABLE_INTERPRETER)

#include "mic_js.h"

extern "C" JSValue native_micRecordWav(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    (void)ctx;
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_NewBool(false);
}

extern "C" JSValue native_micCaptureSamples(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    (void)ctx;
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_NewBool(false);
}

#endif
