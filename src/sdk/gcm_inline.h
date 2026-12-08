// SuperMedo God of War Collection PC - libgcm command writers (the part of libgcm that lives in the game).
//
// libgcm builds RSX command buffers with inline functions and a few out-of-line ones the games linked
// statically (GOW1 0x234be0-0x23746c, GOW2 0x2ef5b0-0x2f1e3c, the same code). Each function here writes
// exactly the words Sony's writes in the same order: a header (count << 18) | method followed by the
// arguments. Tagged ones were checked word by word against the game's own copy (@lib lines give both
// addresses); "unverified" ones follow the RSX method definitions and the libgcm documentation but have no
// copy in the games to compare with. See docs/GCM.md for how to map inlined sequences in the renderer to
// these calls, and the method list.
//
// The writers work on a PS3-layout CellGcmContextData (begin/end/current are big-endian 32-bit pointers;
// command words are stored big-endian) and call the context callback when the words do not fit, like
// libgcm. Values are native (floats as host floats), pointers are native pointers to game memory.
#pragma once
#include "sdk/ps3_api.h"

// ---------------------------------------------------------------- constants
enum : gowc::u32 {
    CELL_GCM_LOCATION_LOCAL = 0,
    CELL_GCM_LOCATION_MAIN = 1,

    CELL_GCM_DISPLAY_HSYNC = 2,
    CELL_GCM_DISPLAY_VSYNC = 1,

    CELL_GCM_WINDOW_ORIGIN_TOP = 0,
    CELL_GCM_WINDOW_ORIGIN_BOTTOM = 1,
    CELL_GCM_WINDOW_PIXEL_CENTER_HALF = 0,
    CELL_GCM_WINDOW_PIXEL_CENTER_INTEGER = 1,

    CELL_GCM_SURFACE_PITCH = 1,          // surface type
    CELL_GCM_SURFACE_SWIZZLE = 2,
    CELL_GCM_SURFACE_CENTER_1 = 0,       // antialias
    CELL_GCM_SURFACE_X1R5G5B5_Z1R5G5B5 = 1, CELL_GCM_SURFACE_X1R5G5B5_O1R5G5B5 = 2, CELL_GCM_SURFACE_R5G6B5 = 3,
    CELL_GCM_SURFACE_X8R8G8B8_Z8R8G8B8 = 4, CELL_GCM_SURFACE_X8R8G8B8_O8R8G8B8 = 5, CELL_GCM_SURFACE_A8R8G8B8 = 8,
    CELL_GCM_SURFACE_B8 = 9, CELL_GCM_SURFACE_G8B8 = 10, CELL_GCM_SURFACE_F_W16Z16Y16X16 = 11,
    CELL_GCM_SURFACE_F_W32Z32Y32X32 = 12, CELL_GCM_SURFACE_F_X32 = 13,
    CELL_GCM_SURFACE_Z16 = 1, CELL_GCM_SURFACE_Z24S8 = 2,
    CELL_GCM_SURFACE_TARGET_NONE = 0, CELL_GCM_SURFACE_TARGET_0 = 1, CELL_GCM_SURFACE_TARGET_1 = 2,
    CELL_GCM_SURFACE_TARGET_MRT1 = 0x13, CELL_GCM_SURFACE_TARGET_MRT2 = 0x17, CELL_GCM_SURFACE_TARGET_MRT3 = 0x1f,

    CELL_GCM_CLEAR_Z = 1, CELL_GCM_CLEAR_S = 2, CELL_GCM_CLEAR_R = 0x10, CELL_GCM_CLEAR_G = 0x20,
    CELL_GCM_CLEAR_B = 0x40, CELL_GCM_CLEAR_A = 0x80, CELL_GCM_CLEAR_M = 0xf3,

    CELL_GCM_PRIMITIVE_POINTS = 1, CELL_GCM_PRIMITIVE_LINES = 2, CELL_GCM_PRIMITIVE_LINE_LOOP = 3,
    CELL_GCM_PRIMITIVE_LINE_STRIP = 4, CELL_GCM_PRIMITIVE_TRIANGLES = 5, CELL_GCM_PRIMITIVE_TRIANGLE_STRIP = 6,
    CELL_GCM_PRIMITIVE_TRIANGLE_FAN = 7, CELL_GCM_PRIMITIVE_QUADS = 8, CELL_GCM_PRIMITIVE_QUAD_STRIP = 9,
    CELL_GCM_PRIMITIVE_POLYGON = 10,
    CELL_GCM_DRAW_INDEX_ARRAY_TYPE_32 = 0, CELL_GCM_DRAW_INDEX_ARRAY_TYPE_16 = 1,

    CELL_GCM_TRANSFER_MAIN_TO_LOCAL = 0, CELL_GCM_TRANSFER_LOCAL_TO_MAIN = 1,
    CELL_GCM_TRANSFER_LOCAL_TO_LOCAL = 2, CELL_GCM_TRANSFER_MAIN_TO_MAIN = 3,
};

// error codes (cellGcm*)
enum : gowc::u32 {
    CELL_GCM_ERROR_FAILURE = 0x802100ff,
    CELL_GCM_ERROR_NO_IO_PAGE_TABLE = 0x80210001,
    CELL_GCM_ERROR_INVALID_ENUM = 0x80210002,
    CELL_GCM_ERROR_INVALID_VALUE = 0x80210003,
    CELL_GCM_ERROR_INVALID_ALIGNMENT = 0x80210004,
    CELL_GCM_ERROR_ADDRESS_OVERWRAP = 0x80210005,
};

// RSX methods (byte offsets; docs/GCM.md has the full list with what the PC renderer does with each)
enum : gowc::u32 {
    // NV406E (host FIFO)
    CELL_GCM_NV406E_SET_REFERENCE = 0x0050,
    CELL_GCM_NV406E_SET_CONTEXT_DMA_SEMAPHORE = 0x0060,
    CELL_GCM_NV406E_SEMAPHORE_OFFSET = 0x0064,
    CELL_GCM_NV406E_SEMAPHORE_ACQUIRE = 0x0068,
    CELL_GCM_NV406E_SEMAPHORE_RELEASE = 0x006c,
    // NV4097 (3D)
    CELL_GCM_NV4097_SET_CONTEXT_DMA_COLOR_B = 0x018c,
    CELL_GCM_NV4097_SET_CONTEXT_DMA_COLOR_A = 0x0194,
    CELL_GCM_NV4097_SET_CONTEXT_DMA_ZETA = 0x0198,
    CELL_GCM_NV4097_SET_CONTEXT_DMA_COLOR_C = 0x01b4,
    CELL_GCM_NV4097_SET_CONTEXT_DMA_COLOR_D = 0x01b8,
    CELL_GCM_NV4097_SET_SURFACE_CLIP_HORIZONTAL = 0x0200,
    CELL_GCM_NV4097_SET_SURFACE_FORMAT = 0x0208,
    CELL_GCM_NV4097_SET_SURFACE_COLOR_TARGET = 0x0220,
    CELL_GCM_NV4097_SET_SURFACE_PITCH_Z = 0x022c,
    CELL_GCM_NV4097_SET_SURFACE_PITCH_C = 0x0280,
    CELL_GCM_NV4097_SET_WINDOW_OFFSET = 0x02b8,
    CELL_GCM_NV4097_SET_DITHER_ENABLE = 0x0300,
    CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE = 0x0304,
    CELL_GCM_NV4097_SET_ALPHA_FUNC = 0x0308,
    CELL_GCM_NV4097_SET_BLEND_ENABLE = 0x0310,
    CELL_GCM_NV4097_SET_BLEND_FUNC_SFACTOR = 0x0314,
    CELL_GCM_NV4097_SET_BLEND_COLOR = 0x031c,
    CELL_GCM_NV4097_SET_BLEND_EQUATION = 0x0320,
    CELL_GCM_NV4097_SET_COLOR_MASK = 0x0324,
    CELL_GCM_NV4097_SET_STENCIL_TEST_ENABLE = 0x0328,
    CELL_GCM_NV4097_SET_STENCIL_MASK = 0x032c,
    CELL_GCM_NV4097_SET_STENCIL_FUNC = 0x0330,
    CELL_GCM_NV4097_SET_STENCIL_OP_FAIL = 0x033c,
    CELL_GCM_NV4097_SET_TWO_SIDED_STENCIL_TEST_ENABLE = 0x0348,
    CELL_GCM_NV4097_SET_BACK_STENCIL_MASK = 0x034c,
    CELL_GCM_NV4097_SET_BACK_STENCIL_FUNC = 0x0350,
    CELL_GCM_NV4097_SET_BACK_STENCIL_OP_FAIL = 0x035c,
    CELL_GCM_NV4097_SET_BLEND_ENABLE_MRT = 0x036c,
    CELL_GCM_NV4097_SET_COLOR_MASK_MRT = 0x0370,
    CELL_GCM_NV4097_SET_LOGIC_OP_ENABLE = 0x0374,
    CELL_GCM_NV4097_SET_LOGIC_OP = 0x0378,
    CELL_GCM_NV4097_SET_BLEND_COLOR2 = 0x037c,
    CELL_GCM_NV4097_SET_CLIP_MIN = 0x0394,
    CELL_GCM_NV4097_SET_SCISSOR_HORIZONTAL = 0x08c0,
    CELL_GCM_NV4097_SET_FOG_MODE = 0x08cc,
    CELL_GCM_NV4097_SET_FOG_PARAMS = 0x08d0,
    CELL_GCM_NV4097_SET_SHADER_PROGRAM = 0x08e4,
    CELL_GCM_NV4097_SET_VIEWPORT_HORIZONTAL = 0x0a00,
    CELL_GCM_NV4097_SET_VIEWPORT_OFFSET = 0x0a20,
    CELL_GCM_NV4097_SET_POLY_OFFSET_FILL_ENABLE = 0x0a68,
    CELL_GCM_NV4097_SET_DEPTH_FUNC = 0x0a6c,
    CELL_GCM_NV4097_SET_DEPTH_MASK = 0x0a70,
    CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE = 0x0a74,
    CELL_GCM_NV4097_SET_POLYGON_OFFSET_SCALE_FACTOR = 0x0a78,
    CELL_GCM_NV4097_SET_VERTEX_DATA_SCALED4S_M = 0x0a80,
    CELL_GCM_NV4097_SET_TRANSFORM_PROGRAM = 0x0b80,
    CELL_GCM_NV4097_SET_TEX_COORD_CONTROL = 0x0b40,
    CELL_GCM_NV4097_SET_VERTEX_DATA_ARRAY_OFFSET = 0x1680,
    CELL_GCM_NV4097_INVALIDATE_VERTEX_CACHE_FILE = 0x1710,
    CELL_GCM_NV4097_INVALIDATE_VERTEX_FILE = 0x1714,
    CELL_GCM_NV4097_SET_VERTEX_DATA_ARRAY_FORMAT = 0x1740,
    CELL_GCM_NV4097_SET_BEGIN_END = 0x1808,
    CELL_GCM_NV4097_DRAW_ARRAYS = 0x1814,
    CELL_GCM_NV4097_INLINE_ARRAY = 0x1818,
    CELL_GCM_NV4097_SET_INDEX_ARRAY_ADDRESS = 0x181c,
    CELL_GCM_NV4097_DRAW_INDEX_ARRAY = 0x1824,
    CELL_GCM_NV4097_SET_FRONT_POLYGON_MODE = 0x1828,
    CELL_GCM_NV4097_SET_CULL_FACE = 0x1830,
    CELL_GCM_NV4097_SET_FRONT_FACE = 0x1834,
    CELL_GCM_NV4097_SET_SHADE_MODE = 0x1838,
    CELL_GCM_NV4097_SET_CULL_FACE_ENABLE = 0x183c,
    CELL_GCM_NV4097_SET_TEXTURE_CONTROL3 = 0x1840,
    CELL_GCM_NV4097_SET_TEXTURE_OFFSET = 0x1a00,
    CELL_GCM_NV4097_SET_TEXTURE_FORMAT = 0x1a04,
    CELL_GCM_NV4097_SET_TEXTURE_ADDRESS = 0x1a08,
    CELL_GCM_NV4097_SET_TEXTURE_CONTROL0 = 0x1a0c,
    CELL_GCM_NV4097_SET_TEXTURE_CONTROL1 = 0x1a10,
    CELL_GCM_NV4097_SET_TEXTURE_FILTER = 0x1a14,
    CELL_GCM_NV4097_SET_TEXTURE_IMAGE_RECT = 0x1a18,
    CELL_GCM_NV4097_SET_TEXTURE_BORDER_COLOR = 0x1a1c,
    CELL_GCM_NV4097_SET_VERTEX_DATA4F_M = 0x1c00,
    CELL_GCM_NV4097_SET_SHADER_CONTROL = 0x1d60,
    CELL_GCM_NV4097_SET_SEMAPHORE_OFFSET = 0x1d6c,
    CELL_GCM_NV4097_BACK_END_WRITE_SEMAPHORE_RELEASE = 0x1d70,
    CELL_GCM_NV4097_TEXTURE_READ_SEMAPHORE_RELEASE = 0x1d74,
    CELL_GCM_NV4097_SET_ZMIN_MAX_CONTROL = 0x1d78,
    CELL_GCM_NV4097_SET_ANTI_ALIASING_CONTROL = 0x1d7c,
    CELL_GCM_NV4097_SET_SHADER_WINDOW = 0x1d88,
    CELL_GCM_NV4097_SET_ZSTENCIL_CLEAR_VALUE = 0x1d8c,
    CELL_GCM_NV4097_SET_COLOR_CLEAR_VALUE = 0x1d90,
    CELL_GCM_NV4097_CLEAR_SURFACE = 0x1d94,
    CELL_GCM_NV4097_SET_RESTART_INDEX_ENABLE = 0x1dac,
    CELL_GCM_NV4097_SET_RESTART_INDEX = 0x1db0,
    CELL_GCM_NV4097_SET_TRANSFORM_PROGRAM_LOAD = 0x1e9c,
    CELL_GCM_NV4097_SET_TRANSFORM_TIMEOUT = 0x1ef8,
    CELL_GCM_NV4097_SET_TRANSFORM_CONSTANT_LOAD = 0x1efc,
    CELL_GCM_NV4097_SET_FREQUENCY_DIVIDER_OPERATION = 0x1fc0,
    CELL_GCM_NV4097_INVALIDATE_L2 = 0x1fd8,
    CELL_GCM_NV4097_SET_SHADER_PACKER = 0x1fec,
    CELL_GCM_NV4097_SET_VERTEX_ATTRIB_INPUT_MASK = 0x1ff0,
    CELL_GCM_NV4097_SET_VERTEX_ATTRIB_OUTPUT_MASK = 0x1ff4,
    // NV0039 (memory to memory)
    CELL_GCM_NV0039_SET_CONTEXT_DMA_BUFFER_IN = 0x2184,
    CELL_GCM_NV0039_OFFSET_IN = 0x230c,
    // driver (GCM_FLIP_COMMAND etc.)
    CELL_GCM_FLIP_COMMAND = 0xfeac,
};

constexpr gowc::u32 CELL_GCM_METHOD(gowc::u32 method, gowc::u32 count) { return (count << 18) | method; }
constexpr gowc::u32 CELL_GCM_METHOD_NI(gowc::u32 method, gowc::u32 count) { return 0x40000000u | (count << 18) | method; }
constexpr gowc::u32 CELL_GCM_JUMP(gowc::u32 offset) { return 0x20000000u | offset; }   // old-style jump (what libgcm writes)
constexpr gowc::u32 CELL_GCM_CALL(gowc::u32 offset) { return offset | 2; }
constexpr gowc::u32 CELL_GCM_RETURN = 0x00020000;
constexpr gowc::u32 CELL_GCM_DMA_LOCAL = 0xfeed0000, CELL_GCM_DMA_MAIN = 0xfeed0001;

// ---------------------------------------------------------------- structures the writers read
namespace gowc::ps3 {

struct CellGcmSurface {
    u8 type;                 // 0x00 CELL_GCM_SURFACE_PITCH / SWIZZLE
    u8 antialias;            // 0x01
    u8 colorFormat;          // 0x02
    u8 colorTarget;          // 0x03
    u8 colorLocation[4];     // 0x04
    be<u32> colorOffset[4];  // 0x08
    be<u32> colorPitch[4];   // 0x18
    u8 depthFormat;          // 0x28
    u8 depthLocation;        // 0x29
    u8 pad[2];
    be<u32> depthOffset;     // 0x2c
    be<u32> depthPitch;      // 0x30
    be<u16> width, height;   // 0x34
    be<u16> x, y;            // 0x38
};
GOWC_SIZE(CellGcmSurface, 0x3c);
GOWC_OFFSET(CellGcmSurface, depthOffset, 0x2c);
GOWC_OFFSET(CellGcmSurface, x, 0x38);

struct CellGcmTexture {
    u8 format;               // 0x00 CELL_GCM_TEXTURE_* | LN | UN
    u8 mipmap;               // 0x01
    u8 dimension;            // 0x02 1, 2, 3
    u8 cubemap;              // 0x03
    be<u32> remap;           // 0x04
    be<u16> width, height, depth;   // 0x08
    u8 location;             // 0x0e
    u8 pad;
    be<u32> pitch;           // 0x10
    be<u32> offset;          // 0x14
};
GOWC_SIZE(CellGcmTexture, 24);
GOWC_OFFSET(CellGcmTexture, offset, 0x14);

// cgb (Cg binary) program configurations, as the runtime fills them
struct CellCgbVertexProgramConfiguration {
    be<u16> instructionSlot;
    be<u16> instructionCount;
    be<u16> attributeInputMask;
    u8 registerCount;
    u8 pad;
};
GOWC_SIZE(CellCgbVertexProgramConfiguration, 8);

struct CellCgbFragmentProgramConfiguration {
    be<u32> offset;               // 0x00 ucode offset (RSX local or io)
    be<u32> attributeInputMask;   // 0x04
    be<u16> texCoordsInputMask;   // 0x08
    be<u16> texCoords2D;          // 0x0a
    be<u16> texCoordsCentroid;    // 0x0c
    be<u16> pad;
    be<u32> fragmentControl;      // 0x10
    u8 registerCount;             // 0x14
    u8 pad2[3];
};
GOWC_SIZE(CellCgbFragmentProgramConfiguration, 0x18);

}  // namespace gowc::ps3

// The libgcm current context. libgcm's own global (the cellGcm* calls without a context use it).
// @gow1 007fd500 / @gow2 00826d5c (defined in src/sdk/gcm.cpp)
extern "C" gowc::bep<gowc::ps3::CellGcmContextData> gCellGcmCurrentContext;

namespace gowc::gcm {
void wait_briefly();   // the 30 us sleep libgcm's wait loops use (src/sdk/gcm.cpp)
}

// ---------------------------------------------------------------- writers
// All take the context first, like the out-of-line copies in the games.
using gowc::u8;
using gowc::u16;
using gowc::u32;
using gowc::s32;
using gowc::f32;
using gowc::ps3::CellGcmContextData;
using gowc::ps3::CellGcmSurface;
using gowc::ps3::CellGcmTexture;
using gowc::ps3::CellCgbFragmentProgramConfiguration;
using gowc::ps3::CellCgbVertexProgramConfiguration;

namespace gowc::gcm {
inline u32 fbits(f32 f) { u32 v; std::memcpy(&v, &f, 4); return v; }
// the next n words of the context (after cellGcmReserveMethodSize)
inline be<u32>* cur(CellGcmContextData* ctx) { return ctx->current.get(); }
inline void advance(CellGcmContextData* ctx, be<u32>* p) { ctx->current = p; }
}  // namespace gowc::gcm

// @lib gow1 00235cdc cellGcmReserveMethodSize
// @lib gow2 002f06ac cellGcmReserveMethodSize
inline s32 cellGcmReserveMethodSize(CellGcmContextData* ctx, u32 count) {
    if (ctx->end.get() < ctx->current.get() + count) return ctx->callback(ctx, count);
    return 0;
}

namespace gowc::gcm {
// one method with one argument: reserve 2 words
inline void method1(CellGcmContextData* ctx, u32 m, u32 v) {
    cellGcmReserveMethodSize(ctx, 2);
    be<u32>* p = cur(ctx);
    p[0] = CELL_GCM_METHOD(m, 1);
    p[1] = v;
    advance(ctx, p + 2);
}
inline void method1_unsafe(CellGcmContextData* ctx, u32 m, u32 v) {
    be<u32>* p = cur(ctx);
    p[0] = CELL_GCM_METHOD(m, 1);
    p[1] = v;
    advance(ctx, p + 2);
}
inline void measure(CellGcmContextData* ctx, u32 words) { ctx->current = ctx->current.get() + words; }
}  // namespace gowc::gcm

// ---- init / flush / flip

// @lib gow1 00234de8 cellGcmInit
// @lib gow2 002ef7b8 cellGcmInit
inline s32 cellGcmInit(u32 cmdSize, u32 ioSize, void* ioAddress) {
    return _cellGcmInitBody(&gCellGcmCurrentContext, cmdSize, ioSize, ioAddress);
}

// @lib gow1 00234dc0 cellGcmSetDefaultCommandBuffer @lib gow2 002ef790 cellGcmSetDefaultCommandBuffer
inline void cellGcmSetDefaultCommandBuffer() { _cellGcmFunc15(&gCellGcmCurrentContext); }

// Lets the RSX run up to ctx->current (ctx is in io-mapped memory). The store to put is a release: every
// command word before it is visible to the RSX thread first.
// @lib gow1 00234ec0 cellGcmFlush
// @lib gow2 002ef890 cellGcmFlush
inline void cellGcmFlush(CellGcmContextData* ctx) {
    gowc::be<u32> off;
    cellGcmAddressToOffset(ctx->current.get(), &off);
    gowc::ps3::CellGcmControl* ctrl = cellGcmGetControlRegister();
    __atomic_store_n(&ctrl->put.raw, off.raw, __ATOMIC_RELEASE);
}

// @lib gow1 00234f98 cellGcmSetReferenceCommand
// @lib gow2 002ef968 cellGcmSetReferenceCommand
inline void cellGcmSetReferenceCommand(CellGcmContextData* ctx, u32 ref) {
    gowc::gcm::method1(ctx, CELL_GCM_NV406E_SET_REFERENCE, ref);
}

// @lib gow1 00234f18 cellGcmFinish
// @lib gow2 002ef8e8 cellGcmFinish
inline void cellGcmFinish(CellGcmContextData* ctx, u32 ref) {
    cellGcmSetReferenceCommand(ctx, ref);
    cellGcmFlush(ctx);
    gowc::ps3::CellGcmControl* ctrl = cellGcmGetControlRegister();
    while (gowc::bswap(__atomic_load_n(&ctrl->ref.raw, __ATOMIC_ACQUIRE)) != ref) gowc::gcm::wait_briefly();
}

// @lib gow1 0023502c cellGcmSetJumpCommand
// @lib gow2 002ef9fc cellGcmSetJumpCommand
inline void cellGcmSetJumpCommand(CellGcmContextData* ctx, u32 offset) {
    cellGcmReserveMethodSize(ctx, 1);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_JUMP(offset);
    gowc::gcm::advance(ctx, p + 1);
}
// @lib gow1 00236dcc cellGcmSetJumpCommandUnsafe
// @lib gow2 002f179c cellGcmSetJumpCommandUnsafe
inline void cellGcmSetJumpCommandUnsafe(CellGcmContextData* ctx, u32 offset) {
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_JUMP(offset);
    gowc::gcm::advance(ctx, p + 1);
}

// ---------------------------------------------------------------- the user command buffer (GOW1 links these
// but never calls them)
// libgcm's context for a buffer the game supplies (defined in src/sdk/gcm.cpp)
extern "C" CellGcmContextData g_gcm_user_context;   // 0x7fd4f0

// @lib gow1 00234b98 cellGcmSetCurrentBuffer @lib gow2 002ef568 cellGcmSetCurrentBuffer
inline void cellGcmSetCurrentBuffer(gowc::be<u32>* addr, u32 size) {
    g_gcm_user_context.begin = addr;
    gCellGcmCurrentContext = &g_gcm_user_context;
    g_gcm_user_context.end = reinterpret_cast<gowc::be<u32>*>(reinterpret_cast<u8*>(addr) + (size & ~3u) - 4);
    g_gcm_user_context.current = addr;
}
// @lib gow1 00234b8c cellGcmSetUserCallback @lib gow2 002ef55c cellGcmSetUserCallback
inline void cellGcmSetUserCallback(gowc::ps3::CellGcmContextCallback* callback) {
    g_gcm_user_context.callback = callback;
}
// @lib gow1 00234b7c the @lib gow2 002ef54c the current context's next command word
inline gowc::be<u32>* gcm_current_command() { return gCellGcmCurrentContext->current.get(); }
// @lib gow1 00234d80 the @lib gow2 002ef750 the context's callback for count more words
inline s32 gcm_call_callback(CellGcmContextData* ctx, u32 count) { return ctx->callback(ctx, count); }
// @lib gow1 00234e28 the @lib gow2 002ef7f8 the RSX sent back to io offset 0x1000 (a jump, put moved there, get waited for), then
// the default FIFO sizes set again
inline void gcm_restart_default_fifo(CellGcmContextData* ctx) {
    cellGcmSetJumpCommand(ctx, 0x1000);
    gowc::ps3::CellGcmControl* ctrl = cellGcmGetControlRegister();
    __atomic_store_n(&ctrl->put.raw, gowc::bswap(u32(0x1000)), __ATOMIC_RELEASE);
    while (gowc::bswap(__atomic_load_n(&ctrl->get.raw, __ATOMIC_ACQUIRE)) != 0x1000) gowc::gcm::wait_briefly();
    cellGcmSetDefaultFifoSize(cellGcmGetDefaultCommandWordSize(), cellGcmGetDefaultSegmentWordSize());
}
inline void cellGcmSetCallCommand(CellGcmContextData* ctx, u32 offset) {   // unverified (no copy in the games)
    cellGcmReserveMethodSize(ctx, 1);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_CALL(offset);
    gowc::gcm::advance(ctx, p + 1);
}
inline void cellGcmSetReturnCommand(CellGcmContextData* ctx) {   // unverified
    cellGcmReserveMethodSize(ctx, 1);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_RETURN;
    gowc::gcm::advance(ctx, p + 1);
}
inline void cellGcmSetNopCommand(CellGcmContextData* ctx, u32 count) {   // unverified
    cellGcmReserveMethodSize(ctx, count);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    for (u32 i = 0; i < count; i++) p[i] = 0u;
    gowc::gcm::advance(ctx, p + count);
}

// @lib gow1 002350b8 cellGcmSetWaitLabel
// @lib gow2 002efa88 cellGcmSetWaitLabel
inline void cellGcmSetWaitLabel(CellGcmContextData* ctx, u8 index, u32 value) {
    cellGcmReserveMethodSize(ctx, 4);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV406E_SEMAPHORE_OFFSET, 1);
    p[1] = u32(index) << 4;
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV406E_SEMAPHORE_ACQUIRE, 1);
    p[3] = value;
    gowc::gcm::advance(ctx, p + 4);
}

inline void cellGcmSetWriteCommandLabel(CellGcmContextData* ctx, u8 index, u32 value) {   // unverified
    cellGcmReserveMethodSize(ctx, 4);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV406E_SEMAPHORE_OFFSET, 1);
    p[1] = u32(index) << 4;
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV406E_SEMAPHORE_RELEASE, 1);
    p[3] = value;
    gowc::gcm::advance(ctx, p + 4);
}

// The back end swaps bytes 0 and 2 of the value back (libgcm stores it swizzled)
// @lib gow1 00235174 cellGcmSetWriteBackEndLabel
// @lib gow2 002efb44 cellGcmSetWriteBackEndLabel
inline void cellGcmSetWriteBackEndLabel(CellGcmContextData* ctx, u8 index, u32 value) {
    cellGcmReserveMethodSize(ctx, 4);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SEMAPHORE_OFFSET, 1);
    p[1] = u32(index) << 4;
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV4097_BACK_END_WRITE_SEMAPHORE_RELEASE, 1);
    p[3] = (value & 0xff00ff00u) | ((value >> 16) & 0xffu) | ((value & 0xffu) << 16);
    gowc::gcm::advance(ctx, p + 4);
}

inline void cellGcmSetWriteTextureLabel(CellGcmContextData* ctx, u8 index, u32 value) {   // unverified
    cellGcmReserveMethodSize(ctx, 4);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SEMAPHORE_OFFSET, 1);
    p[1] = u32(index) << 4;
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV4097_TEXTURE_READ_SEMAPHORE_RELEASE, 1);
    p[3] = value;
    gowc::gcm::advance(ctx, p + 4);
}

// Waits (on the RSX) until the last flip is on screen
// @lib gow1 00235e50 cellGcmSetWaitFlip
// @lib gow2 002f0820 cellGcmSetWaitFlip
inline void cellGcmSetWaitFlip(CellGcmContextData* ctx) { cellGcmSetWaitLabel(ctx, 1, 0); }

// @lib gow1 00234cc4 cellGcmSetFlip
// @lib gow2 002ef694 cellGcmSetFlip
inline s32 cellGcmSetFlip(CellGcmContextData* ctx, u32 id) {
    if (id > 7) return s32(CELL_GCM_ERROR_FAILURE);
    if (cellGcmReserveMethodSize(ctx, 0x13) != 0) return s32(CELL_GCM_ERROR_FAILURE);
    _cellGcmSetFlipCommand(ctx, id);
    return 0;
}

// @lib gow1 00234be0 cellGcmSetFlipWithWaitLabel
// @lib gow2 002ef5b0 cellGcmSetFlipWithWaitLabel
inline s32 cellGcmSetFlipWithWaitLabel(CellGcmContextData* ctx, u32 id, u32 labelIndex, u32 labelValue) {
    if (id > 7) return s32(CELL_GCM_ERROR_FAILURE);
    if (cellGcmReserveMethodSize(ctx, 0x17) != 0) return s32(CELL_GCM_ERROR_FAILURE);
    _cellGcmSetFlipCommandWithWaitLabel(ctx, id, labelIndex, labelValue);
    return 0;
}

// ---- surfaces, clears

// @lib gow1 002360c0 cellGcmSetSurfaceWindow
// @lib gow2 002f0a90 cellGcmSetSurfaceWindow
inline void cellGcmSetSurfaceWindow(CellGcmContextData* ctx, const CellGcmSurface* s, u32 origin, u32 pixelCenter) {
    cellGcmReserveMethodSize(ctx, 0x20);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    auto log2 = [](u32 v) { u32 r = 0; while (v > 1) { v >>= 1; r++; } return r; };
    u32 w = s->width, h = s->height;
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_CONTEXT_DMA_COLOR_A, 1);
    p[1] = CELL_GCM_DMA_LOCAL + s->colorLocation[0];
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_CONTEXT_DMA_COLOR_B, 1);
    p[3] = CELL_GCM_DMA_LOCAL + s->colorLocation[1];
    p[4] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_CONTEXT_DMA_COLOR_C, 2);
    p[5] = CELL_GCM_DMA_LOCAL + s->colorLocation[2];
    p[6] = CELL_GCM_DMA_LOCAL + s->colorLocation[3];
    p[7] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_CONTEXT_DMA_ZETA, 1);
    p[8] = CELL_GCM_DMA_LOCAL + s->depthLocation;
    p[9] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SURFACE_FORMAT, 6);
    p[10] = u32(s->colorFormat) | (u32(s->depthFormat) << 5) | (u32(s->type) << 8) | (u32(s->antialias) << 12) | (log2(w) << 16) |
            (log2(h) << 24);
    p[11] = u32(s->colorPitch[0]);
    p[12] = u32(s->colorOffset[0]);
    p[13] = u32(s->depthOffset);
    p[14] = u32(s->colorOffset[1]);
    p[15] = u32(s->colorPitch[1]);
    p[16] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SURFACE_PITCH_Z, 1);
    p[17] = u32(s->depthPitch);
    p[18] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SURFACE_PITCH_C, 4);
    p[19] = u32(s->colorPitch[2]);
    p[20] = u32(s->colorPitch[3]);
    p[21] = u32(s->colorOffset[2]);
    p[22] = u32(s->colorOffset[3]);
    p[23] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SURFACE_COLOR_TARGET, 1);
    p[24] = u32(s->colorTarget);
    p[25] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_WINDOW_OFFSET, 1);
    p[26] = u32(s->x) | (u32(s->y) << 16);
    p[27] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SURFACE_CLIP_HORIZONTAL, 2);
    p[28] = u32(s->x) | (w << 16);
    p[29] = u32(s->y) | (h << 16);
    p[30] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SHADER_WINDOW, 1);
    p[31] = (h - ((h >> 12) & 1)) | (origin << 12) | (pixelCenter << 16);
    gowc::gcm::advance(ctx, p + 32);
}
// libgcm's cellGcmSetSurface: bottom-left origin, half-pixel centers (unverified: neither game calls it)
inline void cellGcmSetSurface(CellGcmContextData* ctx, const CellGcmSurface* s) {
    cellGcmSetSurfaceWindow(ctx, s, CELL_GCM_WINDOW_ORIGIN_BOTTOM, CELL_GCM_WINDOW_PIXEL_CENTER_HALF);
}

// @lib gow1 002352f0 cellGcmSetClearSurface
// @lib gow2 002efcc0 cellGcmSetClearSurface
inline void cellGcmSetClearSurface(CellGcmContextData* ctx, u32 mask) {
    cellGcmReserveMethodSize(ctx, 4);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_CLEAR_SURFACE, 1);
    p[1] = mask;
    p[2] = CELL_GCM_METHOD(0x0100, 1);   // NV4097_NO_OPERATION
    p[3] = 0u;
    gowc::gcm::advance(ctx, p + 4);
}

// @lib gow1 002353a0 cellGcmSetClearColor
// @lib gow2 002efd70 cellGcmSetClearColor
inline void cellGcmSetClearColor(CellGcmContextData* ctx, u32 color) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_COLOR_CLEAR_VALUE, color); }

// @lib gow1 00235434 cellGcmSetClearDepthStencil
// @lib gow2 002efe04 cellGcmSetClearDepthStencil
inline void cellGcmSetClearDepthStencil(CellGcmContextData* ctx, u32 value) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_ZSTENCIL_CLEAR_VALUE, value); }

// ---- fixed-function state (one method each)

// @lib gow1 0023524c cellGcmSetAlphaFunc
// @lib gow2 002efc1c cellGcmSetAlphaFunc
inline void cellGcmSetAlphaFunc(CellGcmContextData* ctx, u32 func, u32 ref) {
    cellGcmReserveMethodSize(ctx, 3);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_ALPHA_FUNC, 2);
    p[1] = func;
    p[2] = ref;
    gowc::gcm::advance(ctx, p + 3);
}
// @lib gow1 00236de8 cellGcmSetAlphaFuncUnsafe
// @lib gow2 002f17b8 cellGcmSetAlphaFuncUnsafe
inline void cellGcmSetAlphaFuncUnsafe(CellGcmContextData* ctx, u32 func, u32 ref) {
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_ALPHA_FUNC, 2);
    p[1] = func;
    p[2] = ref;
    gowc::gcm::advance(ctx, p + 3);
}

// @lib gow1 002354c8 cellGcmSetCullFace
// @lib gow2 002efe98 cellGcmSetCullFace
inline void cellGcmSetCullFace(CellGcmContextData* ctx, u32 cfm) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_CULL_FACE, cfm); }
// @lib gow1 00236e48 cellGcmSetCullFaceUnsafe
// @lib gow2 002f1818 cellGcmSetCullFaceUnsafe
inline void cellGcmSetCullFaceUnsafe(CellGcmContextData* ctx, u32 cfm) { gowc::gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_CULL_FACE, cfm); }

// @lib gow1 0023555c cellGcmSetDepthFunc
// @lib gow2 002eff2c cellGcmSetDepthFunc
inline void cellGcmSetDepthFunc(CellGcmContextData* ctx, u32 func) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_DEPTH_FUNC, func); }

// @lib gow1 002355f0 cellGcmSetFrontFace
// @lib gow2 002effc0 cellGcmSetFrontFace
inline void cellGcmSetFrontFace(CellGcmContextData* ctx, u32 dir) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_FRONT_FACE, dir); }

// @lib gow1 00235684 cellGcmSetShadeMode
// @lib gow2 002f0054 cellGcmSetShadeMode
inline void cellGcmSetShadeMode(CellGcmContextData* ctx, u32 sm) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_SHADE_MODE, sm); }

// @lib gow1 002357ec cellGcmSetAlphaTestEnable
// @lib gow2 002f01bc cellGcmSetAlphaTestEnable
inline void cellGcmSetAlphaTestEnable(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, enable); }
// @lib gow1 00236e90 cellGcmSetAlphaTestEnableUnsafe
// @lib gow2 002f1860 cellGcmSetAlphaTestEnableUnsafe
inline void cellGcmSetAlphaTestEnableUnsafe(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, enable); }

// @lib gow1 00235880 cellGcmSetCullFaceEnable
// @lib gow2 002f0250 cellGcmSetCullFaceEnable
inline void cellGcmSetCullFaceEnable(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_CULL_FACE_ENABLE, enable); }
// @lib gow1 00236ed8 cellGcmSetCullFaceEnableUnsafe
// @lib gow2 002f18a8 cellGcmSetCullFaceEnableUnsafe
inline void cellGcmSetCullFaceEnableUnsafe(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_CULL_FACE_ENABLE, enable); }

// @lib gow1 00235914 cellGcmSetDepthTestEnable
// @lib gow2 002f02e4 cellGcmSetDepthTestEnable
inline void cellGcmSetDepthTestEnable(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, enable); }

// @lib gow1 002359a8 cellGcmSetDitherEnable
// @lib gow2 002f0378 cellGcmSetDitherEnable
inline void cellGcmSetDitherEnable(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_DITHER_ENABLE, enable); }

// @lib gow1 00235a3c cellGcmSetInvalidateTextureCache
// @lib gow2 002f040c cellGcmSetInvalidateTextureCache
inline void cellGcmSetInvalidateTextureCache(CellGcmContextData* ctx, u32 value) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_INVALIDATE_L2, value); }

// @lib gow1 00235ad0 cellGcmSetInvalidateVertexCache
// @lib gow2 002f04a0 cellGcmSetInvalidateVertexCache
inline void cellGcmSetInvalidateVertexCache(CellGcmContextData* ctx) {
    cellGcmReserveMethodSize(ctx, 8);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_INVALIDATE_VERTEX_CACHE_FILE, 1);
    p[1] = 0u;
    for (int i = 0; i < 3; i++) {
        p[2 + 2 * i] = CELL_GCM_METHOD(CELL_GCM_NV4097_INVALIDATE_VERTEX_FILE, 1);
        p[3 + 2 * i] = 0u;
    }
    gowc::gcm::advance(ctx, p + 8);
}

// @lib gow1 00235b94 cellGcmSetFogMode
// @lib gow2 002f0564 cellGcmSetFogMode
inline void cellGcmSetFogMode(CellGcmContextData* ctx, u32 mode) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_FOG_MODE, mode); }

// @lib gow1 00235c28 cellGcmSetFogParams
// @lib gow2 002f05f8 cellGcmSetFogParams
inline void cellGcmSetFogParams(CellGcmContextData* ctx, f32 p0, f32 p1) {
    cellGcmReserveMethodSize(ctx, 3);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_FOG_PARAMS, 2);
    p[1] = gowc::gcm::fbits(p0);
    p[2] = gowc::gcm::fbits(p1);
    gowc::gcm::advance(ctx, p + 3);
}

// @lib gow1 00235718 cellGcmSetScissor
// @lib gow2 002f00e8 cellGcmSetScissor
inline void cellGcmSetScissor(CellGcmContextData* ctx, u16 x, u16 y, u16 w, u16 h) {
    cellGcmReserveMethodSize(ctx, 3);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SCISSOR_HORIZONTAL, 2);
    p[1] = u32(x) | (u32(w) << 16);
    p[2] = u32(y) | (u32(h) << 16);
    gowc::gcm::advance(ctx, p + 3);
}

// scale/offset: 4 floats each (native)
// @lib gow1 00235ea4 cellGcmSetViewport
// @lib gow2 002f0874 cellGcmSetViewport
inline void cellGcmSetViewport(CellGcmContextData* ctx, u16 x, u16 y, u16 w, u16 h, f32 zmin, f32 zmax, const f32 scale[4],
                               const f32 offset[4]) {
    cellGcmReserveMethodSize(ctx, 0x18);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_VIEWPORT_HORIZONTAL, 2);
    p[1] = u32(x) | (u32(w) << 16);
    p[2] = u32(y) | (u32(h) << 16);
    p[3] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_CLIP_MIN, 2);
    p[4] = gowc::gcm::fbits(zmin);
    p[5] = gowc::gcm::fbits(zmax);
    for (int k = 0; k < 2; k++) {   // libgcm writes the transform twice
        gowc::be<u32>* q = p + 6 + 9 * k;
        q[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_VIEWPORT_OFFSET, 8);
        for (int i = 0; i < 4; i++) q[1 + i] = gowc::gcm::fbits(offset[i]);
        for (int i = 0; i < 4; i++) q[5 + i] = gowc::gcm::fbits(scale[i]);
    }
    gowc::gcm::advance(ctx, p + 24);
}

// @lib gow1 00236e10 cellGcmSetBlendFuncUnsafe
// @lib gow2 002f17e0 cellGcmSetBlendFuncUnsafe
inline void cellGcmSetBlendFuncUnsafe(CellGcmContextData* ctx, u16 sfcolor, u16 dfcolor, u16 sfalpha, u16 dfalpha) {
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_BLEND_FUNC_SFACTOR, 2);
    p[1] = u32(sfcolor) | (u32(sfalpha) << 16);
    p[2] = u32(dfcolor) | (u32(dfalpha) << 16);
    gowc::gcm::advance(ctx, p + 3);
}
inline void cellGcmSetBlendFunc(CellGcmContextData* ctx, u16 sfcolor, u16 dfcolor, u16 sfalpha, u16 dfalpha) {   // unverified
    cellGcmReserveMethodSize(ctx, 3);
    cellGcmSetBlendFuncUnsafe(ctx, sfcolor, dfcolor, sfalpha, dfalpha);
}

// @lib gow1 00236e6c cellGcmSetDepthMaskUnsafe
// @lib gow2 002f183c cellGcmSetDepthMaskUnsafe
inline void cellGcmSetDepthMaskUnsafe(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, enable); }
inline void cellGcmSetDepthMask(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, enable); }   // unverified

// @lib gow1 00236eb4 cellGcmSetBlendEnableUnsafe
// @lib gow2 002f1884 cellGcmSetBlendEnableUnsafe
inline void cellGcmSetBlendEnableUnsafe(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_BLEND_ENABLE, enable); }
inline void cellGcmSetBlendEnable(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_BLEND_ENABLE, enable); }   // unverified

// unverified one-method writers (RSX method definitions; the games inline these, see docs/GCM.md)
inline void cellGcmSetBlendEnableMrt(CellGcmContextData* ctx, u32 mrt1, u32 mrt2, u32 mrt3) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_BLEND_ENABLE_MRT, (mrt1 << 1) | (mrt2 << 2) | (mrt3 << 3));
}
inline void cellGcmSetBlendEquation(CellGcmContextData* ctx, u16 color, u16 alpha) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_BLEND_EQUATION, u32(color) | (u32(alpha) << 16));
}
inline void cellGcmSetBlendColor(CellGcmContextData* ctx, u32 color, u32 color2) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_BLEND_COLOR, color);
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_BLEND_COLOR2, color2);
}
inline void cellGcmSetColorMask(CellGcmContextData* ctx, u32 mask) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_COLOR_MASK, mask); }
inline void cellGcmSetColorMaskMrt(CellGcmContextData* ctx, u32 mask) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_COLOR_MASK_MRT, mask); }
inline void cellGcmSetLogicOpEnable(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_LOGIC_OP_ENABLE, enable); }
inline void cellGcmSetLogicOp(CellGcmContextData* ctx, u32 op) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_LOGIC_OP, op); }
inline void cellGcmSetStencilTestEnable(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_STENCIL_TEST_ENABLE, enable); }
inline void cellGcmSetStencilMask(CellGcmContextData* ctx, u32 mask) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_STENCIL_MASK, mask); }
inline void cellGcmSetTwoSidedStencilTestEnable(CellGcmContextData* ctx, u32 enable) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_TWO_SIDED_STENCIL_TEST_ENABLE, enable);
}
inline void cellGcmSetBackStencilMask(CellGcmContextData* ctx, u32 mask) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_BACK_STENCIL_MASK, mask); }
namespace gowc::gcm {
inline void method3(CellGcmContextData* ctx, u32 m, u32 a, u32 b, u32 c) {
    cellGcmReserveMethodSize(ctx, 4);
    be<u32>* p = cur(ctx);
    p[0] = CELL_GCM_METHOD(m, 3);
    p[1] = a;
    p[2] = b;
    p[3] = c;
    advance(ctx, p + 4);
}
}  // namespace gowc::gcm
inline void cellGcmSetStencilFunc(CellGcmContextData* ctx, u32 func, s32 ref, u32 mask) {
    gowc::gcm::method3(ctx, CELL_GCM_NV4097_SET_STENCIL_FUNC, func, u32(ref), mask);
}
inline void cellGcmSetStencilOp(CellGcmContextData* ctx, u32 fail, u32 depthFail, u32 depthPass) {
    gowc::gcm::method3(ctx, CELL_GCM_NV4097_SET_STENCIL_OP_FAIL, fail, depthFail, depthPass);
}
inline void cellGcmSetBackStencilFunc(CellGcmContextData* ctx, u32 func, s32 ref, u32 mask) {
    gowc::gcm::method3(ctx, CELL_GCM_NV4097_SET_BACK_STENCIL_FUNC, func, u32(ref), mask);
}
inline void cellGcmSetBackStencilOp(CellGcmContextData* ctx, u32 fail, u32 depthFail, u32 depthPass) {
    gowc::gcm::method3(ctx, CELL_GCM_NV4097_SET_BACK_STENCIL_OP_FAIL, fail, depthFail, depthPass);
}
inline void cellGcmSetPolygonOffsetFillEnable(CellGcmContextData* ctx, u32 enable) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_POLY_OFFSET_FILL_ENABLE, enable);
}
inline void cellGcmSetPolygonOffset(CellGcmContextData* ctx, f32 factor, f32 units) {
    cellGcmReserveMethodSize(ctx, 3);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_POLYGON_OFFSET_SCALE_FACTOR, 2);
    p[1] = gowc::gcm::fbits(factor);
    p[2] = gowc::gcm::fbits(units);
    gowc::gcm::advance(ctx, p + 3);
}
// GOW1 0x20c580 inlines this one (with 0xFFFF0000 | ... as the sample mask)
inline void cellGcmSetAntiAliasingControl(CellGcmContextData* ctx, u32 enable, u32 alphaToCoverage, u32 alphaToOne, u32 sampleMask) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_ANTI_ALIASING_CONTROL, enable | (alphaToCoverage << 4) | (alphaToOne << 8) | (sampleMask << 16));
}
inline void cellGcmSetZMinMaxControl(CellGcmContextData* ctx, u32 cullNearFarEnable, u32 zclampEnable, u32 cullIgnoreW) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_ZMIN_MAX_CONTROL, cullNearFarEnable | (zclampEnable << 4) | (cullIgnoreW << 8));
}
inline void cellGcmSetRestartIndexEnable(CellGcmContextData* ctx, u32 enable) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_RESTART_INDEX_ENABLE, enable); }
inline void cellGcmSetRestartIndex(CellGcmContextData* ctx, u32 index) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_RESTART_INDEX, index); }
inline void cellGcmSetFrequencyDividerOperation(CellGcmContextData* ctx, u16 operation) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_FREQUENCY_DIVIDER_OPERATION, operation);
}
inline void cellGcmSetVertexAttribInputMask(CellGcmContextData* ctx, u16 mask) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_VERTEX_ATTRIB_INPUT_MASK, mask); }
inline void cellGcmSetVertexAttribOutputMask(CellGcmContextData* ctx, u32 mask) { gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_VERTEX_ATTRIB_OUTPUT_MASK, mask); }
inline void cellGcmSetFragmentProgramOffset(CellGcmContextData* ctx, u32 offset, u32 location) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_SHADER_PROGRAM, offset | (location + 1));
}
inline void cellGcmSetVertexData4f(CellGcmContextData* ctx, u8 index, const f32 v[4]) {
    cellGcmReserveMethodSize(ctx, 5);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_VERTEX_DATA4F_M + 16u * index, 4);
    for (int i = 0; i < 4; i++) p[1 + i] = gowc::gcm::fbits(v[i]);
    gowc::gcm::advance(ctx, p + 5);
}

// ---- programs

// @lib gow1 002370bc cellGcmSetFragmentProgramLoadLocation
// @lib gow2 002f1a8c cellGcmSetFragmentProgramLoadLocation
inline void cellGcmSetFragmentProgramLoadLocation(CellGcmContextData* ctx, const CellCgbFragmentProgramConfiguration* conf, u32 location) {
    cellGcmReserveMethodSize(ctx, 4);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SHADER_PROGRAM, 1);
    p[1] = (u32(conf->offset) & 0x1fffffffu) | (location + 1);
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_VERTEX_ATTRIB_OUTPUT_MASK, 1);
    p[3] = u32(conf->attributeInputMask);
    gowc::gcm::advance(ctx, p + 4);
    u32 mask = conf->texCoordsInputMask, tc2d = conf->texCoords2D, centroid = conf->texCoordsCentroid;
    for (u32 i = 0; mask; i++, mask >>= 1) {
        if (!(mask & 1)) continue;
        cellGcmReserveMethodSize(ctx, 2);
        p = gowc::gcm::cur(ctx);
        p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEX_COORD_CONTROL + 4 * i, 1);
        p[1] = ((tc2d >> i) & 1) | (((centroid >> i) & 1) << 4);
        gowc::gcm::advance(ctx, p + 2);
    }
    u32 regs = conf->registerCount;
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_SHADER_CONTROL, u32(conf->fragmentControl) | (regs > 1 ? regs << 24 : 0x2000000u));
}

// @lib gow1 00235e7c cellGcmSetFragmentProgramLoad
// @lib gow2 002f084c cellGcmSetFragmentProgramLoad
inline void cellGcmSetFragmentProgramLoad(CellGcmContextData* ctx, const CellCgbFragmentProgramConfiguration* conf) {
    cellGcmSetFragmentProgramLoadLocation(ctx, conf, CELL_GCM_LOCATION_LOCAL);
}

// Unverified: the vertex program upload runs on the SPUs in GOW1 (Renderer_SPU); the word count matches the
// game's measure function (0x236fa0) but the TRANSFORM_TIMEOUT value is a guess (the PC renderer ignores it).
// ucode: the program's 16-byte instructions as big-endian words in game memory.
inline void cellGcmSetVertexProgramLoad(CellGcmContextData* ctx, const CellCgbVertexProgramConfiguration* conf, const void* ucode) {
    u32 slot = conf->instructionSlot, count = conf->instructionCount;
    const gowc::be<u32>* src = static_cast<const gowc::be<u32>*>(ucode);
    cellGcmReserveMethodSize(ctx, 3);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TRANSFORM_PROGRAM_LOAD, 2);
    p[1] = slot;
    p[2] = slot;
    gowc::gcm::advance(ctx, p + 3);
    for (u32 done = 0; done < count;) {
        u32 n = count - done < 8 ? count - done : 8;
        cellGcmReserveMethodSize(ctx, 1 + 4 * n);
        p = gowc::gcm::cur(ctx);
        p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TRANSFORM_PROGRAM, 4 * n);
        for (u32 i = 0; i < 4 * n; i++) p[1 + i] = u32(src[4 * done + i]);
        gowc::gcm::advance(ctx, p + 1 + 4 * n);
        done += n;
    }
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_VERTEX_ATTRIB_INPUT_MASK, conf->attributeInputMask);
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_TRANSFORM_TIMEOUT, conf->registerCount <= 32 ? 0x0020ffffu : 0x0030ffffu);
}

// Unverified (no copy in the games); `words` 32-bit values (4 per constant), native floats, from register
// `baseConst` on. Same word count as the game's measure function 0x236fe0.
inline void cellGcmSetVertexProgramParameterBlock(CellGcmContextData* ctx, u32 baseConst, u32 words, const f32* value) {
    for (u32 done = 0; done < words;) {
        u32 n = words - done < 32 ? words - done : 32;
        cellGcmReserveMethodSize(ctx, n + 2);
        gowc::be<u32>* p = gowc::gcm::cur(ctx);
        p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TRANSFORM_CONSTANT_LOAD, n + 1);
        p[1] = baseConst + done / 4;
        for (u32 i = 0; i < n; i++) p[2 + i] = gowc::gcm::fbits(value[done + i]);
        gowc::gcm::advance(ctx, p + 2 + n);
        done += n;
    }
}

// ---- textures, vertex arrays

// @lib gow1 002372dc cellGcmSetTextureBorder
// @lib gow2 002f1cac cellGcmSetTextureBorder
inline void cellGcmSetTextureBorder(CellGcmContextData* ctx, u8 index, const CellGcmTexture* t, u8 border) {
    cellGcmReserveMethodSize(ctx, 9);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEXTURE_OFFSET + 0x20u * index, 2);
    p[1] = u32(t->offset);
    p[2] = ((u32(border) << 3) & 0x7f8u) | (u32(t->format) << 8) | (u32(t->location) + 1) | (u32(t->cubemap) << 2) |
           (u32(t->dimension) << 4) | (u32(t->mipmap) << 16);
    p[3] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEXTURE_IMAGE_RECT + 0x20u * index, 1);
    p[4] = (u32(t->width) << 16) | u32(t->height);
    p[5] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEXTURE_CONTROL3 + 4u * index, 1);
    p[6] = (u32(t->depth) << 20) | u32(t->pitch);
    p[7] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEXTURE_CONTROL1 + 0x20u * index, 1);
    p[8] = u32(t->remap);
    gowc::gcm::advance(ctx, p + 9);
}
// @lib gow1 00236098 cellGcmSetTexture
// @lib gow2 002f0a68 cellGcmSetTexture
inline void cellGcmSetTexture(CellGcmContextData* ctx, u8 index, const CellGcmTexture* t) { cellGcmSetTextureBorder(ctx, index, t, 1); }

// unverified texture state writers (bit layout as the PC renderer decodes it)
inline void cellGcmSetTextureControl(CellGcmContextData* ctx, u8 index, u32 enable, u16 minlod, u16 maxlod, u8 maxaniso) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_TEXTURE_CONTROL0 + 0x20u * index,
                       (enable << 31) | ((u32(minlod) & 0xfff) << 19) | ((u32(maxlod) & 0xfff) << 7) | (u32(maxaniso) << 4));
}
inline void cellGcmSetTextureFilter(CellGcmContextData* ctx, u8 index, u16 bias, u8 min, u8 mag, u8 conv) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_TEXTURE_FILTER + 0x20u * index,
                       (u32(bias) & 0x1fff) | (u32(conv) << 13) | (u32(min) << 16) | (u32(mag) << 24));
}
inline void cellGcmSetTextureAddress(CellGcmContextData* ctx, u8 index, u8 wraps, u8 wrapt, u8 wrapr, u8 unsignedRemap, u8 zfunc, u8 gamma) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_TEXTURE_ADDRESS + 0x20u * index,
                       u32(wraps) | (u32(wrapt) << 8) | (u32(unsignedRemap) << 12) | (u32(wrapr) << 16) | (u32(gamma) << 20) |
                           (u32(zfunc) << 28));
}
inline void cellGcmSetTextureBorderColor(CellGcmContextData* ctx, u8 index, u32 color) {
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_TEXTURE_BORDER_COLOR + 0x20u * index, color);
}

// @lib gow1 00235d34 cellGcmSetVertexDataArray
// @lib gow2 002f0704 cellGcmSetVertexDataArray
inline void cellGcmSetVertexDataArray(CellGcmContextData* ctx, u8 index, u16 frequency, u8 stride, u8 size, u8 type, u8 location, u32 offset) {
    cellGcmReserveMethodSize(ctx, 4);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_VERTEX_DATA_ARRAY_FORMAT + 4u * index, 1);
    p[1] = (u32(frequency) << 16) | (u32(stride) << 8) | ((u32(size) & 0xf) << 4) | u32(type);
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_VERTEX_DATA_ARRAY_OFFSET + 4u * index, 1);
    p[3] = (u32(location) << 31) | offset;
    gowc::gcm::advance(ctx, p + 4);
}

// ---- draws

// @lib gow1 002363a8 cellGcmSetDrawArrays
// @lib gow2 002f0d78 cellGcmSetDrawArrays
inline void cellGcmSetDrawArrays(CellGcmContextData* ctx, u8 mode, u32 first, u32 count) {
    u32 c = count - 1;
    cellGcmReserveMethodSize(ctx, 8);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD_NI(CELL_GCM_NV4097_INVALIDATE_VERTEX_FILE, 3);   // 0x400c1714
    p[1] = 0u;
    p[2] = 0u;
    p[3] = 0u;
    p[4] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_BEGIN_END, 1);
    p[5] = u32(mode);
    p[6] = CELL_GCM_METHOD(CELL_GCM_NV4097_DRAW_ARRAYS, 1);
    p[7] = ((c & 0xff) << 24) | first;
    gowc::gcm::advance(ctx, p + 8);
    u32 next = first + (c & 0xff) + 1;
    u32 n = c >> 8;   // further batches of 256 vertices
    for (u32 k = n / 0x7ff; k; k--) {
        cellGcmReserveMethodSize(ctx, 0x800);
        p = gowc::gcm::cur(ctx);
        p[0] = CELL_GCM_METHOD_NI(CELL_GCM_NV4097_DRAW_ARRAYS, 0x7ff);
        for (u32 i = 0; i < 0x7ff; i++, next += 0x100) p[1 + i] = next | 0xff000000u;
        gowc::gcm::advance(ctx, p + 0x800);
    }
    if (u32 r = n % 0x7ff) {
        cellGcmReserveMethodSize(ctx, r + 1);
        p = gowc::gcm::cur(ctx);
        p[0] = CELL_GCM_METHOD_NI(CELL_GCM_NV4097_DRAW_ARRAYS, r);
        for (u32 i = 0; i < r; i++, next += 0x100) p[1 + i] = next | 0xff000000u;
        gowc::gcm::advance(ctx, p + 1 + r);
    }
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_BEGIN_END, 0);
}

// indices: an RSX offset (location LOCAL or MAIN), type CELL_GCM_DRAW_INDEX_ARRAY_TYPE_32 / _16
// @lib gow1 002366e4 cellGcmSetDrawIndexArray
// @lib gow2 002f10b4 cellGcmSetDrawIndexArray
inline void cellGcmSetDrawIndexArray(CellGcmContextData* ctx, u8 mode, u32 count, u8 type, u8 location, u32 indices) {
    u32 off = indices & 0x1fffffffu;
    u32 lead = ((off + 0x7f) & ~0x7fu) - off;   // indices before the next 128-byte boundary
    lead = type == CELL_GCM_DRAW_INDEX_ARRAY_TYPE_32 ? lead >> 2 : lead >> 1;
    cellGcmReserveMethodSize(ctx, 7);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_INVALIDATE_VERTEX_FILE, 1);
    p[1] = 0u;
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_INDEX_ARRAY_ADDRESS, 2);
    p[3] = off;
    p[4] = u32(location) | (u32(type) << 4);
    p[5] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_BEGIN_END, 1);
    p[6] = u32(mode);
    gowc::gcm::advance(ctx, p + 7);
    u32 first = 0;
    if (lead && count > lead) {
        cellGcmReserveMethodSize(ctx, 2);
        p = gowc::gcm::cur(ctx);
        p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_DRAW_INDEX_ARRAY, 1);
        p[1] = (lead - 1) << 24;
        gowc::gcm::advance(ctx, p + 2);
        count -= lead;
        first = lead;
    }
    while (count > 0x7ff00) {
        cellGcmReserveMethodSize(ctx, 0x800);
        p = gowc::gcm::cur(ctx);
        p[0] = CELL_GCM_METHOD_NI(CELL_GCM_NV4097_DRAW_INDEX_ARRAY, 0x7ff);
        for (u32 i = 0; i < 0x7ff; i++, first += 0x100) p[1 + i] = first | 0xff000000u;
        gowc::gcm::advance(ctx, p + 0x800);
        count -= 0x7ff00;
    }
    u32 n = (count + 0xff) >> 8;
    cellGcmReserveMethodSize(ctx, n + 1);
    p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD_NI(CELL_GCM_NV4097_DRAW_INDEX_ARRAY, n);
    gowc::be<u32>* q = p + 1;
    for (; count > 0x100; count -= 0x100, first += 0x100) *q++ = first | 0xff000000u;
    if (count) *q++ = ((count - 1) << 24) | first;
    gowc::gcm::advance(ctx, q);
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_BEGIN_END, 0);
}

// data: `count` 32-bit words of vertex data, in the order of the enabled attributes (native values)
// @lib gow1 00236ad0 cellGcmSetDrawInlineArray
// @lib gow2 002f14a0 cellGcmSetDrawInlineArray
inline void cellGcmSetDrawInlineArray(CellGcmContextData* ctx, u8 mode, u32 count, const void* data) {
    const u32* src = static_cast<const u32*>(data);
    cellGcmReserveMethodSize(ctx, 6);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD_NI(CELL_GCM_NV4097_INVALIDATE_VERTEX_FILE, 3);   // 0x400c1714
    p[1] = 0u;
    p[2] = 0u;
    p[3] = 0u;
    p[4] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_BEGIN_END, 1);
    p[5] = u32(mode);
    gowc::gcm::advance(ctx, p + 6);
    while (count) {
        u32 n = count < 0x7ff ? count : 0x7ff;
        cellGcmReserveMethodSize(ctx, n + 1);
        p = gowc::gcm::cur(ctx);
        p[0] = CELL_GCM_METHOD_NI(CELL_GCM_NV4097_INLINE_ARRAY, n);
        for (u32 i = 0; i < n; i++) p[1 + i] = src[i];
        gowc::gcm::advance(ctx, p + 1 + n);
        src += n;
        count -= n;
    }
    gowc::gcm::method1(ctx, CELL_GCM_NV4097_SET_BEGIN_END, 0);
}

// ---- memory transfer (NV0039), unverified word order (the RSX acts on BUFFER_NOTIFY, written last)
inline void cellGcmSetTransferData(CellGcmContextData* ctx, u8 mode, u32 dstOffset, s32 dstPitch, u32 srcOffset, s32 srcPitch,
                                   s32 bytesPerRow, s32 rowCount) {
    u32 in = (mode == CELL_GCM_TRANSFER_MAIN_TO_LOCAL || mode == CELL_GCM_TRANSFER_MAIN_TO_MAIN) ? CELL_GCM_DMA_MAIN : CELL_GCM_DMA_LOCAL;
    u32 out = (mode == CELL_GCM_TRANSFER_LOCAL_TO_MAIN || mode == CELL_GCM_TRANSFER_MAIN_TO_MAIN) ? CELL_GCM_DMA_MAIN : CELL_GCM_DMA_LOCAL;
    cellGcmReserveMethodSize(ctx, 3);
    gowc::be<u32>* p = gowc::gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV0039_SET_CONTEXT_DMA_BUFFER_IN, 2);
    p[1] = in;
    p[2] = out;
    gowc::gcm::advance(ctx, p + 3);
    while (rowCount > 0) {
        s32 rows = rowCount < 0x7ff ? rowCount : 0x7ff;
        cellGcmReserveMethodSize(ctx, 9);
        p = gowc::gcm::cur(ctx);
        p[0] = CELL_GCM_METHOD(CELL_GCM_NV0039_OFFSET_IN, 8);
        p[1] = srcOffset;
        p[2] = dstOffset;
        p[3] = u32(srcPitch);
        p[4] = u32(dstPitch);
        p[5] = u32(bytesPerRow);
        p[6] = u32(rows);
        p[7] = 0x101u;   // 1-byte input and output increments
        p[8] = 0u;       // BUFFER_NOTIFY: starts the copy
        gowc::gcm::advance(ctx, p + 9);
        srcOffset += u32(srcPitch * rows);
        dstOffset += u32(dstPitch * rows);
        rowCount -= rows;
    }
}

// ---- size measurement: these only advance `current` by the size the real writer would use (the games
// call them on a scratch context to size command buffers). Names of the first two are not known.

// @lib gow1 00236efc gcmMeasureOneWord
// @lib gow2 002f18cc gcmMeasureOneWord
inline void gcmMeasureOneWord(CellGcmContextData* ctx, u32) { gowc::gcm::measure(ctx, 1); }
// @lib gow1 00236f0c gcmMeasureOneMethod
// @lib gow2 002f18dc gcmMeasureOneMethod
inline void gcmMeasureOneMethod(CellGcmContextData* ctx, u32) { gowc::gcm::measure(ctx, 2); }
// @lib gow1 00236f1c cellGcmSetTextureControlMeasureSize
// @lib gow2 002f18ec cellGcmSetTextureControlMeasureSize
inline void cellGcmSetTextureControlMeasureSize(CellGcmContextData* ctx, u8, u32, u16, u16, u8) { gowc::gcm::measure(ctx, 2); }
// @lib gow1 00236f2c cellGcmSetTextureOptimizationMeasureSize
// @lib gow2 002f18fc cellGcmSetTextureOptimizationMeasureSize
inline void cellGcmSetTextureOptimizationMeasureSize(CellGcmContextData* ctx, u8, u8, u8, u8) { gowc::gcm::measure(ctx, 2); }
// @lib gow1 00236f3c cellGcmSetTextureFilterMeasureSize
// @lib gow2 002f190c cellGcmSetTextureFilterMeasureSize
inline void cellGcmSetTextureFilterMeasureSize(CellGcmContextData* ctx, u8, u16, u8, u8, u8) { gowc::gcm::measure(ctx, 2); }
// @lib gow1 00236f4c cellGcmSetTextureAddressMeasureSize
// @lib gow2 002f191c cellGcmSetTextureAddressMeasureSize
inline void cellGcmSetTextureAddressMeasureSize(CellGcmContextData* ctx, u8, u8, u8, u8, u8, u8, u8) { gowc::gcm::measure(ctx, 2); }
// @lib gow1 00236f5c cellGcmSetFragmentProgramLoadMeasureSize
// @lib gow2 002f192c cellGcmSetFragmentProgramLoadMeasureSize
inline void cellGcmSetFragmentProgramLoadMeasureSize(CellGcmContextData* ctx, const CellCgbFragmentProgramConfiguration* conf) {
    gowc::gcm::measure(ctx, 4 + 2 * u32(__builtin_popcount(u32(conf->texCoordsInputMask))) + 2);
}
// @lib gow1 00236fa0 cellGcmSetVertexProgramLoadMeasureSize
// @lib gow2 002f1970 cellGcmSetVertexProgramLoadMeasureSize
inline void cellGcmSetVertexProgramLoadMeasureSize(CellGcmContextData* ctx, const CellCgbVertexProgramConfiguration* conf, const void*) {
    u32 n = conf->instructionCount;
    gowc::gcm::measure(ctx, ((n & 7) ? (n & 7) * 4 + 1 : 0) + (n >> 3) * 33 + 7);
}
// @lib gow1 00236fe0 cellGcmSetVertexProgramParameterBlockMeasureSize
// @lib gow2 002f19b0 cellGcmSetVertexProgramParameterBlockMeasureSize
inline void cellGcmSetVertexProgramParameterBlockMeasureSize(CellGcmContextData* ctx, u32, u32 words, const void* = nullptr) {
    gowc::gcm::measure(ctx, ((words & 0x1f) ? (words & 0x1f) + 2 : 0) + (words >> 5) * 0x22);
}
// @lib gow1 0023701c cellGcmSetTextureMeasureSize
// @lib gow2 002f19ec cellGcmSetTextureMeasureSize
// @lib gow1 0023746c cellGcmSetTextureBorderMeasureSize
// @lib gow2 002f1e3c cellGcmSetTextureBorderMeasureSize
inline void cellGcmSetTextureMeasureSize(CellGcmContextData* ctx, u8, const CellGcmTexture*) { gowc::gcm::measure(ctx, 9); }
// @lib gow1 00237044 cellGcmSetDrawArraysMeasureSize
// @lib gow2 002f1a14 cellGcmSetDrawArraysMeasureSize
inline void cellGcmSetDrawArraysMeasureSize(CellGcmContextData* ctx, u8, u32, u32 count) {
    u32 n = (count - 1) >> 8, q = n / 0x7ff, r = n - q * 0x7ff;
    gowc::gcm::measure(ctx, q * 0x800 + (r ? r + 1 : 0) + 10);
}
