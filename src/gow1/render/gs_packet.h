// SuperMedo God of War Collection PC - decompiled GOW1 (and the parts GOW2 shares): the GS/VU packet render node and
// its shader (gs_packet.cpp; the node's constructor and destructor are shared with GOW2 in
// src/engine/render/gs_packet_node.cpp).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/render/gcm_heap.h"
#include "gow1/render/mesh.h"
#include "gow1/render/shader.h"

namespace gowc::render {

struct GsIndexBuffer;
struct GsIndexVt {
    u8* (*create)(GsIndexBuffer* self, u32 type, s32 count);   // 0x00 0x216280
    void (*slot_04)();                                         // 0x04
    void* slot_08;                                             // 0x08
    void* slot_0c;                                             // 0x0c
};   // (4 slots: g_mesh_vt follows at 0x4d81b8)

struct GsIndexBuffer {
    bep<const GsIndexVt> vt;     // 0x00
    be<s32> type;                // 0x04 -1 until create
    bep<GcmHeapBlock> block;     // 0x08
    be<s32> bytes;               // 0x0c
};
static_assert(sizeof(GsIndexBuffer) == 0x10);

struct GsDrawPacket {
    RenderNode node;                         // 0x00
    be<s32> unused_14;                       // 0x14 -1
    be<f32> transform[12];                   // 0x18 3x4 identity
    be<u32> fmt_base;                        // 0x48 VertexFormat (streams + flags only)
    be<u32> fmt_stream_count;                // 0x4c
    VertexStream streams[10];                // 0x50
    be<u32> fmt_flags;                       // 0xf0
    VertexBuffer vb;                         // 0xf4
    GsIndexBuffer ib;                        // 0xf8
    bep<be<u32>> vb_info;                    // 0x108 0x14-byte helper
    be<u32> vb_data;                         // 0x10c
    be<u32> vb_end;                          // 0x110
    be<u32> stride;                          // 0x114
    be<u32> ib_data;                         // 0x118
    be<u32> ib_end;                          // 0x11c
    bep<GcmHeapBlock> scratch;               // 0x120
    be<u32> primitive;                       // 0x124
    be<u32> attr_flags;                      // 0x128
    be<u32> extra;                           // 0x12c
};
static_assert(sizeof(GsDrawPacket) == 0x130);

struct GsPacketShader : Shader {
    be<u32> kind;                // 0x78 1 or 2 (the fill helpers)
    engine::Mat4 projection;     // 0x7c identity until fill
    engine::Mat4 extra;          // 0xbc identity
    be<u32> pass_kind;           // 0xfc
    be<u32> pass;                // 0x100
    be<u32> slot;                // 0x104
    u8 flag_108;                 // 0x108
    u8 flag_109;                 // 0x109
    u8 _10a[2];
    be<u32> extra_ptr;           // 0x10c
    be<f32> ones[4];             // 0x110
    be<u32> bit10;               // 0x120
    be<u32> bit2;                // 0x124
};
static_assert(sizeof(GsPacketShader) == 0x128);

extern const GsIndexVt g_gs_index_vt;      // 0x4d81a8 (GOW2 0x513258)
extern const RenderNodeVt g_gs_packet_vt;  // 0x4d7e48 (GOW2 0x513288: src/gow2/render/gs_packet2.cpp)
extern const ShaderVt g_gs_shader_vt;      // 0x4d7e68 (GOW2 0x5132a8: the same)

u8* gs_index_create(GsIndexBuffer* ib, u32 type, s32 count);   // 0x216280
void gs_index_release(GsIndexBuffer* ib);                      // 0x216244
void gs_index_construct(GsIndexBuffer* ib);                    // 0x2163f4
void gs_index_nop();                                           // 0x3c4a20
void gs_packet_node_destruct(RenderNode* self);                // 0x2014c0
void gs_packet_node_destroy(RenderNode* self);                 // 0x2013d0
// (src/engine/render/gs_packet_fill.cpp; GOW2 0x182a3c..0x183aa8)
be<u32>* gs_packet_vb_info(GsDrawPacket* p);                                                   // 0x20019c
void gs_packet_set_scratch(GsDrawPacket* p, GcmHeapBlock* b);                                  // 0x200208
void gs_shader_fill_kind2(GsDrawPacket* p, const engine::Mat4* proj, u32 kind, u32 bit10, u32 bit2, u32 pass,
                          u32 slot);                                                           // 0x2005e8
void gs_shader_fill_kind1(GsDrawPacket* p, const engine::Mat4* proj, u32 extra, u32 kind, u32 bit10, u32 bit2,
                          u32 pass, u32 slot);                                                 // 0x2006bc
void gs_shader_fill_kind0(GsDrawPacket* p, const engine::Mat4* proj, const engine::Mat4* extra, u32 extra_ptr,
                          u64 flags, u32 pass_kind, u32 pass, u32 slot, const be<f32>* colour);   // 0x200790
u32 gs_packet_set_vertices(GsDrawPacket* p, s32 count, u32 primitive, u32 extra);              // 0x2009e8
void gs_packet_bind_streams(GsDrawPacket* p);                                                  // 0x200bac
void gs_strip_emit_positions(GsDrawPacket* p, s32 count, const be<f32>* in);                   // 0x200260
void gs_strip_emit_vertices(GsDrawPacket* p, s32 count, const be<s32>* pos, const be<s32>* a, const be<s32>* b,
                            const be<s32>* c);                                                 // 0x200378
u64 gs_packet_begin_strip(GsDrawPacket* p, u32 count);                                         // 0x2008fc
void gs_packet_bind_positions(GsDrawPacket* p);                                                // 0x201208

}  // namespace gowc::render
