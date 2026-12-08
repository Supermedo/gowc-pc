// SuperMedo God of War Collection PC - decompiled GOW1: drawing with a compiled technique (see
// compiled_shader.h). A shader's draw (shader_draw.cpp) walks the technique's passes: a pass binds its
// render targets and writes its render states, then each draw item gets an RSX command-buffer hole that
// the renderer's SPU program (spu/renderer_spu.cpp) fills with the pass's programs, constants and
// textures, and a label the RSX writes once it is past the item (how far the fragment-program ring may be
// reused). The pass's reset states end it.
#include "gow1/render/technique.h"

#include <cstring>

#include "gow1/core/log.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "sdk/gcm_inline.h"
#include "sdk/ps3_api.h"
#include "sdk/spurs.h"

namespace gowc::render {

be<u32> g_fragment_job_seq = 0;   // @gow1 007fd4ec @gow2 00636484 the fragment jobs sent (the job's sequence word)

using namespace gowc::ps3;

namespace {

CompiledPass* current_pass(CompiledTechnique* t) { return t->passes.first.get()[s32(t->current)].get(); }
const PassHeader* header(const CompiledPass* p) { return reinterpret_cast<const PassHeader*>(p->data.get()); }

// the view being drawn's targets
const RenderTargets* view_targets() { return &g_draw_context->view->targets; }

// copies a block of pre-built RSX commands into the command buffer
void put_commands(const u8* data, u32 offset, u32 bytes) {
    const u32 words = bytes >> 2;
    if (s32(words) <= 0) return;
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    cellGcmReserveMethodSize(ctx, words);
    std::memcpy(gCellGcmCurrentContext->current.get(), data + offset, bytes);
    CellGcmContextData* c = gCellGcmCurrentContext.get();
    c->current = c->current.get() + words;
}

}  // namespace

// ---------------------------------------------------------------- the device side

// @gow1 001f4aec @gow2 0014e124  makes the RSX wait until everything drawn so far is written (a back-end label it then
// waits for), for a pass reading a target the previous ones drew
void gfx_wait_for_targets(Gfx* g) {
    const u8 index = u8(u32(g->_234));
    cellGcmSetWriteBackEndLabel(gCellGcmCurrentContext.get(), index, g->_238);
    cellGcmSetWaitLabel(gCellGcmCurrentContext.get(), index, g->_238);
    g->_238 = g->_238 + 1;
}

// @gow1 001f5f58 @gow2 0014f590  space for one fragment program in the report block's ring (it grows down from the last
// 0x200 bytes and wraps to the top). The RSX's label holds the ring position of the last item it finished
// (technique_after_draw); while the new space overlaps what it may still read, flush and wait.
void gfx_report_alloc(GfxReport* r, s32 size, u32* ea, u32* offset) {
    const u32 bytes = u32(size + 0x7f) & ~0x7fu;
    u32 cur = addr_of(r->report_area.get());
    const u32 next = cur - bytes;
    const u32 base = addr_of(r->block->address.get());
    const u32 top = base + 0x400000 - bytes - 0x200;
    bool first = true, waited = false;
    for (;;) {
        u32 rsx;
        if (first) {
            rsx = r->label_value;   // the value read last time
            first = false;
        } else {
            rsx = *r->label;
            r->label_value = rsx;
            waited = false;
        }
        const bool busy = (cur > rsx && rsx >= next) || (base > next && rsx >= top);
        if (busy) {
            cellGcmFlush(gCellGcmCurrentContext.get());
            sys_timer_usleep(5);
            waited = true;
            continue;
        }
        cur = base > next ? top : next;
        *ea = cur;
        *offset = r->offset + (cur - base);
        if (!waited) break;   // (after a wait the PS3 checks once more, with a fresh label)
    }
    r->report_area = ptr<u8>(cur);
}

// @gow1 001f6204 @gow2 0014f83c  a job for the renderer's SPU task (0xe0 bytes; the queue is full: wait)
void gfx_push_fragment_job(Gfx* g, const void* job) {
    _cellSpursLFQueuePushBody(reinterpret_cast<CellSpursLFQueue*>(g->frag_queue.get()), job, 3);
}

// @gow1 001f61c0 @gow2 0014f7f8  a type-3 job on the particle queue (the GS/VU packet builder's SPU sender)
void gfx_push_particle_job(Gfx* g, const void* job) {
    const s32 rc =
        _cellSpursLFQueuePushBody(reinterpret_cast<CellSpursLFQueue*>(g->particle_queue.get()), job, 3);
    if (rc != 0) core::log_printf("cellSpursLFQueuePush error: %8.8x\n", rc);   // printf 0x324670
}

// ---------------------------------------------------------------- passes

// @gow1 00203a84 @gow2 0015ba94  binds the pass's render targets
void pass_set_targets(CompiledPass* p) {
    Gfx* g = g_gfx.get();
    switch (s32(p->target_kind)) {
    case 0:
        gfx_set_targets(g, view_targets());
        break;
    case 1: {   // the view's, without the colour targets the pass masks out
        RenderTargets t = *view_targets();
        for (int i = 0; i < 4; ++i)
            if (p->keep_color[i] == 0) t.color[i] = nullptr;
        gfx_set_targets(g, &t);
        break;
    }
    case 2: {   // none
        RenderTargets t;
        for (auto& c : t.color) c = nullptr;
        t.depth = nullptr;
        t.zmin = 0.0f;
        t.zmax = 1.0f;
        t.viewport_mode = 1;
        t.scissor_inset = 0;
        gfx_set_targets(g, &t);
        break;
    }
    case 3: {   // the named target alone
        if (!p->target)
            p->target = gfx_named_target(reinterpret_cast<OutputState*>(g->_0bc.get()), p->name.myptr());
        RenderTargets t;
        t.color[0] = p->target.get();
        for (int i = 1; i < 4; ++i) t.color[i] = nullptr;
        t.depth = nullptr;
        t.zmin = 0.0f;
        t.zmax = 1.0f;
        t.viewport_mode = 0;
        t.scissor_inset = 0;
        gfx_set_targets(g_gfx.get(), &t);
        break;
    }
    default:   // -1: keep the bound targets
        break;
    }
}

// @gow1 002025ac @gow2 0015a5bc  after a kind-1 pass: the view's targets again
void pass_restore_targets(CompiledPass* p) {
    if (s32(p->target_kind) == 1) gfx_set_targets(g_gfx.get(), view_targets());
}

// @gow1 00226264 @gow2 0017813c  the pass's render states, then its flags: depth test off unless the pass wants it and a
// depth target is bound; the colour mask and antialiasing go to the output state; a pass reading the
// previous passes' targets waits for them and drops the texture cache
void pass_apply(CompiledPass* p) {
    const u8* data = p->data.get();
    const PassHeader* h = header(p);
    put_commands(data, h->set_state, h->set_state_size);
    Gfx* g = g_gfx.get();
    const auto* flags = reinterpret_cast<const PassFlags*>(data + u32(h->pass_data));
    if (!g->targets.depth || flags->depth_test == 0) cellGcmSetDepthTestEnable(gCellGcmCurrentContext.get(), 0);
    auto* out = reinterpret_cast<OutputState*>(g_gfx->_0bc.get());
    out->write_r = flags->red;
    out->write_g = flags->green;
    out->write_b = flags->blue;
    out->write_a = flags->alpha;
    out->alpha_to_coverage = flags->alpha_to_coverage;
    out->no_antialiasing = flags->force_disable_aa;
    if (flags->wait_for_target) {
        gfx_wait_for_targets(g_gfx.get());
        cellGcmSetInvalidateTextureCache(gCellGcmCurrentContext.get(), 1);
        cellGcmSetInvalidateTextureCache(gCellGcmCurrentContext.get(), 2);
    }
}

// @gow1 0022610c @gow2 00177fe4
s32 technique_pass_count(const CompiledTechnique* t) { return s32(t->passes.size()); }

// @gow1 00226e48 @gow2 00178d20  starts pass i: its targets and render states
s32 technique_begin_pass(CompiledTechnique* t, s32 i) {
    t->current = i;
    pass_set_targets(t->passes.first.get()[i].get());
    pass_apply(current_pass(t));
    return s32(current_pass(t)->_04);
}

// @gow1 00226ed4 @gow2 00178dac  one draw item's pass setup: a hole in the command buffer for the SPU (16-aligned, its
// first word a jump to itself until the SPU fills it), space in the ring for the patched fragment program,
// and the job naming the parameter records (the shader's, the pass's and the item's)
void technique_submit(CompiledTechnique* t, const u8* params, s32 params_size, const u8* pass_consts,
                      s32 pass_consts_size, const u8* item_consts, s32 item_consts_size) {
    CompiledPass* p = current_pass(t);
    const u32 command_size = header(p)->command_size;
    cellGcmReserveMethodSize(gCellGcmCurrentContext.get(), u32((s32(command_size) >> 2) + 3));
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    while (addr_of(ctx->current.get()) & 15) {
        be<u32>* w = ctx->current.get();
        ctx->current = w + 1;
        *w = 0;
    }
    be<u32>* hole = ctx->current.get();
    be<u32> hole_offset, next_offset;
    cellGcmAddressToOffset(hole, &hole_offset);
    ctx = gCellGcmCurrentContext.get();
    ctx->current = hole + 1;
    *hole = 0x20000000u | u32(hole_offset);
    cellGcmAddressToOffset(hole + 1, &next_offset);
    gCellGcmCurrentContext->current = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(hole) + command_size);

    struct Job {
        be<u32> type;               // 0x00 0
        be<u32> pass;               // 0x04
        be<u32> params;             // 0x08
        be<u32> pass_consts;        // 0x0c
        be<u32> item_consts;        // 0x10
        be<u32> fp_ucode;           // 0x14
        be<u32> fp_offset;          // 0x18
        be<u32> hole;               // 0x1c
        be<u32> hole_next;          // 0x20
        be<u32> seq;                // 0x24
        be<u16> pass_size, params_size, pass_consts_size, item_consts_size;   // 0x28
        u8 _30[0xb0];               // (stack garbage on the PS3)
    };
    static_assert(sizeof(Job) == 0xe0);
    Job job{};
    job.seq = g_fragment_job_seq;
    g_fragment_job_seq = g_fragment_job_seq + 1;
    job.pass = addr_of(p->data.get());
    job.params = addr_of(params);
    job.pass_consts = addr_of(pass_consts);
    job.item_consts = addr_of(item_consts);
    job.type = 0;
    u32 fp_ea = 0, fp_offset = 0;
    gfx_report_alloc(g_gfx->report.get(), s32(header(p)->fragment_ucode_size), &fp_ea, &fp_offset);
    job.fp_ucode = fp_ea;
    job.hole = addr_of(hole);
    job.hole_next = next_offset;
    job.fp_offset = fp_offset;
    job.pass_size = u16(u32(p->size));
    job.params_size = u16(params_size);
    job.pass_consts_size = u16(pass_consts_size);
    job.item_consts_size = u16(item_consts_size);
    gfx_push_fragment_job(g_gfx.get(), &job);
}

// @gow1 002270d4 @gow2 00178fac  after an item's draw: the RSX writes the ring position of its fragment program to the
// report label once its texture reads are done
void technique_after_draw(CompiledTechnique*) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    GfxReport* r = g_gfx->report.get();
    const u32 position = addr_of(r->report_area.get());
    const u32 index = r->label_index;
    if (ctx->end.get() < ctx->current.get() + 4 && ctx->callback(ctx, 4) != 0) return;
    be<u32>* w = ctx->current.get();
    w[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SEMAPHORE_OFFSET, 1);
    w[1] = (index << 4) & 0xff0;
    w[2] = CELL_GCM_METHOD(CELL_GCM_NV4097_TEXTURE_READ_SEMAPHORE_RELEASE, 1);
    w[3] = position;
    ctx->current = w + 4;
}

// @gow1 002271f4 @gow2 001790cc  ends the pass: targets back, its reset states, depth test on, output state defaults
void technique_end_pass(CompiledTechnique* t) {
    pass_restore_targets(current_pass(t));
    CompiledPass* p = current_pass(t);
    const PassHeader* h = header(p);
    put_commands(p->data.get(), h->reset_state, h->reset_state_size);
    cellGcmSetDepthTestEnable(gCellGcmCurrentContext.get(), 1);
    t->current = -1;
    auto* out = reinterpret_cast<OutputState*>(g_gfx->_0bc.get());
    out->no_antialiasing = 0;
    out->write_a = 1;
    out->write_r = 1;
    out->write_g = 1;
    out->write_b = 1;
    out->alpha_to_coverage = 0;
}

// @gow1 00226108 @gow2 00177fe0  (nothing)
void technique_end(CompiledTechnique*) {}

// @gow1 00226184 @gow2 0017805c  a pass's reset states, depth test on, the output state's write masks back to defaults
// (technique_end_pass without the targets and the current pass)
void pass_reset_states(CompiledPass* p) {
    const PassHeader* h = header(p);
    put_commands(p->data.get(), h->reset_state, h->reset_state_size);
    cellGcmSetDepthTestEnable(gCellGcmCurrentContext.get(), 1);
    auto* out = reinterpret_cast<OutputState*>(g_gfx->_0bc.get());
    out->write_a = 1;
    out->write_r = 1;
    out->write_g = 1;
    out->write_b = 1;
    out->no_antialiasing = 0;
    out->alpha_to_coverage = 0;
}

// @gow1 00226058 @gow2 00177f30  the records {u32 id, u32 bytes, data} of [data, data + size): the first of each id
// appended to out (count in *count)
void collect_unique_records(const u8* data, u32 size, const u8** out, u32* count) {
    const u8* end = data + size;
    for (const u8* r = data; r < end;) {
        const u8* rec = r;
        const u32 id = *reinterpret_cast<const be<u32>*>(rec);
        r = rec + 8 + u32(*reinterpret_cast<const be<u32>*>(rec + 4));
        const u32 n = *count;
        bool seen = false;
        for (u32 i = 0; i < n && !seen; ++i) seen = u32(*reinterpret_cast<const be<u32>*>(out[i])) == id;
        if (seen) continue;
        *count = n + 1;
        out[n] = rec;
    }
}

// @gow1 00226cc0 @gow2 00178b98  patches a fragment program's constants from parameters sorted by hash. The program's
// patch table (at +0x18, size +0x1c) holds {u32 hash (unaligned), u16 value offset, u16 count, count u16
// ucode offsets}; a matching parameter's four words at +8 + value offset are written, half-swapped, to
// each offset. Quirk: when the parameters run out mid-record, the next record is read from that
// record's offset list.
void fragment_patch_constants(const be<u32>* const* first, const be<u32>* const* last, const u8* program,
                              u8* ucode) {
    const u8* r = program + u32(*reinterpret_cast<const be<u32>*>(program + 0x18));
    const u8* end = r + u32(*reinterpret_cast<const be<u32>*>(program + 0x1c));
    auto half_swap = [](u32 v) { return (v << 16) | (v >> 16); };
    while (r < end) {
        const u32 hash = u32(r[0]) << 24 | u32(r[1]) << 16 | u32(r[2]) << 8 | u32(r[3]);
        const u16 value_off = *reinterpret_cast<const be<u16>*>(r + 4);
        const u16 count = *reinterpret_cast<const be<u16>*>(r + 6);
        r += 8;
        const be<u32>* param = nullptr;
        bool past = false;
        while (first < last) {
            const u32 h = u32(**first);
            if (h == hash) {
                param = *first;
                break;
            }
            if (hash <= h) {
                past = true;
                break;
            }
            ++first;
        }
        if (past) {
            r += u32(count) * 2;
            continue;
        }
        if (!param) continue;
        const auto* v = reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(param) + value_off + 8);
        const u32 w0 = half_swap(v[0]), w1 = half_swap(v[1]), w2 = half_swap(v[2]), w3 = half_swap(v[3]);
        for (u32 i = 0; i < count; ++i) {
            auto* dst = reinterpret_cast<be<u32>*>(ucode + u32(*reinterpret_cast<const be<u16>*>(r)));
            r += 2;
            dst[0] = w0;
            dst[1] = w1;
            dst[3] = w3;
            dst[2] = w2;
        }
    }
}

}  // namespace gowc::render
