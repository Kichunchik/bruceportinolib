#if !defined(LITE_VERSION) && !defined(DISABLE_INTERPRETER)
#include "ir_js.h"

#include "../ir/custom_ir.h"

#include "helpers_js.h"

// Module registration is performed in `mqjs_stdlib.c`.

JSValue native_irTransmitFile(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    if (argc < 1 || !JS_IsString(ctx, argv[0]))
        return JS_ThrowTypeError(ctx, "irTransmitFile(filename:string) required");
    FileParamsJS file = js_get_path_from_params(ctx, argv, true, true);
    bool hideDefaultUI = false;
    if (argc > 1 && JS_IsBool(argv[1])) hideDefaultUI = JS_ToBool(ctx, argv[1]);
    bool r = txIrFile(file.fs, file.path, hideDefaultUI);
    return JS_NewBool(r);
}

JSValue native_irTransmit(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    if (argc < 1 || !JS_IsString(ctx, argv[0]))
        return JS_ThrowTypeError(ctx, "irTransmit(data:string,protocol?:string,bits?:int) required");
    JSCStringBuf sb;
    const char *data = JS_ToCString(ctx, argv[0], &sb);
    const char *protocol = "NEC";
    if (argc > 1 && JS_IsString(ctx, argv[1])) { protocol = JS_ToCString(ctx, argv[1], &sb); }
    int bits = 32;
    if (argc > 2 && JS_IsNumber(ctx, argv[2])) JS_ToInt32(ctx, &bits, argv[2]);
    bool r = sendDecodedCommand(protocol, data, bits);
    return JS_NewBool(r);
}

JSValue native_irRead(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    // IR receive is not part of this port (no IrRead implementation).
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_NewString(ctx, "");
}

JSValue native_irReadRaw(JSContext *ctx, JSValue *this_val, int argc, JSValue *argv) {
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_NewString(ctx, "");
}

#endif

