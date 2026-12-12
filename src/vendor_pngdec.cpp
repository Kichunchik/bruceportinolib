// Shim so arduino-cli compiles the vendored PNGdec decoder (libraries/PNGdec).
// display.cpp (PNGDraw/drawPNG) needs these symbols; the zlib parts are built
// by the vendor_png_zlib_*.c shims.
#include "../libraries/PNGdec/src/PNGdec.cpp"
