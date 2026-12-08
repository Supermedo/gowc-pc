// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the GS/VU packet's fill helpers (its
// scratch block, the kind-1 / kind-2 shader fills, the vertex buffers and streams, the strip emitters; moved from
// src/gow1/render/gs_packet.cpp).
#include <cmath>
#include <cstring>

#include "gow1/render/gfx.h"
#include "gow1/render/gs_packet.h"
#include "gow1/render/mesh.h"

extern "C" {
extern gowc::u8 g_00753180[];            // current scene target in the first word (GOW2: its own placeholder)
}

namespace gowc::render {

u8* gs_index_create(GsIndexBuffer* ib, u32 type, s32 count);

namespace {
u8* shader_of(GsDrawPacket* p) { return static_cast<u8*>(p->node.material.get()); }

void fill_shader_matrix(u8* sh, const engine::Mat4* proj) {
    std::memcpy(sh + 0x7c, proj, 0x40);
    sh[0x108] = 0;
    sh[0x109] = 0;
}
}  // namespace

// @gow1 00200208 @gow2 00182aa8  the packet's scratch block; the previous one is freed in 3 frames
void gs_packet_set_scratch(GsDrawPacket* p, GcmHeapBlock* b) {
    if (p->scratch) gfx_vram_free(g_gfx.get(), p->scratch.get());
    p->scratch = b;
}

// @gow1 002005e8 @gow2 00182e88  shader kind 2: the GS projection and the current scene target
void gs_shader_fill_kind2(GsDrawPacket* p, const engine::Mat4* proj, u32 kind, u32 bit10, u32 bit2,
                          u32 pass, u32 slot) {
    u8* sh = shader_of(p);
    fill_shader_matrix(sh, proj);
    *reinterpret_cast<be<u32>*>(sh + 0x78) = 2;
    *reinterpret_cast<be<u32>*>(sh + 0xfc) = kind;
    *reinterpret_cast<be<u32>*>(sh + 0x100) = pass;
    *reinterpret_cast<be<u32>*>(sh + 0x104) = slot;
    *reinterpret_cast<be<u32>*>(sh + 0x10c) = *reinterpret_cast<be<u32>*>(g_00753180);
    *reinterpret_cast<be<u32>*>(sh + 0x120) = bit10;
    *reinterpret_cast<be<u32>*>(sh + 0x124) = bit2;
}

// @gow1 002006bc @gow2 00182f5c  shader kind 1: the GS projection and an extra pointer at +0x10c
void gs_shader_fill_kind1(GsDrawPacket* p, const engine::Mat4* proj, u32 extra, u32 kind, u32 bit10,
                          u32 bit2, u32 pass, u32 slot) {
    u8* sh = shader_of(p);
    fill_shader_matrix(sh, proj);
    *reinterpret_cast<be<u32>*>(sh + 0x78) = 1;
    *reinterpret_cast<be<u32>*>(sh + 0xfc) = kind;
    *reinterpret_cast<be<u32>*>(sh + 0x100) = pass;
    *reinterpret_cast<be<u32>*>(sh + 0x104) = slot;
    *reinterpret_cast<be<u32>*>(sh + 0x10c) = extra;
    *reinterpret_cast<be<u32>*>(sh + 0x120) = bit10;
    *reinterpret_cast<be<u32>*>(sh + 0x124) = bit2;
}

// @gow1 002009e8 @gow2 00183288  interleaved vertex buffer from attr_flags (bits 0,1,2,5); extra bit 4 makes indices
u32 gs_packet_set_vertices(GsDrawPacket* p, s32 count, u32 primitive, u32 extra) {
    const u32 flags = u32(p->attr_flags);
    be<u32>* info = p->vb_info.get();
    p->primitive = primitive;
    p->extra = extra;
    info[0] = 0;
    info[1] = 0;
    info[2] = 0;
    info[3] = 0;
    info[4] = 0;
    u32 stride = 0;
    if (flags & 1) stride = 0xc;
    if (flags & 2) stride += 0xc;
    if (flags & 4) stride += 0x10;
    if (flags & 0x20) stride += 8;
    p->stride = stride;
    s32 pad = 0;
    const u32 bytes = stride * u32(count);
    if (bytes & 0xf) pad = s32(0x10 / stride) + 1;
    u8* data = vertex_buffer_alloc(&p->vb, s32(stride), pad + count);
    p->vb_end = addr_of(data) + bytes;
    p->vb_data = addr_of(data);
    if ((extra & 0x10) == 0) {
        p->ib_data = 0;
        p->ib_end = 0;
        info[4] = u32(p->ib_data);
        info[3] = u32(p->vb_data);
        return bytes;
    }
    const s32 icount = count * 2 + count + 2;
    u8* indices = gs_index_create(&p->ib, 0, icount);
    p->ib_data = addr_of(indices);
    p->ib_end = addr_of(indices) + u32(icount) * 4;
    info[4] = u32(p->ib_data);
    info[3] = u32(p->vb_data);
    return bytes;
}

// @gow1 00200bac @gow2 0018344c  vertex streams from attr_flags onto the packet's format
void gs_packet_bind_streams(GsDrawPacket* p) {
    auto* f = reinterpret_cast<VertexFormat*>(reinterpret_cast<u8*>(p) + 0x48);
    f->base_vertex = 0;
    f->stream_count = 10;
    for (VertexStream& s : f->streams) {
        s.offset = 0;
        s.location = 0;
        s.attr_offset = 0;
        s.type = 0xffff;
        s.stride = 0;
    }
    f->flags = 0;
    const u32 flags = u32(p->attr_flags);
    const u32 stride = u32(p->stride) & 0xff;
    u32 off = 0;
    if (flags & 1) {
        vertex_format_set_stream(f, 0, 0, stride, 1, &p->vb);
        off = 0xc;
    }
    if (flags & 2) {
        vertex_format_set_stream(f, 1, off, stride, 1, &p->vb);
        off += 0xc;
    }
    if (flags & 4) {
        vertex_format_set_stream(f, 2, off, stride, 2, &p->vb);
        off += 0x10;
    }
    if (flags & 0x20) vertex_format_set_stream(f, 5, off, stride, 0, &p->vb);
}

void vertex_format_init(VertexFormat* f, u32 base_vertex);   // 0x216c04 (mesh.cpp)

// ---- the GS strip emitters (pooled_server 0x1deba8): vertices appended at vb_info[3], a triangle
// list of the strip at vb_info[4]. vb_info: 0 next vertex index, 1 index count, 2 vertex count,
// 3 vertex write pointer, 4 index write pointer. A vertex whose fourth word is 0x8000 (the GS ADC
// bit) starts a strip: it closes no triangle.
namespace {
constexpr u32 kGsAdc = 0x8000;
struct GsStripInfo {
    be<u32> next_index;    // 0x00
    be<u32> index_count;   // 0x04
    be<u32> vertex_count;  // 0x08
    be<u32> vertex_out;    // 0x0c
    be<u32> index_out;     // 0x10
};
static_assert(sizeof(GsStripInfo) == 0x14);
GsStripInfo* strip_info(GsDrawPacket* p) { return reinterpret_cast<GsStripInfo*>(p->vb_info.get()); }

// vcfsx: signed words to floats divided by 2^shift
void fixed_to_float(f32 out[4], const be<s32>* in, u32 shift) {
    const f32 scale = 1.0f / f32(1u << shift);
    for (u32 i = 0; i < 4; ++i) out[i] = f32(s32(in[i])) * scale;
}
}  // namespace

// @gow1 0020019c @gow2 00182a3c
be<u32>* gs_packet_vb_info(GsDrawPacket* p) { return p->vb_info.get(); }

// @gow1 00200260 @gow2 00182b00  float xyz scaled by 1/16 (w forced to 1); every vertex after the first two that is not
// an ADC vertex closes a triangle, its winding flipped when the fourth word is 1
void gs_strip_emit_positions(GsDrawPacket* p, s32 count, const be<f32>* in) {
    GsStripInfo* info = strip_info(p);
    u32 index = info->next_index;
    u32 icount = info->index_count;
    u32 vcount = info->vertex_count;
    auto* out = ptr<be<f32>>(u32(info->vertex_out));
    auto* idx = ptr<be<u32>>(u32(info->index_out));
    if (count > 0) {
        for (s32 i = 0; i < count; ++i, in += 4, out += 4) {
            const u32 flag = u32(reinterpret_cast<const be<u32>*>(in)[3]);
            // vmaddfp with {1/16, 1/16, 1/16, 0} and {0, 0, 0, 1}
            for (u32 k = 0; k < 3; ++k) out[k] = std::fma(f32(in[k]), 0.0625f, 0.0f);
            out[3] = std::fma(f32(in[3]), 0.0f, 1.0f);
            if (flag != kGsAdc && index + 1 > 2) {
                if (flag == 1) {
                    idx[0] = index - 1;
                    idx[1] = index - 2;
                } else {
                    idx[0] = index - 2;
                    idx[1] = index - 1;
                }
                idx[2] = index;
                idx += 3;
                icount += 3;
            }
            ++index;
        }
        vcount += count;
    }
    info->vertex_out = addr_of(out);
    info->vertex_count = vcount;
    info->next_index = index;
    info->index_count = icount;
    info->index_out = addr_of(idx);
}

// @gow1 00200378 @gow2 00182c18  fixed-point GS vertices to 0x30-byte floats: position (s.4) plus three optional
// streams a (s.0), b (s.7), c (s.12) (a missing one reads {0,0x80,0,0} / {0x80,..} / zeros). Packed as
// {pos.xyz, a.x} {a.x, a.z, b.x, b.y} {b.z, b.w, c.x, c.y}; triangles always wound (i-2, i-1, i).
void gs_strip_emit_vertices(GsDrawPacket* p, s32 count, const be<s32>* pos, const be<s32>* a, const be<s32>* b,
                            const be<s32>* c) {
    GsStripInfo* info = strip_info(p);
    u32 icount = info->index_count;
    u32 iout = info->index_out;
    u32 vcount = info->vertex_count;
    u32 index = info->next_index;
    u32 vout = info->vertex_out;
    const be<s32> def_a[4] = {0, 0x80, 0, 0};
    const be<s32> def_b[4] = {0x80, 0x80, 0x80, 0x80};
    const be<s32> def_c[4] = {0, 0, 0, 0};
    const u32 step_a = a ? 4 : 0, step_b = b ? 4 : 0, step_c = c ? 4 : 0;
    if (!a) a = def_a;
    if (!b) b = def_b;
    if (!c) c = def_c;
    if (count > 0) {
        auto* out = ptr<be<f32>>(vout);
        auto* idx = ptr<be<u32>>(iout);
        for (s32 i = 0; i < count; ++i) {
            f32 vp[4], va[4], vb[4], vc[4];
            const u32 flag = u32(pos[3]);
            fixed_to_float(vp, pos, 4);
            fixed_to_float(va, a, 0);
            fixed_to_float(vb, b, 7);
            fixed_to_float(vc, c, 12);
            pos += 4;
            a += step_a;
            b += step_b;
            c += step_c;
            const f32 packed[12] = {vp[0], vp[1], vp[2], va[0], va[0], va[2], vb[0], vb[1], vb[2], vb[3], vc[0], vc[1]};
            for (u32 k = 0; k < 12; ++k) out[k] = packed[k];
            out += 12;
            if (flag != kGsAdc && index + 1 > 2) {
                idx[0] = index - 2;
                idx[1] = index - 1;
                idx[2] = index;
                idx += 3;
                icount += 3;
            }
            ++index;
        }
        iout = addr_of(idx);
        vcount += count;
        vout += u32(count) * 0x30;
    }
    info->index_count = icount;
    info->index_out = iout;
    info->vertex_count = vcount;
    info->next_index = index;
    info->vertex_out = vout;
}

// gs_shader_fill_kind0 (GOW1 0x200790 / GOW2 0x183030) moved to src/engine/render/gs_packet_node.cpp

// @gow1 002008fc @gow2 0018319c  'count' 16-byte vertices and 3*count+2 32-bit indices for the strip emitters; returns
// the vertex bytes
u64 gs_packet_begin_strip(GsDrawPacket* p, u32 count) {
    GsStripInfo* info = strip_info(p);
    p->primitive = 0;
    p->stride = 0x10;
    info->next_index = 0;
    p->extra = 0x10;
    info->index_out = 0;
    info->vertex_out = 0;
    info->vertex_count = 0;
    info->index_count = 0;
    const u64 bytes = u64(count & 0x0fffffff) << 4;
    u8* data = vertex_buffer_alloc(&p->vb, 0x10, s32(count));
    const u32 icount = count * 3 + 2;
    p->vb_end = addr_of(data) + u32(bytes);
    p->vb_data = addr_of(data);
    u8* indices = gs_index_create(&p->ib, 0, s32(icount));
    p->ib_data = addr_of(indices);
    info = strip_info(p);
    info->vertex_out = u32(p->vb_data);
    p->ib_end = addr_of(indices) + icount * 4;
    info->index_out = addr_of(indices);
    return bytes;
}

// @gow1 00201208 @gow2 00183aa8  the packet's format reset (a fresh format's streams and flags copied over), then one
// float4 position stream of stride 16
void gs_packet_bind_positions(GsDrawPacket* p) {
    auto* f = reinterpret_cast<VertexFormat*>(reinterpret_cast<u8*>(p) + 0x48);
    VertexFormat tmp;
    vertex_format_init(&tmp, 0);
    f->base_vertex = tmp.base_vertex;
    const u32 n = tmp.stream_count;
    for (u32 i = 0; i < n; ++i) f->streams[i] = tmp.streams[i];
    f->stream_count = n;
    f->flags = tmp.flags;
    vertex_format_set_stream(f, 0, 0, 0x10, 2, &p->vb);
}

}  // namespace gowc::render
