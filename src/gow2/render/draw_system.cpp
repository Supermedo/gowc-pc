// SuperMedo God of War Collection PC - decompiled GOW2: class 2, the draw system's constructor (GOW1
// render/draw_system.cpp draw_system_construct 0x19c568). GOW2 drops GOW1's third clear command and puts five
// screen effects in the rings instead (Bloom, FSWarp, the spare-target command, CameraFilter, Fog), each named in the
// current frame ("RFX_<name>") with a script type ("SCR_<name>"); the four kinds' effects are also kept in
// 0x7f0e78. The pass lists are made inline with GOW2's tables, the per-frame counters are 0x34 bytes.
#include <cmath>
#include <cstdio>
#include <initializer_list>

#include "gowc/arena.h"

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/system_class.h"
#include "gow1/mem/heap.h"
#include "gow1/render/microcode.h"
#include "gow1/render/render_cmd.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/engine/stopwatch.h"
#include "gow1/render/debug_text.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gow1/render/mesh.h"
#include "sdk/gcm_inline.h"
#include "sdk/ps3std/vector.h"
#include "gow1/render/vif_packet.h"
#include "engine/render/frame_tables.h"
#include "gow2/engine/script_types.h"
#include "gow2/render/effects.h"

using gowc::engine::C4Obj;

namespace gowc::engine { void flash_slot_draw2(u8* entry, s32 list); }   // 0x2496b4 (flash_draw2.cpp)

extern "C" {
extern gowc::be<gowc::u32> g_007f4394;      // the microcode table (made once; GOW1 0x6a24bc)
extern gowc::be<gowc::u32> g_007f4384;      // a 0x30-byte object with an empty constructor (GOW1 0x6a24c0)
extern gowc::be<gowc::u32> g_007f4380;      // the main view (GOW1 0x6a24ac)
extern gowc::be<gowc::u32> g_007f4398, g_007f439c;   // the two clear commands (GOW1 0x6a24c4 / 0x6a24c8)
extern gowc::be<gowc::u32> g_007f43a0;      // Bloom
extern gowc::be<gowc::u32> g_007f43a4;      // FSWarp
extern gowc::be<gowc::u32> g_007f43a8;      // the 0x24-byte effect
extern gowc::be<gowc::u32> g_007f43ac;      // CameraFilter
extern gowc::be<gowc::u32> g_007f43b0;      // Fog
extern gowc::be<gowc::u32> g_007f43b4;      // the fade command (GOW1 0x6a24d0)
extern gowc::be<gowc::u32> g_007f436c;      // (GOW1 0x6a2498)
extern gowc::be<gowc::u32> g_007f4370, g_007f4374;   // the two pass lists (GOW1 0x6a249c / 0x6a24a0)
extern gowc::be<gowc::u32> g_007f4378;      // 0x348 bytes of per-frame tables (GOW1 0x6a24a4)
extern gowc::be<gowc::u32> g_007f437c;      // 0x34 bytes of per-frame counters (GOW1 0x6a24a8, 0x7c)
extern gowc::be<gowc::f32> g_007f43b8[3];   // [0] also takes the frame's draw cost estimate (GOW1 0x6a24d4)
extern gowc::be<gowc::u32> g_007f0e78[5];   // the effect of each kind: 0 CameraFilter, 1 Fog, 2 FSWarp, 3 Bloom, 4 CameraSway
extern gowc::be<gowc::u32> g_00823d40;      // 1 while the draw system's frame runs (GOW1 0x6a24d8 g_draw_in_frame)
// the frame draw's passes (not decompiled yet)
extern gowc::be<gowc::f32> g_0056b8a8;   // the resolve's light level / 128 (GOW1 0x52b220)
extern gowc::u8 g_007f2e3c[];            // the viewport list head (GOW1 0x6a0fe4)
extern gowc::u8 g_006b9f0c[0x10];        // the fade colour and alpha (GOW1 0x563a08)
extern gowc::be<gowc::u32> g_0083b3d0;   // set: the frame finds its runs by searching (GOW1 0x811e00)
// the shaders' pass flags (GOW1 0x7d92e0 / 0x7d9468, shader.cpp; work/gow2/gmap_manual.tsv aliases those names here)
extern gowc::u8 g_006b84d8[];            // set: the shaders skip the alpha test
extern gowc::u8 g_006b8660[];            // a GOWShader option of the pass
// the effects' script callbacks (SCR_<name> +0, +4, +0xc, +0x18)
}

namespace gowc::sound { void stopwatch_construct_alt(gowc::engine::Stopwatch* w); }   // 0x195968

namespace gowc::boot {
u32 loading_frames_off2();   // 0xb34b8 (src/gow2/boot/legal_screens.cpp)
void legal_screens_frame();  // 0xb3910 (src/gow2/boot/legal_screens.cpp)
}
namespace gowc::render {
// the pass lists' flushes, slot 0x10 (pass_flush2.cpp)
void pass_list_a_flush2(void* list, u32 group, u32 kind, u32 slot, u32 variant);   // 0x2bec18
void pass_list_b_flush2(void* list, u32 group, u32 kind, u32 slot, u32 variant);   // 0x297030
s32 sky_bands2(View* view, const be<f32>* color, be<f32>* band_color, const be<f32>* key, be<f32>* band_at);   // 0x23922c (bloom2.cpp)
void vertex_format_init(VertexFormat* f, u32 base_vertex);   // 0x216c04 (mesh.cpp)
extern u8 g_renderer_state[];       // 0x6ba098 (renderer_state.cpp)
void recreate_screen_targets();     // 0x240504 (screen_targets.cpp)
void gs_packet_build2(u8* tables, u32 group, u32 kind, u32 slot);   // 0x2df010 (gs_build2.cpp)
void fade_frame2();                 // 0x267e2c (screen_fade2.cpp)
}

namespace gowc::engine {
u32 view_packet_new2(render::View* v);   // 0x29c5f4 (src/gow2/engine/view_packet2.cpp)
}

namespace gowc::render {

// the effects' script setups (src/gow2/render/effects.cpp)
void bloom_script_setup2(void* o);          // 0x4262d8
void fswarp_script_setup2(void* o);         // 0x425904
void camera_filter_script_setup2(void* o);  // 0x42612c
void fog_script_setup2(void* o);            // 0x425e64

namespace {

using engine::C4Fn;
C4Fn* script_setup(void (*f)(void*)) { return reinterpret_cast<C4Fn*>(f); }
using engine::ObjClass;
using engine::ObjClassVt;
using engine::ObjDef;
using engine::ObjHdr;

// @gow2 00425e28  (GOW1 draw_system_destroy_self, the same code; draw_system_alloc 0x2916ac is vslots_c6.cpp's "return 0")
void draw_system_destroy_self2(ObjClass* c) { mem::free_checked(c); }
ObjHdr* draw_system_alloc2(ObjClass*, const ObjDef*) { return nullptr; }

void draw_system_update_all2(ObjClass* c);   // the frame (below)

ObjClassVt make_draw_system_vt2() {
    using namespace engine;
    ObjClassVt vt = {system_dtor, draw_system_destroy_self2, system_register, draw_system_update_all2, system_shutdown,
                     system_create, system_activate, obj_class_update, system_deactivate, system_destroy,
                     system_slot_28, system_slot_2c, system_pause_all, system_resume_all, obj_class_slot_38,
                     obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48,
                     draw_system_alloc2, system_slot_50, system_free, system_construct, system_can_free,
                     system_can_deactivate, system_can_activate, system_find_existing};
    return vt;
}
const ObjClassVt g_draw_system_vt2 = make_draw_system_vt2();   // (GOW2 0x516b30)

// a pass list (GOW1 PassList, draw_system.cpp): its table, 2 x 8 used words, 2 x 2 buffers of 0x400 words
struct PassList2 {
    be<u32> vt;              // 0x00
    be<u32> used[2][8];      // 0x04
    struct { be<u32> capacity, words; } bufs[2][2];   // 0x44
};
GOWC_SIZE(PassList2, 0x64);
struct PassListVt2 {
    bfn<void(void*)> slot[5];
};
// (GOW2 0x2be7f0 / 0x296f24: GOW1 pass_list_nop, empty)
void pass_list_nop2(void*) {}
// @gow2 002be7fc @gow2 00296f30  (GOW1 pass_list_reset) both groups' words cleared
void pass_list_reset2(void* q) {
    auto* p = static_cast<PassList2*>(q);
    for (auto& half : p->used)
        for (auto& w : half) w = 0u;
}
// @gow2 002be7f4 @gow2 00296f28  (GOW1 pass_list_note 0x1a1294 / 0x19f608, the same code; in a GOW1 file gow2 does not
// build) slot 0x04 of both lists: nothing (the PS3 code only spills r6)
void pass_list_note2(void*) {}
// @gow2 002beb54 @gow2 00296f6c  (GOW1 pass_list_clear 0x1a15f4 / 0x19f64c, the same code) slot 0x08 of both lists:
// buffer [group][half] zeroed word by word, its capacity read again after each word
void pass_list_clear2(PassList2* p, u32 group, u32 half) {
    auto& b = p->bufs[group][half != 0 ? 1 : 0];
    if (u32(b.capacity) == 0) return;
    u32 i = 0;
    do {
        ptr<be<u32>>(u32(b.words))[i] = 0u;
        ++i;
    } while (i < u32(b.capacity));
}
const auto kPassListClear2 = reinterpret_cast<void (*)(void*)>(pass_list_clear2);
const PassListVt2 k_pass_list_a_vt2 = {{pass_list_nop2, pass_list_note2, kPassListClear2, pass_list_reset2, reinterpret_cast<void (*)(void*)>(pass_list_a_flush2)}};   // (0x517780)
const PassListVt2 k_pass_list_b_vt2 = {{pass_list_nop2, pass_list_note2, kPassListClear2, pass_list_reset2, reinterpret_cast<void (*)(void*)>(pass_list_b_flush2)}};   // (0x516d10)

// the slot lists (0x34 bytes at g_007f437c; GOW1 0x7c): 2 groups x 2 lists {head, tail} at (group * 2 + list) * 8,
// a word per list at 0x20 + (group * 2 + list) * 4 (set: it has objects), and 0x30
u8* slot_lists2() { return ptr<u8>(u32(g_007f437c)); }
be<u32>& slot_list_used2(u32 group, u32 list) {
    return *reinterpret_cast<be<u32>*>(slot_lists2() + s32((group * 2 + list) << 2) + 0x20);
}

// @gow2 002be72c  (GOW1 slot_list_clear 0x1df758) one list emptied
void slot_list_clear2(u8* lists, s32 group, s32 list) {
    auto* head = reinterpret_cast<be<u32>*>(lists + s32((group * 2 + list) << 3));
    head[0] = 0u;
    head[1] = 0u;
}

// @gow2 002be750  (GOW1 slot_lists_reset_tail 0x1df780) the four used words and 0x30 zeroed
void slot_lists_reset2(u8* lists) {
    auto* w = reinterpret_cast<be<u32>*>(lists);
    w[0x30 / 4] = 0u;
    w[0x20 / 4] = 0u;
    w[0x24 / 4] = 0u;
    w[0x28 / 4] = 0u;
    w[0x2c / 4] = 0u;
}

// @gow2 002be784  (GOW1 slot_list_each 0x1df7c0) each object of a list drawn (an object's +0 links the next)
void slot_list_each2(u8* lists, s32 group, s32 list) {
    for (u32 n = *reinterpret_cast<be<u32>*>(lists + s32((group * 2 + list) << 3)); n != 0;
         n = *ptr<be<u32>>(n))
        engine::flash_slot_draw2(ptr<u8>(n), list);
}

PassList2* pass_list_a2() { return ptr<PassList2>(u32(g_007f4370)); }
PassList2* pass_list_b2() { return ptr<PassList2>(u32(g_007f4374)); }
u8* frame_tables2() { return ptr<u8>(u32(g_007f4378)); }
u32 table_count2(u32 group, u32 kind, u32 slot) {
    return *reinterpret_cast<be<u32>*>(frame_tables2() + s32(kind * 0x1c + group * 0x8c) + slot * 4);
}
const PassListVt2* pass_vt2(PassList2* p) { return ptr<PassListVt2>(u32(p->vt)); }
// a pass list flushed: vt slot 2 (group, half)
void pass_flush2(PassList2* p, u32 group, u32 half) {
    reinterpret_cast<void (*)(PassList2*, u32, u32)>(pass_vt2(p)->slot[2].get())(p, group, half);
}

// @gow2 00291d78  (GOW1 draw_build_kind 0x19b2d0) one kind of a group's frame tables: slots 0..4 get their GS
// packets, then 5 and 6; for kind 4 the group's first slot list is drawn before them and its second after slot 4
// (GOW1: only one list, before). The mask is not used.
void draw_build_kind2(ObjClass*, u32 group, u32 kind, u32 /*mask*/) {
    if (kind == 4 && u32(slot_list_used2(group, 0)) != 0) slot_list_each2(slot_lists2(), s32(group), 0);
    for (u32 slot = 0; slot < 5; ++slot)
        if (table_count2(group, kind, slot) != 0) gs_packet_build2(frame_tables2(), group, kind, slot);
    if (kind == 4 && u32(slot_list_used2(group, 1)) != 0) slot_list_each2(slot_lists2(), s32(group), 1);
    for (u32 slot = 5; slot < 7; ++slot)
        if (table_count2(group, kind, slot) != 0) gs_packet_build2(frame_tables2(), group, kind, slot);
}

// @gow2 00291964  (GOW1 draw_flush_group 0x19aeb8) a group's pass lists flushed (vt slot 2: half 0 when its word
// is set, half 1 when any of the next four are), then its frame tables and its two slot lists emptied
void draw_flush_group2(ObjClass*, u32 group) {
    for (PassList2* p : {pass_list_a2(), pass_list_b2()}) {
        if (u32(p->used[group][0]) != 0) pass_flush2(p, group, 0u);
        if (u32(p->used[group][1]) != 0 || u32(p->used[group][2]) != 0 || u32(p->used[group][4]) != 0 ||
            u32(p->used[group][3]) != 0)
            pass_flush2(p, group, 1u);
    }
    for (u32 kind = 0; kind < 5; ++kind)
        for (u32 slot = 0; slot < 7; ++slot)
            if (table_count2(group, kind, slot) != 0) frame_table_clear(frame_tables2(), s32(group), s32(kind), s32(slot));
    for (u32 list = 0; list < 2; ++list)
        if (u32(slot_list_used2(group, list)) != 0) slot_list_clear2(slot_lists2(), s32(group), s32(list));
}

// ---- the frame's draw (0x248240)
namespace {

// the runs of the sorted frame list (GOW1 draw_system.cpp FrameRuns): per group, kind (0..4) and slot (0..7) the
// entries [a0, a1) without key bit 59 and [b0, b1) with it
struct EntryRun2 {
    s32 a0, a1, b0, b1;
};
constexpr u32 kRunsPerGroup2 = 5 * 8;
struct FrameRuns2 {
    EntryRun2 run[2 * kRunsPerGroup2 + 32];
    EntryRun2& at(u32 group, u32 kind, u32 slot) { return run[group * kRunsPerGroup2 + kind * 8 + slot]; }
};
constexpr u64 kKeyRunMask2 = 0xff80000000000000ull;   // group, kind, bit 59, slot
u32 key_group2(u64 key) { return u32(key >> 63); }
u32 key_kind2(u64 key) { return u32(key >> 60) & 7; }
u32 key_slot2(u64 key) { return u32(key >> 55) & 0xf; }
bool key_second2(u64 key) { return (key >> 59) & 1; }
bool key_is2(u64 key, u32 group, u32 kind, u32 slot) {
    return key_group2(key) == group && key_kind2(key) == kind && key_slot2(key) == slot;
}

// the frame's sorted list (GOW1 R+0xb4940; GOW2 0x76e9e0), its "made" byte before it, the frame's GS packets (the
// opaque mesh list R+0xf4950, 0x7ae9e8) and their handles (R+0x134958, 0x7ee9f0)
DrawList& frame_draw_list2() { return *reinterpret_cast<DrawList*>(g_renderer_state + 0xb4948); }
DrawList& gs_draw_list2() { return *reinterpret_cast<DrawList*>(g_renderer_state + 0xf4950); }
ps3std::vector<be<u32>>& gs_packet_handles2() {
    return *reinterpret_cast<ps3std::vector<be<u32>>*>(g_renderer_state + 0x134958);
}

// one group's runs by walking the sorted list once (GOW1 runs_scan)
void runs_scan2(FrameRuns2& r, u32 group, const DrawList& list) {
    for (u32 k = 0; k < 5; ++k)
        for (u32 s = 0; s < 8; ++s) r.at(group, k, s) = {-1, -1, -1, -1};
    s32 i = 0;
    while (i < s32(u32(list.count))) {
        const u64 key = list.entries[i].key;
        if (key_group2(key) != group) {
            ++i;
            continue;
        }
        s32 end = i + 1;
        while (end < s32(u32(list.count)) && (u64(list.entries[end].key) & kKeyRunMask2) == (key & kKeyRunMask2))
            ++end;
        EntryRun2& e = r.at(group, key_kind2(key), key_slot2(key));
        if (!key_second2(key)) {
            e.a0 = i;
            e.a1 = end;
        } else {
            e.b0 = i;
            e.b1 = end;
        }
        i = end;
    }
}

// the first entry of (group, kind, slot) with bit 59 equal to `second`, and the end of its run (GOW1 run_search)
void run_search2(const DrawList& list, u32 group, u32 kind, u32 slot, bool second, s32& first, s32& end) {
    const s32 n = s32(u32(list.count));
    first = n;
    end = n;
    s32 i = 0;
    for (; i < n; ++i) {
        const u64 key = list.entries[i].key;
        if (key_is2(key, group, kind, slot) && key_second2(key) == second) break;
    }
    if (i >= n) return;
    first = i;
    for (; i < n; ++i) {
        const u64 key = list.entries[i].key;
        if (!key_is2(key, group, kind, slot) || key_second2(key) != second) {
            end = i;
            return;
        }
    }
}
void runs_search2(FrameRuns2& r, u32 group, const DrawList& list) {
    for (u32 k = 0; k < 5; ++k)
        for (u32 s = 0; s < 8; ++s) {
            EntryRun2& e = r.at(group, k, s);
            run_search2(list, group, k, s, false, e.a0, e.a1);
            run_search2(list, group, k, s, true, e.b0, e.b1);
        }
}

void draw_range2(s32 first, s32 end) {
    if (first != end) draw_entries(g_draw_context.get(), frame_draw_list2().entries, first, end, 0, nullptr);
}
void draw_a2(const EntryRun2& e) { draw_range2(e.a0, e.a1); }
void draw_b2(const EntryRun2& e) { draw_range2(e.b0, e.b1); }
// every slot's first runs, then every slot's second runs (GOW1 draw_kind)
void draw_kind2(FrameRuns2& r, u32 group, u32 kind) {
    for (u32 s = 0; s < 8; ++s) draw_a2(r.at(group, kind, s));
    for (u32 s = 0; s < 8; ++s) draw_b2(r.at(group, kind, s));
}
// slot by slot, its first runs and then its second ones (GOW2's other walk)
void draw_kind_slots2(FrameRuns2& r, u32 group, u32 kind) {
    for (u32 s = 0; s < 8; ++s) {
        draw_a2(r.at(group, kind, s));
        draw_b2(r.at(group, kind, s));
    }
}

RenderTargets targets2(Texture* c0, Texture* c1, Texture* depth, u32 viewport_mode) {
    RenderTargets t;
    t.color[0] = c0;
    t.color[1] = c1;
    t.color[2] = nullptr;
    t.color[3] = nullptr;
    t.depth = depth;
    t.zmin = 0.0f;
    t.zmax = 1.0f;
    t.viewport_mode = viewport_mode;
    t.scissor_inset = 0;
    return t;
}
Texture* rs_texture2(u32 off) { return reinterpret_cast<bep<Texture>*>(g_renderer_state + off)->get(); }
RenderCmd* cmd2(const be<u32>& g) { return ptr<RenderCmd>(u32(g)); }
void cmd_apply2(const be<u32>& g, View* v) {
    RenderCmd* c = cmd2(g);
    c->vt->apply(c, v);
}

// the frame's stencil commands (each left out when the command buffer cannot make room)
bool gcm_room2(u32 words) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (ctx->end.get() < ctx->current.get() + words) return ctx->callback(ctx, words) == 0;
    return true;
}
void stencil_test2(u32 enable) {
    if (gcm_room2(2)) gcm::method1_unsafe(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_STENCIL_TEST_ENABLE, enable);
}
void method3_room2(u32 method, u32 a, u32 b, u32 c) {
    if (!gcm_room2(4)) return;
    be<u32>* p = gcm::cur(gCellGcmCurrentContext.get());
    p[0] = CELL_GCM_METHOD(method, 3);
    p[1] = a;
    p[2] = b;
    p[3] = c;
    gcm::advance(gCellGcmCurrentContext.get(), p + 4);
}
void stencil_func2(u32 func, u32 ref, u32 mask) { method3_room2(CELL_GCM_NV4097_SET_STENCIL_FUNC, func, ref, mask); }
void stencil_op2(u32 op) { method3_room2(CELL_GCM_NV4097_SET_STENCIL_OP_FAIL, op, op, op); }

void method1_room2(u32 method, u32 value) {
    if (gcm_room2(2)) gcm::method1_unsafe(gCellGcmCurrentContext.get(), method, value);
}
// the blend writes made unconditionally after one room check of 5 words (as the PS3 does)
void blend_on_room2(u32 sfactor, u32 dfactor) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (ctx->end.get() < ctx->current.get() + 5) ctx->callback(ctx, 5);
    be<u32>* p = gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_BLEND_ENABLE, 1);
    p[1] = 1;
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_BLEND_FUNC_SFACTOR, 2);
    p[3] = sfactor;
    p[4] = dfactor;
    gcm::advance(ctx, p + 5);
}

// @gow2 0024786c  GOW1 volume_pass 0x153650 (the same passes; the lists at R+0x348b8 / R+0x748c0 and the outer one's
// shader at R+0xb48c8, GOW1 8 bytes lower; the fill's switch at R+0x345d8, GOW1 R+0x345f0): two lists of closed
// volumes counted into the stencil two-sided (back faces increment, front faces decrement), then the fill shader
// R+0x30610 over the screen where the count is above 0x80. Nothing when both lists are empty; both emptied after.
void volume_pass2() {
    auto* outer = reinterpret_cast<DrawList*>(g_renderer_state + 0x348b8);
    auto* inner = reinterpret_cast<DrawList*>(g_renderer_state + 0x748c0);
    if (u32(inner->count) == 0 && u32(outer->count) == 0) return;
    method1_room2(CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, 1);
    method1_room2(CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
    method1_room2(CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
    method1_room2(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);   // add
    blend_on_room2(0x10001, 0x10001);                                 // one, one
    stencil_test2(1);
    stencil_func2(0x207, 1, 0xff);                                    // always
    method3_room2(CELL_GCM_NV4097_SET_STENCIL_OP_FAIL, 0x1e00, 0x8508, 0x1e00);   // keep, decrement wrap on depth fail
    method1_room2(CELL_GCM_NV4097_SET_TWO_SIDED_STENCIL_TEST_ENABLE, 1);
    method3_room2(CELL_GCM_NV4097_SET_BACK_STENCIL_FUNC, 0x207, 1, 0xff);
    method3_room2(CELL_GCM_NV4097_SET_BACK_STENCIL_OP_FAIL, 0x1e00, 0x8507, 0x1e00);   // increment wrap
    SceneView v;
    view_construct(&v);
    draw_context_draw_list(g_draw_context.get(), &v, outer, 0, reinterpret_cast<Shader*>(g_renderer_state + 0xb48c8));
    draw_context_draw_list(g_draw_context.get(), &v, inner, 0, reinterpret_cast<Shader*>(g_renderer_state + 0x306b8));
    method1_room2(CELL_GCM_NV4097_SET_TWO_SIDED_STENCIL_TEST_ENABLE, 0);
    stencil_func2(0x204, 0x80, 0xff);                                 // greater
    method3_room2(CELL_GCM_NV4097_SET_STENCIL_OP_FAIL, 0x1e00, 0x1e00, 0);   // keep, keep, zero
    method1_room2(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x800b800b);  // reverse subtract
    blend_on_room2(0x3050305, 0x10001);                               // one minus destination alpha, one
    *reinterpret_cast<be<u32>*>(g_renderer_state + 0x345d8) = 1;
    draw_with_shader(g_draw_context.get(), reinterpret_cast<Shader*>(g_renderer_state + 0x30610));
    stencil_test2(0);
    inner->count = 0;
    outer->count = 0;
    view_destruct(&v);
}

}  // namespace

// @gow2 00291780  (GOW1 draw_ring_apply, the same code; GOW1's is file-local): the active commands of ring [group][slot]
// that share a bit with `mask`, applied for `view`
void ring_apply2(ObjClass* sys, View* view, u32 mask, u32 group, u32 slot) {
    auto* ring = reinterpret_cast<engine::ObjLink*>(reinterpret_cast<u8*>(sys) + 0x2c) + (group * 8 + slot);
    for (engine::ObjLink* l = ring->next.get(); l != ring; l = l->next.get()) {
        auto* c = l ? reinterpret_cast<RenderCmd*>(reinterpret_cast<u8*>(l) - 4) : nullptr;
        if ((mask & u32(c->mask)) == 0) continue;
        if ((u32(c->flags) & 1) == 0) continue;
        c->vt->apply(c, view);
    }
}

// @gow2 00291fec  (GOW1 draw_rings_for_views 0x19b644) ring [group][slot] for every viewport with a camera (with the
// option bit 0x10 of 0x82268c; GOW1: while the video has viewports), then for the main view, each with the mask cut to
// the view's bits
void rings_for_views2(ObjClass* sys, u32 group, u32 slot, u32 mask) {
    if (!(u32(g_video.mode) & 0x10)) return;   // (0x82268c: g_video.mode)
    struct ViewportLink2 {
        bep<ViewportLink2> next, prev;
        bep<View> view;
    };
    auto* head = reinterpret_cast<ViewportLink2*>(g_007f2e3c);
    for (ViewportLink2* l = head->next.get(); l != head; l = l->next.get()) {
        View* v = l->view.get();
        if (u32(v->_3a8) == 0) continue;
        auto* cams = reinterpret_cast<ViewLink*>(&v->cameras);
        ViewLink* first = v->cameras.next.get();
        if (first == cams || !first->camera) continue;
        const u32 m = mask & u32(v->_3b0);
        if (m != 0) ring_apply2(sys, v, m, group, slot);
    }
    View* main = ptr<View>(u32(g_007f4380));
    if (u32(main->_3a8) == 0) return;
    const u32 m = mask & u32(main->_3b0);
    if (m == 0) return;
    ring_apply2(sys, main, m, group, slot);
}

}  // namespace

// a vertex of the resolve strip (0x24 bytes; GOW1 draw_system.cpp's)
struct ResolveVertex2 {
    be<f32> pos[3];     // 0x00 clip x, y, z
    be<f32> color[4];   // 0x0c
    be<f32> uv[2];      // 0x1c
};
static_assert(sizeof(ResolveVertex2) == 0x24);

static void resolve_vertex2(ResolveVertex2* v, f32 x, f32 y, f32 z, const be<f32>* color, f32 u, f32 t) {
    v->pos[0] = x;
    v->pos[1] = y;
    v->pos[2] = z;
    for (u32 i = 0; i < 4; ++i) v->color[i] = f32(color[i]);
    v->uv[0] = u;
    v->uv[1] = t;
}

// @gow2 0024055c  GOW1 resolve_strip 0x14ddbc (the same strip; GOW2 passes the renderer state in r5, unused): the
// corner texture coordinates u[0..3] / v[0..3] and one colour, at depth z; 'split' cuts the screen into horizontal
// bands (sky_bands2 0x23922c) with two vertices each
void resolve_strip2(Shader* shader, u32 split, const be<f32>* u, const be<f32>* v, const be<f32>* split_arg,
                    const be<f32>* color, f32 z) {
    VertexBuffer vb;
    skin_init(&vb.block);
    VertexFormat format;
    vertex_format_init(&format, 0);
    s32 vertices;
    if (split == 0) {
        vertices = 4;
        auto* p = reinterpret_cast<ResolveVertex2*>(vertex_buffer_alloc(&vb, 0x24, 4));
        resolve_vertex2(&p[0], -1.0f, 1.0f, z, color, u[0], v[0]);
        resolve_vertex2(&p[1], 1.0f, 1.0f, z, color, u[2], v[2]);
        resolve_vertex2(&p[2], -1.0f, -1.0f, z, color, u[1], v[1]);
        resolve_vertex2(&p[3], 1.0f, -1.0f, z, color, u[3], v[3]);
    } else {
        const f32 u0 = u[0], u2 = u[2], v0 = v[0], v2 = v[2];
        const f32 du_left = f32(u[1]) - u0, du_right = f32(u[3]) - u2;
        const f32 dv_left = f32(v[1]) - v0, dv_right = f32(v[3]) - v2;
        be<f32> band_at[5];
        be<f32> band_color[20];
        const s32 bands = sky_bands2(static_cast<View*>(engine::find_named("The_Viewport")), color, band_color, split_arg, band_at);
        vertices = s32((u32(bands) & 0x7fffffff) << 1);
        auto* p = reinterpret_cast<ResolveVertex2*>(vertex_buffer_alloc(&vb, 0x24, vertices));
        for (s32 i = 0; i < bands; ++i, p += 2) {
            const f32 t = band_at[i];
            const f32 y = -((t + t) - 1.0f);
            const be<f32>* c = &band_color[i * 4];
            resolve_vertex2(&p[0], -1.0f, y, z, c, std::fma(du_left, t, u0), std::fma(dv_left, t, v0));
            resolve_vertex2(&p[1], 1.0f, y, z, c, std::fma(du_right, t, u2), std::fma(dv_right, t, v2));
        }
    }
    vertex_format_set_stream(&format, 0, 0, 0x24, 1, &vb);      // position: float3
    vertex_format_set_stream(&format, 2, 0xc, 0x24, 2, &vb);    // colour: float4
    vertex_format_set_stream(&format, 5, 0x1c, 0x24, 0, &vb);   // texcoord: float2
    shader->vt->slot_1c(shader, 0);
    shader->vt->slot_14(shader);
    u8 map[0x0c];   // streams: attribute 0 <- 0, 3 <- 2, 8 <- 5; attributes 0, 3 and 8 read
    *reinterpret_cast<be<u64>*>(map) = 0x500002000ull;
    *reinterpret_cast<be<u16>*>(map + 8) = 0x109;
    gfx_bind_vertex_streams(g_gfx.get(), map, &format, 0x500002000ull, 0);
    gfx_forget_vertex_streams(g_gfx.get());
    gfx_draw_bound_arrays(g_gfx.get(), 1, 0, u32(vertices));
    shader->vt->slot_18(shader);
    vertex_buffer_release(&vb);
}

// @gow2 00243220  GOW1 draw_quad 0x1508a4 (the same code; the shader's bind slot is 4 bytes later in GOW2's vtable): a
// quad (a strip of four vertices) with `shader`: corner positions pos[0..7] (x, y; depth 0), texture coordinates
// uv[0..7] and one colour for all four (the movie player's frame, src/gow2/platform/movie2.cpp)
void draw_quad2(Shader* shader, const be<f32>* pos, const be<f32>* uv, const be<f32>* color) {
    VertexBuffer vb;
    skin_init(&vb.block);
    VertexFormat format;
    vertex_format_init(&format, 0);
    auto* p = reinterpret_cast<ResolveVertex2*>(vertex_buffer_alloc(&vb, 0x24, 4));
    for (int i = 0; i < 4; ++i)
        resolve_vertex2(&p[i], pos[i * 2], pos[i * 2 + 1], 0.0f, color, uv[i * 2], uv[i * 2 + 1]);
    vertex_format_set_stream(&format, 0, 0, 0x24, 1, &vb);
    vertex_format_set_stream(&format, 2, 0xc, 0x24, 2, &vb);
    vertex_format_set_stream(&format, 5, 0x1c, 0x24, 0, &vb);
    shader->vt->slot_1c(shader, 0);
    shader->vt->slot_14(shader);
    u8 map[0x0c];   // as resolve_strip2's
    *reinterpret_cast<be<u64>*>(map) = 0x500002000ull;
    *reinterpret_cast<be<u16>*>(map + 8) = 0x109;
    gfx_bind_vertex_streams(g_gfx.get(), map, &format, 0x500002000ull, 0);
    gfx_forget_vertex_streams(g_gfx.get());
    gfx_draw_bound_arrays(g_gfx.get(), 1, 0, 4);
    shader->vt->slot_18(shader);
    vertex_buffer_release(&vb);
}


// @gow2 00244a50  GOW1 fog_layer_draw 0x151c84 (the same code; the scene surface is R+0x34644, GOW1 R+0x346c4, and
// the strip is resolve_strip2): the layer texture's surface (+0x70; else the default texture) as the fog shader's
// scene, the main colour target and depth bound, blending by mode (0: one, one minus source alpha; 1: added;
// 2: reverse subtracted; others leave it), then the strip with the fog shader (R+0x30370) with the set's three
// colours, their r, g, b doubled (split by the layered floats when `layered`)
void fog_layer_draw2(void* texture, u32 layered, s32 mode, const be<f32>* u, const be<f32>* v, const be<f32>* layers,
                     const void* light_set) {
    auto* surface = reinterpret_cast<bep<Texture>*>(g_renderer_state + 0x34644);
    if (!texture) *surface = gfx_default_texture(g_gfx.get());
    else *surface = *reinterpret_cast<bep<Texture>*>(static_cast<u8*>(texture) + 0x70);
    const RenderTargets main_target = targets2(rs_texture2(0x30768), nullptr, rs_texture2(0x3076c), 0);
    gfx_set_targets(g_gfx.get(), &main_target);
    if (mode == 1) {
        method1_room2(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);
        blend_on_room2(1, 1);
    } else if (mode == 2) {
        method1_room2(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x800b800b);
        blend_on_room2(1, 1);
    } else if (mode == 0) {
        method1_room2(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);
        blend_on_room2(1, 0x303);
    }
    be<f32> colors[12];   // sp+0x94: colour, vec_10, vec_20
    const auto* src = static_cast<const be<f32>*>(light_set);
    for (int i = 0; i < 12; ++i) colors[i] = f32(src[i]);
    for (int i = 0; i < 3; ++i) {
        be<f32>* c = &colors[i * 4];
        c[0] = f32(c[0]) + f32(c[0]);
        c[1] = f32(c[1]) + f32(c[1]);
        c[2] = f32(c[2]) + f32(c[2]);
    }
    resolve_strip2(reinterpret_cast<Shader*>(g_renderer_state + 0x30370), layered & 0xff, u, v, layers, colors, 0.0f);
}

namespace {

// @gow2 00240b5c  GOW1 resolve_pass 0x14e2d4: depth test on (less or equal), the resolve shader's inputs (the flag,
// colour and depth at R+0x30840 / 0x30844 / 0x30848, the quarter / half / three-quarter / whole texel sizes of the
// selected size from R+0x3084c; GOW1 all 8 bytes lower) and the strip. GOW2 takes the light from the Fog object
// (0x7f43b0; GOW1 the light target at 0x563a1c +0xf8) when its +0x190 is set: +0xbc the level (R+0x3086c set when
// not -1, 0x56b8a8 = level / 128), +0xc0 > 0 splits by +0x80, +0x50 the colour; else white.
void resolve_pass2(Texture* color, Texture* depth, u8 flag) {
    if (gcm_room2(2)) gcm::method1_unsafe(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, 1);
    if (gcm_room2(2)) gcm::method1_unsafe(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_DEPTH_FUNC, 0x203);
    u8* r = g_renderer_state;
    r[0x30840] = flag;
    *reinterpret_cast<bep<Texture>*>(r + 0x30844) = color;
    *reinterpret_cast<bep<Texture>*>(r + 0x30848) = depth;
    Gfx* g = g_gfx.get();
    const u32 sel = g->_034;
    const f32 w = f32(s32(u32((&g->layout.width)[sel])));
    const f32 h = f32(s32(u32((&g->layout.height)[sel])));
    be<f32> u[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    be<f32> v[4] = {0.0f, 1.0f, 0.0f, 1.0f};
    auto texel = [r](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(r + off); };
    texel(0x30858) = 1.0f / w;
    texel(0x3084c) = 0.25f / w;
    texel(0x30864) = 0.75f / h;
    texel(0x30868) = 1.0f / h;
    texel(0x30854) = 0.75f / w;
    texel(0x3085c) = 0.25f / h;
    texel(0x30860) = 0.5f / h;
    texel(0x30850) = 0.5f / w;
    auto* shader = reinterpret_cast<Shader*>(r + 0x30008);
    const u32 fog = g_007f43b0;
    if (u32(*ptr<be<u32>>(fog + 0x190)) != 0) {
        const s32 level = s32(u32(*ptr<be<u32>>(fog + 0xbc)));
        r[0x3086c] = level != -1 ? 1 : 0;
        g_0056b8a8 = f32(level) * 0.0078125f;
        const u32 split = s32(u32(*ptr<be<u32>>(fog + 0xc0))) > 0 ? 1 : 0;
        resolve_strip2(shader, split, u, v, split ? ptr<be<f32>>(fog + 0x80) : nullptr, ptr<be<f32>>(fog + 0x50), 0.0f);
        return;
    }
    be<f32> white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    resolve_strip2(shader, 0, u, v, nullptr, white, 0.0f);
}

// @gow2 00248240  (GOW1 frame_draw 0x154024) the frame's draw: the screen targets made again when asked; while the game
// does not draw its own frames, the legal screens' loading frame; else the frame's GS packets sorted into the frame
// list and split into runs by group / kind / slot, drawn pass by pass as GOW1's: group 1 kind 0 marks the stencil
// (when it has entries) and group 0 kind 2 draws outside the marks, then the scene kinds 1, 0 and 2 into the
// antialiased scene target, the resolve and post passes into the main colour target, the volume pass, the late slots
// of kind 2 (the draw rings of group 2 slot 5 after slot 5), kinds 3 and 4, the fade, then the debug lines and text
// onto the screen. GOW2's differences: its kinds 0, 3 and 4 are drawn slot by slot (both runs of a slot together);
// with the option bit 0x40 (0x82268c) the 0x24-byte effect (0x7f43a8) applies before the scene too and Bloom / FSWarp
// do not; the effects after kind 3 are Bloom, FSWarp, the 0x24-byte effect, then (on the main target) CameraFilter
// (GOW1: one command, while the video has viewports). The packets' handles go back to the draw context.
void frame_draw2(ObjClass* sys) {
    if (g_renderer_state[0x30761] != 0) {   // the screen targets are to be recreated
        g_renderer_state[0x30761] = 0;
        recreate_screen_targets();
    }
    if (boot::loading_frames_off2() == 0) {
        boot::legal_screens_frame();
        return;
    }
    mem::heap_push(mem::g_heaps.bp.get());
    {
        CellGcmContextData* ctx = gCellGcmCurrentContext.get();
        cellGcmReserveMethodSize(ctx, 4);
        gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_STENCIL_MASK, 0xff);
        gcm::method1_unsafe(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_BACK_STENCIL_MASK, 0xff);
    }
    auto* viewport = static_cast<View*>(engine::find_named("The_Viewport"));
    draw_context_begin_frame(g_draw_context.get());
    u8& list_made = g_renderer_state[0xb4940];
    if (list_made == 0) list_made = 1;

    // the frame's packets sorted into the frame list
    DrawList& list = frame_draw_list2();
    {
        DrawContext* dc = g_draw_context.get();
        list.count = 0;
        SceneView v;
        view_construct(&v);
        draw_view(dc, &v, gs_draw_list2().entries, s32(u32(gs_draw_list2().count)), &list);
        view_destruct(&v);
    }
    FrameRuns2 runs;
    for (u32 group = 0; group < 2; ++group) {
        if (u32(g_0083b3d0) == 0) runs_scan2(runs, group, list);
        else runs_search2(runs, group, list);
    }

    engine::Stopwatch sw;
    sound::stopwatch_construct_alt(&sw);
    // Keep the storage alive for frame_draw2 so GCC stack-slot reuse cannot overwrite dc->view before resolve_strip2
    SceneView frame_view;
    {
        DrawContext* dc = g_draw_context.get();
        view_construct(&frame_view);
        draw_context_set_view(dc, &frame_view);   // (left pointing at the destroyed view, as on the PS3)
        view_destruct(&frame_view);
    }
    const RenderTargets main_target = targets2(rs_texture2(0x30768), nullptr, rs_texture2(0x3076c), 0);
    const RenderTargets aa_scene = targets2(rs_texture2(0x30764), nullptr, rs_texture2(0x30770), 0);
    gfx_set_targets(g_gfx.get(), &aa_scene);

    auto* main_view = ptr<View>(u32(g_007f4380));
    bool any_mark = false;
    for (u32 s = 0; s < 8 && !any_mark; ++s) {
        const EntryRun2& e = runs.at(1, 0, s);
        any_mark = e.a0 != e.a1 || e.b0 != e.b1;
    }
    if (any_mark) gfx_clear(g_gfx.get(), 7, 0xff000000, 1.0f, 0, 0);
    else cmd_apply2(g_007f4398, main_view);
    const u32 options = g_video.mode;   // (0x82268c) bit 0x40: the 0x24-byte effect before the scene, no Bloom / FSWarp
    if (options & 0x40) cmd_apply2(g_007f43a8, main_view);
    if (any_mark) {
        stencil_test2(1);
        stencil_func2(0x207, 0xff, 0xff);   // always
        stencil_op2(0x1e01);                // replace
        g_006b84d8[0] = 1;
        draw_kind_slots2(runs, 1, 0);
        g_006b84d8[0] = 0;
        gfx_clear(g_gfx.get(), 3, 0xff000000, 1.0f, 0, 0);
        stencil_op2(0x1e00);                // keep
        g_006b8660[0] = 0;
        stencil_func2(0x205, 0, 0xff);      // not equal
        draw_kind_slots2(runs, 0, 2);
        stencil_func2(0x202, 0, 0xff);      // equal
    } else {
        g_006b8660[0] = 0;
    }
    draw_kind2(runs, 1, 1);
    if (any_mark) stencil_test2(0);
    if (RenderCmd* c = cmd2(g_007f439c); u32(c->flags) & 1) c->vt->apply(c, main_view);
    g_006b84d8[0] = 1;
    g_006b8660[0] = 1;
    draw_kind_slots2(runs, 1, 0);
    g_006b84d8[0] = 0;
    draw_a2(runs.at(1, 2, 0));
    draw_b2(runs.at(1, 2, 0));
    g_006b8660[0] = 0;
    for (u32 s = 1; s < 8; ++s) draw_a2(runs.at(1, 2, s));

    // the resolve: the main depth cleared (stencil 0x80), the post passes into the main colour target
    const RenderTargets depth_only = targets2(nullptr, nullptr, rs_texture2(0x3076c), 0);
    g_006b8660[0] = 1;
    gfx_set_targets(g_gfx.get(), &depth_only);
    gfx_clear(g_gfx.get(), 6, 0xff000000, 1.0f, 0, 0x80);
    const RenderTargets resolve = targets2(rs_texture2(0x30768), rs_texture2(0x30774), rs_texture2(0x3076c), 0);
    gfx_set_targets(g_gfx.get(), &resolve);
    resolve_pass2(rs_texture2(0x30764), rs_texture2(0x30770), 0);
    g_006b8660[0] = 0;
    gfx_set_targets(g_gfx.get(), &main_target);
    volume_pass2();
    for (u32 s = 1; s < 8; ++s) {
        draw_b2(runs.at(1, 2, s));
        if (s == 5) rings_for_views2(sys, 2, 5, 0x40000055);
    }
    draw_kind_slots2(runs, 1, 3);
    if (RenderCmd* c = cmd2(g_007f43a0); (u32(c->flags) & 1) && !(options & 0x40)) c->vt->apply(c, viewport);
    if (RenderCmd* c = cmd2(g_007f43a4); (u32(c->flags) & 1) && !(options & 0x40)) c->vt->apply(c, viewport);
    if (RenderCmd* c = cmd2(g_007f43a8); u32(c->flags) & 1) c->vt->apply(c, main_view);
    gfx_set_targets(g_gfx.get(), &main_target);
    if (RenderCmd* c = cmd2(g_007f43ac); u32(c->flags) & 1) c->vt->apply(c, viewport);
    draw_kind_slots2(runs, 1, 4);
    fade_frame2();
    if (RenderCmd* c = cmd2(g_007f43b4); u32(c->flags) & 1) c->vt->apply(c, nullptr);
    draw_context_end_view(g_draw_context.get(), &sw);

    const RenderTargets screen = targets2(nullptr, nullptr, nullptr, 1);
    gfx_set_targets(g_gfx.get(), &screen);
    debug_lines_flush();
    debug_text_flush();
    draw_context_end_frame(g_draw_context.get());

    // the frame's packet handles back to the draw context
    auto& h = gs_packet_handles2();
    if (h.first && u32(addr_of(h.last.get()) - addr_of(h.first.get())) + 3 > 6) {
        u32 i = 0;
        do {
            handles_free(g_draw_context.get(), h.first.get()[i]);
            ++i;
        } while (h.first && i < u32(s32(addr_of(h.last.get()) - addr_of(h.first.get())) >> 2));
    }
    mem::heap_pop();
    if (h.last.get() != h.first.get()) h.last = h.first.get();
    gs_draw_list2().count = 0;
    gfx_wait_particle_queue(g_gfx.get());
}

// @gow2 00292b9c  (GOW1 draw_system_update_all 0x19b818) the frame: with the frame arena as the packet target, the
// main view gets its packet (GOW2), both groups' GS packets are built (group 0 for the views' bits 0x800000aa,
// group 1 for 0x40000055) and their passes flushed, then the frame's draw, the per-frame tables reset and the
// frame's GS state packet
void draw_system_update_all2(ObjClass* c) {
    g_00823d40 = 1;
    g_007f436c = 0;
    vif::push_arena(g_video.arena.get());
    auto* main_view = ptr<View>(u32(g_007f4380));
    main_view->_3b4 = engine::view_packet_new2(main_view);
    pass_vt2(pass_list_b2())->slot[0](pass_list_b2());
    pass_vt2(pass_list_a2())->slot[0](pass_list_a2());
    // (0x2de100 and 0x2be728 on the frame tables / slot lists: empty)
    for (u32 kind = 1; kind <= 4; ++kind) draw_build_kind2(c, 0, kind, 0x800000aa);
    draw_flush_group2(c, 0);
    for (u32 kind = 1; kind <= 4; ++kind) draw_build_kind2(c, 1, kind, 0x40000055);
    draw_flush_group2(c, 1);
    frame_draw2(c);
    pass_vt2(pass_list_b2())->slot[3](pass_list_b2());
    pass_vt2(pass_list_a2())->slot[3](pass_list_a2());
    frame_tables_reset_counts(frame_tables2());
    slot_lists_reset2(slot_lists2());
    draw_gs_state_packet();
    vif::align16();
    vif::pop_arena();
    // (0x2973ec with 0: empty)
    g_00823d40 = 0;
}

// (inlined in GOW2; GOW1 pass_list_make 0x19b... in draw_system.cpp)
PassList2* pass_list_make2(const PassListVt2* vt) {
    auto* p = static_cast<PassList2*>(mem::alloc(sizeof(PassList2)));
    for (auto& half : p->used)
        for (auto& w : half) w = 0u;
    for (auto& row : p->bufs)
        for (auto& b : row) {
            b.capacity = 0x400;
            auto* words = static_cast<be<u32>*>(mem::alloc(0x1000));
            for (int i = 0; i < 0x400; ++i) words[i] = 0u;
            b.words = addr_of(words);
        }
    p->vt = addr_of(vt);
    return p;
}

// an effect becomes the one of its kind when there is none yet (0x278294 stores it)
void effect_claim(u8* fx, u32 kind, const char* name) {
    if (u32(g_007f0e78[kind]) == 0) {
        *reinterpret_cast<be<u32>*>(fx + 0x18) = addr_of(name);
        g_007f0e78[kind] = addr_of(fx);
    }
}

// "RFX_<name>" = the effect in the current frame, "SCR_<name>" = a script type with the effect's callbacks
void effect_register(u8* fx, u32 kind, const char* name, C4Fn* f0, C4Fn* first, C4Fn* run, C4Fn* release) {
    effect_claim(fx, kind, name);
    char buf[40];
    void* frame = engine::current_frame();
    std::snprintf(buf, sizeof buf, "RFX_%s", name);
    engine::frame_register(frame, buf, addr_of(fx));
    std::snprintf(buf, sizeof buf, "SCR_%s", name);
    engine::ScriptTypeDesc* d = engine::script_type_alloc();
    d->_00 = nullptr;
    d->first = first;
    d->_08 = 0;
    d->run = run;
    d->_10 = 0;
    d->_14 = 0;
    d->release = release;
    engine::frame_register(engine::current_frame(), buf, addr_of(d));
    d->_00 = f0;
}

u8* effect_new(u32 size, void (*ctor)(void*, u32)) {
    auto* fx = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    ctor(fx, 1);
    return fx;
}
RenderStateCmd* new_state_cmd2() {
    return static_cast<RenderStateCmd*>(mem::heap_alloc(mem::heap_current(), 0x30, 0x10));
}

}  // namespace

// @gow2 00242ef8  GOW1 screen_fill 0x1506bc: a full-screen fill in 'color' (r, g, b, a): the screen cleared to black first
// when the selected size set is not the full screen, then the quad over the selected size with the fill shader
// (R+0x30568, as GOW1; its colour at R+0x34648 and the draw context at R+0x34658, GOW1 0x34654 / 0x34664)
void screen_fill2(const be<f32>* color) {
    Gfx* g = g_gfx.get();
    const u32 sel = g->_034;
    if (u32(g->layout.width) != u32((&g->layout.width)[sel]) ||
        u32(g->layout.height) != u32((&g->layout.height)[sel])) {
        RenderTargets screen;
        for (auto& c : screen.color) c = nullptr;
        screen.depth = nullptr;
        screen.zmin = 0.0f;
        screen.zmax = 1.0f;
        screen.viewport_mode = 1;
        screen.scissor_inset = 0;
        gfx_set_targets(g, &screen);
        gfx_clear(g_gfx.get(), 1, 0, 1.0f, 0, 0);
    }
    RenderTargets sized;
    for (auto& c : sized.color) c = nullptr;
    sized.depth = nullptr;
    sized.zmin = 0.0f;
    sized.zmax = 1.0f;
    sized.viewport_mode = 2;
    sized.scissor_inset = 0;
    gfx_set_targets(g_gfx.get(), &sized);
    auto* fill = reinterpret_cast<be<f32>*>(g_renderer_state + 0x34648);
    fill[3] = f32(color[3]);
    fill[2] = f32(color[2]);
    fill[1] = f32(color[1]);
    fill[0] = f32(color[0]);
    draw_with_shader(reinterpret_cast<bep<DrawContext>*>(g_renderer_state + 0x34658)->get(),
                     reinterpret_cast<Shader*>(g_renderer_state + 0x30568));
}

// @gow2 00234f28  GOW1 render_state_cmd_apply 0x1423fc (same code): a clear of the targets, the colour unless keep_color,
// the depth unless keep_depth (a pending command first drops its pending bit). GOW1's name: the shared draw_cmds.cpp
// vtables point here.
void render_state_cmd_apply(RenderCmd* self, View*) {
    auto* c = static_cast<RenderStateCmd*>(self);
    if (c->vt->pending(c) != 0) c->flags = u32(c->flags) & ~2u;
    u32 what = u32(c->keep_color) == 0 ? 1 : 0;
    if (u32(c->keep_depth) == 0) what |= 2;
    gfx_clear(g_gfx.get(), what, 0, 1.0f, 0, 0);
}

// @gow2 00234fdc  GOW1 render_fade_cmd_apply 0x1424b0 (same code; the fill is screen_fill2): a pending command fills
// with the fade colour (0x6b9f0c) and resets it to (-1, -1, -1, -1); otherwise white with alpha 0
void render_fade_cmd_apply(RenderCmd* self, View*) {
    if (self->vt->pending(self) != 0) {
        auto* fade = reinterpret_cast<be<f32>*>(g_006b9f0c);
        screen_fill2(fade);
        self->flags = u32(self->flags) & ~2u;
        fade[3] = -1.0f;
        fade[0] = -1.0f;
        fade[1] = -1.0f;
        fade[2] = -1.0f;
        return;
    }
    be<f32> color[4];
    color[2] = 1.0f;
    *reinterpret_cast<be<u32>*>(&color[3]) = 0;
    color[0] = 1.0f;
    color[1] = 1.0f;
    screen_fill2(color);
}

// @gow2 00293c18 @gow2 00293080  (class 2 in 0x2b0dcc) GOW1 draw_system_construct 0x19c568; 0x293080 is the
// other constructor copy (the same code word for word but the register choice; reached by pointer)
void draw_system_construct2(void* obj, const ObjDef* def) {
    auto* s = static_cast<engine::System*>(obj);
    engine::system_construct_hdr(s, def);
    s->vt = &g_draw_system_vt2;
    auto* rings = reinterpret_cast<engine::ObjLink*>(static_cast<u8*>(obj) + 0x2c);
    for (int i = 0; i < 5 * 8; ++i) {
        rings[i].prev = &rings[i];
        rings[i].next = &rings[i];
    }
    if (u32(g_007f4394) == 0u) {
        auto* t = static_cast<MicrocodeTable*>(mem::alloc(sizeof(MicrocodeTable)));
        microcode_table_construct(t);
        g_007f4394 = addr_of(t);
    }
    void* o = mem::alloc(0x30);
    empty_construct(o);
    g_007f4384 = addr_of(o);
    auto* view = static_cast<View*>(mem::heap_alloc(mem::heap_current(), 0x3c0, 0x10));
    view_construct(view);
    g_007f4380 = addr_of(view);
    view->_3b0 = 0xc0000000u;   // (+0x3b4) the view's level bits

    RenderStateCmd* c = new_state_cmd2();
    render_state_cmd_construct(c, 0, 0, 1, 0, 0, 0);
    g_007f4398 = addr_of(c);
    c = new_state_cmd2();
    render_state_cmd_construct(c, 0x40000000, 0, 1, 0xffffffff, 0x44, 0);
    g_007f439c = addr_of(c);
    auto* ds = static_cast<DrawSystem*>(obj);
    draw_link(ds, 1, 7, 0x8000, c);

    u8* fx = effect_new(0xb0, bloom_construct);
    g_007f43a0 = addr_of(fx);
    draw_link(ds, 3, 7, 0x72ff, reinterpret_cast<RenderCmd*>(fx));
    effect_register(fx, 3, "Bloom", script_setup(bloom_script_setup2), bloom_script_run2, effect_script_activate2, effect_script_release2);
    effect_register(fx, 3, "LayeredBloom", script_setup(bloom_script_setup2), bloom_script_run2, effect_script_activate2, effect_script_release2);

    fx = effect_new(0x108, fswarp_construct);
    g_007f43a4 = addr_of(fx);
    draw_link(ds, 3, 7, 0x7300, reinterpret_cast<RenderCmd*>(fx));
    effect_register(fx, 2, "FSWarp", script_setup(fswarp_script_setup2), fswarp_script_run2, effect_script_activate2, effect_script_release2);

    fx = effect_new(0x24, spare_target_cmd_construct);
    g_007f43a8 = addr_of(fx);
    draw_link(ds, 3, 7, 0x7301, reinterpret_cast<RenderCmd*>(fx));

    fx = effect_new(0xa0, camera_filter_construct);
    g_007f43ac = addr_of(fx);
    draw_link(ds, 3, 7, 0x8000, reinterpret_cast<RenderCmd*>(fx));
    effect_register(fx, 0, "CameraFilter", script_setup(camera_filter_script_setup2), camera_filter_script_run2, effect_script_activate2, effect_script_release2);

    fx = effect_new(0x1a0, fog_construct);
    g_007f43b0 = addr_of(fx);
    effect_register(fx, 1, "Fog", script_setup(fog_script_setup2), fog_script_run2, effect_script_activate2, effect_script_release2);
    effect_register(fx, 1, "LayeredFog", script_setup(fog_script_setup2), fog_script_run2, effect_script_activate2, effect_script_release2);
    draw_link(ds, 2, 5, 0x7100, reinterpret_cast<RenderCmd*>(fx));

    auto* v = static_cast<RenderCmd*>(mem::heap_alloc(mem::heap_current(), 0x18, 0x10));
    render_value_cmd_construct(v, 0x40000000);
    g_007f43b4 = addr_of(v);
    draw_link(ds, 4, 7, 0x8000, v);

    g_007f436c = 0;
    g_007f4370 = addr_of(pass_list_make2(&k_pass_list_a_vt2));
    g_007f4374 = addr_of(pass_list_make2(&k_pass_list_b_vt2));
    auto* ft = static_cast<u8*>(mem::alloc(0x348));
    frame_tables_construct(ft);
    g_007f4378 = addr_of(ft);
    auto* n = static_cast<be<u32>*>(mem::alloc(0x34));
    for (int i = 0; i < 0xd; ++i) n[i] = 0u;
    g_007f437c = addr_of(n);
}

// @gow2 002951d4  (GOW1 draw_cost_estimate 0x19da84) the frame's draw cost estimate into g_007f43b8[0]: the parts
// linked in both pass lists and the frame tables' entries weighted by the frame size, plus the counters' +0x30
// (GOW1 +0x78), plus 0x500
void draw_cost_estimate2() {
    auto list_sum = [](u32 list) {
        const auto* used = ptr<be<u32>>(list + 4);   // [2][8] the parts linked per group and material slot
        u32 n = 0;
        for (u32 i = 0; i < 16; ++i) n += u32(used[i]);
        return n;
    };
    u32 t = 0;
    const u8* tables = ptr<u8>(u32(g_007f4378));
    for (u32 g = 0; g < 2; ++g)
        for (u32 kind = 0; kind < 5; ++kind)
            for (u32 slot = 0; slot < 7; ++slot)
                t += u32(*reinterpret_cast<const be<u32>*>(tables + g * 0x8c + kind * 0x1c + slot * 4));
    const u32 extra = *ptr<be<u32>>(u32(g_007f437c) + 0x30);
    u32 a_w, b_w, t_w, x_w;
    if (u32(g_video.display_w) != 0x280) {
        a_w = 0xa0;
        b_w = 0xc8;
        t_w = 0x177;
        x_w = 0xa0;
    } else if (u32(g_video.render_w) != 0x280) {
        a_w = 0xa0;
        b_w = 0xf0;
        t_w = 0x1ae;
        x_w = 0xa0;
    } else {
        a_w = 0xfa;
        b_w = 0x168;
        t_w = 0x1ae;
        x_w = 0xe1;
    }
    const u32 a = list_sum(g_007f4370), b = list_sum(g_007f4374);
    const u32 cost = ((a * a_w) >> 4) + ((b * b_w) >> 4) + ((t * t_w) >> 4) + ((extra * x_w) >> 4) + 0x500;
    *reinterpret_cast<be<u32>*>(&g_007f43b8[0]) = cost;
}

}  // namespace gowc::render
