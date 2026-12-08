// SuperMedo God of War Collection PC - decompiled GOW1: a shader's draw (the draw slot every shader class
// shares), the base class's parameter records and the shader-constant ring.
//
// A draw writes its parameter records ({hash, bytes, data}, see ConstWriter) into a 512 KB ring in main
// memory: one block per pass (kind 0) and one per item (kind 1). The Renderer_SPU job of each item reads
// them from there (technique_submit). The draw ends with a type-1 job: once the SPU is past every job
// before it, it writes the ring position back, and a draw that finds less than 64 KB free waits for that.
#include <atomic>
#include <cmath>
#include <cstring>

#include "gow1/engine/stopwatch.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gow1/render/mesh.h"
#include "gow1/render/shader.h"
#include "gow1/render/shader_hashes.h"
#include "gow1/render/technique.h"
#include "platform/time.h"
#include "sdk/ps3_api.h"

// the timebase frequency engine/stopwatch.cpp reads on the first stopwatch_construct (guard byte at +0,
// the u64 at +8)
extern "C" gowc::u8 g_00810360[0x10];
extern gowc::u8 g_007d7298[];   // the default shader's tables (shader_hashes.cpp)

namespace gowc::render {

namespace {
constexpr u32 kConstRingSize = 0x80000;
constexpr u32 kConstRingReserve = 0x10000;   // what one draw may write
}  // namespace

u8 g_const_ring_writing;                          // @gow1 007531f8 @gow2 00636488 a writer is open
be<u32> g_const_ring_draw_start;                  // @gow1 007531fc the draw's first byte (0 between draws)
alignas(128) u8 g_const_ring[kConstRingSize];     // @gow1 00753200
bep<u8> g_const_ring_pos = g_const_ring;          // @gow1 005318e0 @gow2 0056c630 where the next records go
be<u32> g_const_ring_spu_pos = addr_of(g_const_ring);   // @gow1 005318f0 @gow2 0056c640 how far the SPU has read (it writes it)

namespace {

u32 ring_pos() { return addr_of(g_const_ring_pos.get()); }

// @gow1 00272f24 @gow2 0019439c  a stopwatch's elapsed time in microseconds (an engine stopwatch method; only this file
// calls it). 64-bit signed divide, the product wraps like the PS3's mulli chain; the result is cut to 32 bits.
u32 stopwatch_elapsed_us(const engine::Stopwatch* w) {
    u64 now;
    do now = platform::timebase();   // engine read_timebase 0x274e90: until the low word is non-zero
    while (u32(now) == 0);
    const u64 ticks = now - u64(w->start);
    const s64 freq = s64(u64(*reinterpret_cast<const be<u64>*>(g_00810360 + 8)));
    return u32(s64(ticks * 1000000u) / freq);
}

// the SPU's word (the PS3 reads it with a reservation: an atomic load)
u32 spu_pos() {
    be<u32> v;
    v.raw = std::atomic_ref<u32>(g_const_ring_spu_pos.raw).load(std::memory_order_acquire);
    return v;
}

}  // namespace

// @gow1 0020e5bc @gow2 0017e8a4  a writer at the ring position (16-aligned)
void const_writer_open(ConstWriter* w) {
    g_const_ring_writing = 1;
    u8* p = ptr<u8>((ring_pos() + 15) & ~15u);
    w->cur = p;
    w->start = p;
}

// @gow1 0020e218 @gow2 0017e500  the records stay in the ring
void const_writer_close(const ConstWriter* w) {
    g_const_ring_writing = 0;
    g_const_ring_pos = w->cur.get();
}

// @gow1 0020e388 @gow2 0017e670  a draw starts: back to the ring's start when less than 64 KB are left before its end, then
// wait until the SPU has read far enough that more than 64 KB are free (the peak use and the time waited go
// to the frame's statistics)
void const_ring_begin_draw() {
    if (ring_pos() + kConstRingReserve > addr_of(g_const_ring) + kConstRingSize) g_const_ring_pos = g_const_ring;
    engine::Stopwatch sw;
    engine::stopwatch_construct(&sw);
    bool waited = false;
    for (;;) {
        s32 free = s32(spu_pos() - ring_pos());
        if (free <= 0) free += s32(kConstRingSize);
        const s32 used = s32(kConstRingSize) - free;
        Gfx* g = g_gfx;
        if (!(s32(g->const_ring_peak) >= used)) g->const_ring_peak = used;
        if (free > s32(kConstRingReserve)) break;
        sys_timer_usleep(5);
        waited = true;
    }
    if (waited) g_gfx->const_ring_wait_us = u32(g_gfx->const_ring_wait_us) + stopwatch_elapsed_us(&sw);
    g_const_ring_draw_start = ring_pos();
}

// @gow1 0020e330 @gow2 0017e618  the draw is queued: the SPU writes the ring position back once it gets here
void const_ring_end_draw() {
    g_const_ring_draw_start = 0;
    struct WriteJob {
        be<u32> type;    // 0x00 1
        be<u32> ea;      // 0x04
        be<u32> value;   // 0x08
        u8 _0c[0xd4];    // (stack garbage on the PS3)
    };
    static_assert(sizeof(WriteJob) == 0xe0);
    WriteJob job{};
    job.type = 1;
    job.ea = addr_of(&g_const_ring_spu_pos);
    job.value = ring_pos();
    gfx_push_fragment_job(g_gfx, &job);
}

// @gow1 0020f894 @gow2 00165314  (slot 0x14) one pass of the output state's technique: both kinds of records in one
// writer (there is no draw-list item; its node slot holds the device's default transform), then the SPU
// job and the ring write-back. Used by 2D text and filled boxes.
void shader_begin_draw(Shader* self) {
    const u32 mode = g_gfx->_0ac;
    auto* out = reinterpret_cast<OutputState*>(g_gfx->_0bc.get());
    const_ring_begin_draw();
    CompiledTechnique* t = out->technique.get();
    technique_pass_count(t);
    technique_begin_pass(t, 0);
    DrawEntry item{};
    item.node = reinterpret_cast<RenderNode*>(g_gfx->transform.get());
    ConstWriter w;
    const_writer_open(&w);
    self->vt->set_constants(self, 0, &item, 0, mode, &w);
    self->vt->set_constants(self, 0, &item, 1, mode, &w);
    const_writer_close(&w);
    const s32 consts_size = s32(u32(addr_of(w.cur.get()) - addr_of(w.start.get())) & ~3u);
    technique_submit(t, self->params[mode].get(), s32(u32(self->params_size[mode])), w.start.get(), consts_size,
                     nullptr, 0);
    const_ring_end_draw();
}

// @gow1 0020f83c @gow2 001652bc  (slot 0x18) the technique's after-draw, then the pass and the technique
void shader_end_draw(Shader* /*self*/) {
    auto* out = reinterpret_cast<OutputState*>(g_gfx->_0bc.get());
    CompiledTechnique* t = out->technique.get();
    technique_after_draw(t);
    technique_end_pass(t);
    technique_end(t);
}

// @gow1 0020fa30 @gow2 001654b0  Each of the shader's passes runs the output state's current technique (its first pass):
// the pass's records, then per item its records, the SPU job filling the item's command hole, the node's
// vertex arrays and draw call, and the label releasing its fragment program. Without a technique only the
// shader's begin/end slots run.
void shader_draw(Shader* self, const DrawEntry* items, s32 count) {
    const u32 mode = g_gfx->_0ac;
    auto* out = reinterpret_cast<OutputState*>(g_gfx->_0bc.get());
    const_ring_begin_draw();
    for (s32 pass = 0; pass < s32(self->pass_count); ++pass) {
        self->vt->begin_pass(self, pass, items);
        CompiledTechnique* t = out->technique.get();
        if (!t) {
            self->vt->end_pass(self, pass, items);
            continue;
        }
        technique_pass_count(t);   // (the result is not used)
        technique_begin_pass(t, 0);
        ConstWriter pass_consts;
        const_writer_open(&pass_consts);
        self->vt->set_constants(self, pass, items, 0, mode, &pass_consts);
        const_writer_close(&pass_consts);
        for (s32 i = 0; i < count; ++i) {
            const DrawEntry* item = &items[i];
            ConstWriter item_consts;
            const_writer_open(&item_consts);
            self->vt->set_constants(self, pass, item, 1, mode, &item_consts);
            const_writer_close(&item_consts);
            technique_submit(t, self->params[mode].get(), s32(u32(self->params_size[mode])), pass_consts.start.get(),
                             s32(u32(addr_of(pass_consts.cur.get()) - addr_of(pass_consts.start.get())) & ~3u),
                             item_consts.start.get(),
                             s32(u32(addr_of(item_consts.cur.get()) - addr_of(item_consts.start.get())) & ~3u));
            RenderNode* node = item->node.get();
            node->vt->draw(node, self->vertex_map);
            technique_after_draw(t);
        }
        technique_end_pass(t);
        self->vt->end_pass(self, pass, items);
        technique_end(t);
    }
    const_ring_end_draw();
}

namespace {

// A colour constant in the linear mode: green and blue squared (red is not: the PS3 code skips it), then
// through the 8-bit ARGB format and back (x255 clamped above, rounded, and the byte of each).
void quantize_linear(f32 c[4]) {
    c[1] = c[1] * c[1];
    c[2] = c[2] * c[2];
    u8 b[4];
    for (int i = 0; i < 4; ++i) {
        f32 x = c[i] * 255.0f;
        if (!(x < 255.0f)) x = 255.0f;
        b[i] = u8(s32(x + 0.5f));
    }
    const u32 argb = u32(b[3]) << 24 | u32(b[0]) << 16 | u32(b[1]) << 8 | b[2];
    c[0] = f32((argb >> 16) & 0xff) / 255.0f;
    c[1] = f32((argb >> 8) & 0xff) / 255.0f;
    c[2] = f32(argb & 0xff) / 255.0f;
    c[3] = f32(argb >> 24) / 255.0f;
}

void put_color(ConstWriter* w, u32 hash, f32 r, f32 g, f32 b, f32 a, bool linear) {
    f32 c[4] = {r, g, b, a};
    if (linear) quantize_linear(c);
    const be<f32> v[4] = {c[0], c[1], c[2], c[3]};
    const_writer_put16(w, hash, v);
}

}  // namespace

// @gow1 0021152c @gow2 00166fac  kind 0: the camera and projection matrices, the eye position, the bound surface's size and,
// while a view is drawn, its target texture, near/far planes and depth range. Kind 1: the item's world matrix
// (its node's 3x4) and world-view-projection (also kept in the shader), the additive (black) and modulate
// (white) colours and a zero external parameter.
void shader_set_constants(Shader* self, s32, const DrawEntry* item, u32 kind, u32 mode, ConstWriter* w) {
    const CommonParamHashes& h = g_007d3200;
    if (kind == 0) {
        const_writer_put64(w, h.view, g_gfx->matrix_290);
        const_writer_put64(w, h.projection, g_gfx->matrix_050);
        const_writer_put64(w, h.view_projection, g_gfx->matrix_2d0);
        const be<f32>* camera = g_gfx->matrix_250;
        const be<f32> eye[4] = {camera[12], camera[13], camera[14], 1.0f};
        const_writer_put16(w, h.eye_position, eye);
        const f32 width = f32(s32(g_gfx->surface_width)), height = f32(s32(g_gfx->surface_height));
        const be<f32> dims[4] = {width, height, 1.0f / width, 1.0f / height};
        const_writer_put16(w, h.rt_dimensions, dims);
        DrawContext* c = g_draw_context.get();
        if (!c || !c->view) return;
        SceneView* v = c->view.get();
        if (Texture* target = v->targets.color[0].get())
            const_writer_put_texture(w, h.frame_buffer_texture, target, 1, 1, 0);
        const f32 n = v->znear, f = v->zfar;
        const be<f32> near_far[4] = {n, f, f - n, n * f};
        const_writer_put16(w, h.rt_near_far, near_far);
        const f32 zmin = v->targets.zmin, zmax = v->targets.zmax;
        const be<f32> range[4] = {zmin, zmax, zmax - zmin, 1.0f / (zmax - zmin)};
        const_writer_put16(w, h.rt_depth_range, range);
        return;
    }
    if (kind != 1) return;

    RenderNode* node = item->node.get();
    const be<f32>* m = node->vt->transform(node);
    const be<f32> world[16] = {m[0], m[1], m[2],  0.0f, m[3],  m[4],  m[5],  0.0f,
                               m[6], m[7], m[8],  0.0f, m[9], m[10], m[11], 1.0f};
    const_writer_put64(w, h.world, world);
    // world * view-projection, each element summed as the PS3 code's fused multiply-adds
    const be<f32>* vp = g_gfx->matrix_2d0;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            f32 x = f32(world[r * 4 + 1]) * f32(vp[4 + c]);
            x = std::fma(f32(world[r * 4 + 0]), f32(vp[0 + c]), x);
            x = std::fma(f32(world[r * 4 + 2]), f32(vp[8 + c]), x);
            x = std::fma(f32(world[r * 4 + 3]), f32(vp[12 + c]), x);
            self->world_view_projection[r * 4 + c] = x;
        }
    }
    const_writer_put64(w, h.world_view_projection, self->world_view_projection);
    const bool linear = mode == 1;
    put_color(w, h.additive_color, 0.0f, 0.0f, 0.0f, 1.0f, linear);
    put_color(w, h.modulate_color, 1.0f, 1.0f, 1.0f, 1.0f, linear);
    const be<u32> zero[4] = {0, 0, 0, 0};
    const_writer_put16(w, h.external_shader_param, zero);
}

namespace {

void put_xyz1(ConstWriter* w, u32 hash, const be<f32>* v) {
    const be<f32> q[4] = {v[0], v[1], v[2], 1.0f};
    const_writer_put16(w, hash, q);
}

const ShaderParamHashes& params_c() {
    return *reinterpret_cast<const ShaderParamHashes*>(g_007d7298 + 0x2160);
}

}  // namespace

// @gow1 00213988 @gow2 0017ff54  (the same code; checked it) ModelShader set_constants (vt 0x4d80f4). Kind != 1 writes nothing; kind 1 the item's
// material record (0x60 bytes, indexed by pass / unk_34), skin transforms, lights, and the mesh matrix
// as g_Projection.
void model_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 /*mode*/,
                               ConstWriter* w) {
    if (kind != 1) return;
    auto* node = static_cast<StreamNode*>(item->node.get());
    auto* mesh = ptr<MeshNode>(u32(node->_10));
    if (!u32(item->_08)) {
        const_writer_put64(w, g_007d3200.projection, mesh->matrix);
        return;
    }

    const u32 rec_i = u32(pass) / u32(self->unk_34);
    auto* slice = ptr<u8>(u32(item->_08) + rec_i * 0x60 + 0xc);
    const ShaderParamHashes& p = params_c();
    const u64 key = item->key;
    const u32 lit = (u32(slice[0x5c]) & u32(key >> 20)) | u32((key >> 28) & 0x1ff);
    if (lit & 8) {
        put_xyz1(w, p.light_dir[0], reinterpret_cast<const be<f32>*>(reinterpret_cast<u8*>(mesh) + 0x8c));
        put_xyz1(w, p.light_dir[1], reinterpret_cast<const be<f32>*>(reinterpret_cast<u8*>(mesh) + 0x98));
        const_writer_put16(w, p.light_color[0], reinterpret_cast<u8*>(mesh) + 0xa4);
        const_writer_put16(w, p.light_color[1], reinterpret_cast<u8*>(mesh) + 0xb4);
        const_writer_put16(w, p.ambient, reinterpret_cast<u8*>(mesh) + 0xc4);
    }

    const be<f32> frozen[4] = {*reinterpret_cast<be<f32>*>(slice + 0x58), 0.0f, 0.0f, 0.0f};
    const_writer_put16(w, p.frozen_amount, frozen);

    const u32 joints_off = 0x18 + u32(key >> 63) * 4;
    const u32 joints = u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(node) + joints_off));
    if (joints) {
        const MeshStream* stream = node->stream.get();
        const be<u32>* first = stream->bones.first.get();
        const be<u32>* last = stream->bones.last.get();
        if (!first || last == first) {
            const_writer_put64(w, p.transforms[0], ptr<void>(joints));
        } else {
            const u32 n = u32(last - first);
            for (u32 i = 0; i < n; ++i) {
                if (!stream->bones.first) break;
                const u32 index = stream->bones.first.get()[i];
                const_writer_put64(w, p.transforms[i], ptr<u8>(joints) + index * 64);
            }
        }
    }

    const_writer_put16(w, p.material_color, slice + 8);
    const_writer_put16(w, p.emissive, slice + 0x18);
    be<f32> specular[4] = {*reinterpret_cast<be<f32>*>(slice + 0x28), *reinterpret_cast<be<f32>*>(slice + 0x2c),
                           *reinterpret_cast<be<f32>*>(slice + 0x30), *reinterpret_cast<be<f32>*>(slice + 0x34)};
    specular[3] = f32(specular[3]) * f32(mesh->_d4);
    const_writer_put16(w, p.specular, specular);

    Texture* tex = ptr<Texture>(u32(*reinterpret_cast<be<u32>*>(slice + 4)));
    if (!tex) tex = gfx_default_texture(g_gfx);
    const u32 flags = u32(*reinterpret_cast<be<u32>*>(slice));
    // the clamp bits 20 (s) and 22 (t), as the BasicShader (0x213c04 / 0x213c0c rldicl 42 / 44: was 19 / 21)
    const_writer_put_texture(w, p.texture, tex, (flags >> 20) & 1, (flags >> 22) & 1, 0);

    put_xyz1(w, p.uv_transform[0], reinterpret_cast<const be<f32>*>(slice + 0x3c));
    put_xyz1(w, p.uv_transform[1], reinterpret_cast<const be<f32>*>(slice + 0x48));
    const_writer_put64(w, g_007d3200.projection, mesh->matrix);
}

}  // namespace gowc::render
