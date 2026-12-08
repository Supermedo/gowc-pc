// SuperMedo God of War Collection PC - decompiled GOW2: the screen effects' base, constructors, destructors and
// tables (effects.h). Each subclass first gets an in-between table (its own dtor / destroy, the base's nop apply)
// and then its final one, as the PS3 constructors do.
#include "gow2/render/effects.h"

#include <cstdio>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_007f0e78[5];   // the effect of each kind: 0 CameraFilter, 1 Fog, 2 FSWarp, 3 Bloom, 4 CameraSway
extern gowc::bep<gowc::mem::Pool> g_007f0e8c;   // the effects' key nodes (0x14 bytes, 0x40 a block)
extern gowc::bep<gowc::mem::Pool> g_007f0e90;   // the second list's nodes (0x24 bytes, 4 a block)
extern gowc::be<gowc::f32> g_0056baec;          // the frame's step in seconds (GOW1 0x52b750)
// not decompiled yet (GOW2): the effects' draws

}

namespace gowc::engine {
u32 name_hash_or0(const char* name);              // 0x232dc0 (src/gow2/engine/named_find.cpp)
void* find_named_hash2(u32 hash, u8* level);      // 0x232f44
}

namespace gowc::game {
f32 ease_hermite2(f32 t, f32 a, f32 b);   // 0x25b6d0 (src/gow2/game/camera_object2.cpp)
}

namespace gowc::render {

void spare_target_restore();   // main_loop_passes_b.cpp (0x24295c)
void fog_apply2(RenderCmd* cmd, View* view);   // 0x2c3c38 (fog_apply2.cpp)
void bloom_apply2(RenderCmd* cmd, View* view);  // 0x2c5df8 (bloom2.cpp)
void fswarp_apply2(RenderCmd* cmd, View* view); // 0x2cca9c (fswarp2.cpp)
void camera_filter_apply2(RenderCmd* cmd, View* view);   // 0x2c766c (camera_filter2.cpp)
void spare_target_save();      // (0x2429a0)

namespace {

using mem::DoubleArena;

// an effect's arena: a double arena of `half` bytes a frame, not registered for the frame flip
DoubleArena* effect_arena_new(u32 half) {
    auto* a = static_cast<DoubleArena*>(mem::alloc(sizeof(DoubleArena)));
    a->vt = &mem::g_arena_vt;
    mem::double_arena_setup(a, half);
    return a;
}
void arena_drop(DoubleArena* a) {
    if (a) a->vt->destroy(a);
}
template <class T>
T* self_rel(be<s32>& field, T* p) {
    field = s32(addr_of(p) - addr_of(&field));
    return p;
}
u8* self_rel_get(be<s32>& field) {
    const s32 v = field;
    if (v == 0) return nullptr;
    return ptr<u8>(u32(addr_of(&field) + u32(v)));
}

void bloom_dtor(RenderCmd* c);
void bloom_destroy(RenderCmd* c);
void bloom_base_dtor(RenderCmd* c);
void bloom_base_destroy(RenderCmd* c);
void fog_dtor(RenderCmd* c);
void fog_destroy(RenderCmd* c);
void fog_base_dtor(RenderCmd* c);
void fog_base_destroy(RenderCmd* c);
void camera_filter_dtor(RenderCmd* c);
void camera_filter_destroy(RenderCmd* c);
void camera_filter_base_dtor(RenderCmd* c);
void camera_filter_base_destroy(RenderCmd* c);
void fswarp_dtor(RenderCmd* c);
void fswarp_destroy(RenderCmd* c);
void fswarp_base_dtor(RenderCmd* c);
void fswarp_base_destroy(RenderCmd* c);
void spare_target_dtor(RenderCmd* c);
void spare_target_destroy(RenderCmd* c);
void spare_target_apply(RenderCmd* c, View* v);

}  // namespace

// the base effect's table: the render command's own functions
const RenderCmdVt g_render_effect_vt = {render_cmd_dtor, render_cmd_destroy, render_cmd_apply_nop,
                                        render_cmd_pending};   // @gow2 00512a70
const RenderCmdVt g_bloom_base_vt = {bloom_base_dtor, bloom_base_destroy, render_cmd_apply_nop,
                                     render_cmd_pending};   // @gow2 005177e8
const RenderCmdVt g_bloom_vt = {bloom_dtor, bloom_destroy, bloom_apply2, render_cmd_pending};   // @gow2 005177d0
const RenderCmdVt g_fog_base_vt = {fog_base_dtor, fog_base_destroy, render_cmd_apply_nop,
                                   render_cmd_pending};   // @gow2 005177b8
const RenderCmdVt g_fog_vt = {fog_dtor, fog_destroy, fog_apply2, render_cmd_pending};   // @gow2 005177a0
const RenderCmdVt g_camera_filter_base_vt = {camera_filter_base_dtor, camera_filter_base_destroy,
                                             render_cmd_apply_nop, render_cmd_pending};   // @gow2 00517830
const RenderCmdVt g_camera_filter_vt = {camera_filter_dtor, camera_filter_destroy, camera_filter_apply2,
                                        render_cmd_pending};   // @gow2 00517818
const RenderCmdVt g_fswarp_base_vt = {fswarp_base_dtor, fswarp_base_destroy, render_cmd_apply_nop,
                                      render_cmd_pending};   // @gow2 00517860
const RenderCmdVt g_fswarp_vt = {fswarp_dtor, fswarp_destroy, fswarp_apply2, render_cmd_pending};   // @gow2 00517848
const RenderCmdVt g_spare_target_vt = {spare_target_dtor, spare_target_destroy, spare_target_apply,
                                       render_cmd_pending};   // @gow2 00517878

// ---- the base

// @gow2 002782a8  every key node back to its pool
void render_effect_keys_clear(RenderEffect* e) {
    for (EffectKey* n = e->keys.get(); n; n = e->keys.get()) {
        EffectKey* prev = n->prev.get();
        EffectKey* next = n->next.get();
        if (!prev) e->keys = next;
        else prev->next = next;
        if (!next) e->keys_tail = prev;
        else next->prev = prev;
        n->next = nullptr;
        n->prev = nullptr;
        mem::pool_free(g_007f0e8c.get(), n);
    }
}

// @gow2 002783a0  a keyed value for this frame: the keys an earlier frame set are cleared first (+0x30 the frame they
// were set in); the node goes before the first one with a greater key (equal keys keep their order)
EffectKey* render_effect_key_add(RenderEffect* e, s32 key, u32 owner, f32 value) {
    const u32 frame = u32(g_video.frame);
    if (u32(e->_30) != frame) {
        e->_30 = frame;
        render_effect_keys_clear(e);
    }
    auto* n = static_cast<EffectKey*>(mem::pool_alloc(g_007f0e8c.get()));
    n->prev = nullptr;
    n->next = nullptr;
    n->key = key;
    n->value = value;
    n->owner = owner;
    EffectKey* at = e->keys.get();
    while (at && !(s32(at->key) > key)) at = at->next.get();
    if (at) {
        if (EffectKey* p = at->prev.get())
            p->next = n;
        else
            e->keys = n;
        n->next = at;
        n->prev = at->prev;
        at->prev = n;
    } else {
        if (EffectKey* t = e->keys_tail.get())
            t->next = n;
        else
            e->keys = n;
        n->prev = e->keys_tail;
        e->keys_tail = n;
    }
    return n;
}

namespace {
// a node of the second list: a keyed value that fades in, holds, then fades out and goes (0x24 bytes)
struct EffectRamp {
    bep<EffectRamp> next;    // 0x00
    bep<EffectRamp> prev;    // 0x04
    be<u32> owner;           // 0x08
    be<s32> key;             // 0x0c
    be<f32> ease_a, ease_b;  // 0x10 the ease's slopes
    be<f32> length;          // 0x18 the fade's seconds
    be<f32> time;            // 0x1c
    be<u32> state;           // 0x20 0 fading in, 1 on, 2 fading out
};
GOWC_SIZE(EffectRamp, 0x24);
}  // namespace

// @gow2 00278914  each ramp of the second list keys its value for this frame: fading in (eased up to 1, then on),
// on (1), fading out (1 - the ease; at its end the node goes back to its pool and keys nothing)
void render_effect_ramps2(RenderEffect* e) {
    auto& head = *reinterpret_cast<bep<EffectRamp>*>(&e->list2);
    auto& tail = *reinterpret_cast<bep<EffectRamp>*>(&e->list2_tail);
    for (EffectRamp* n = head.get(); n;) {
        EffectRamp* next = n->next.get();
        f32 value = 1.0f;
        const u32 state = n->state;
        if (state == 0 || state == 2) {
            const f32 t = f32(n->time) + f32(g_0056baec);
            n->time = t;
            const f32 len = n->length;
            if (t >= len) {
                if (state == 0) {
                    n->state = 1u;
                } else {
                    if (EffectRamp* p = n->prev.get()) p->next = next;
                    else head = next;
                    if (next) next->prev = n->prev;
                    else tail = n->prev;
                    n->next = nullptr;
                    n->prev = nullptr;
                    mem::pool_free(g_007f0e90.get(), n);
                    n = next;
                    continue;
                }
            } else {
                const f32 k = game::ease_hermite2(t / len, n->ease_a, n->ease_b);
                value = state == 0 ? k : 1.0f - k;
            }
        }
        render_effect_key_add(e, n->key, n->owner, value);
        n = next;
    }
}

// @gow2 00278654  a ramp of (owner, key) starts fading in: none when one that is not fading out is
// there; else a new node (pool 0x7f0e90) at the second list's tail
void render_effect_ramp_start2(RenderEffect* e, u32 owner, s32 key, f32 length, f32 ease_a, f32 ease_b) {
    auto& head = *reinterpret_cast<bep<EffectRamp>*>(&e->list2);
    auto& tail = *reinterpret_cast<bep<EffectRamp>*>(&e->list2_tail);
    for (EffectRamp* n = head.get(); n; n = n->next.get())
        if (u32(n->owner) == owner && s32(n->key) == key && u32(n->state) != 2) return;
    auto* n = static_cast<EffectRamp*>(mem::pool_alloc(g_007f0e90.get()));
    n->prev = nullptr;
    n->next = nullptr;
    n->state = 0u;
    n->ease_a = ease_a;
    n->owner = owner;
    n->key = key;
    n->ease_b = ease_b;
    n->length = length;
    n->time = 0.0f;
    if (EffectRamp* t = tail.get()) t->next = n;
    else head = n;
    n->prev = tail;
    tail = n;
}

// @gow2 00278bfc @gow2 00278d38  (the render command first, then the effect: the pools are made by the first effect)
void render_effect_construct(RenderEffect* e, u32 mask) {
    e->next = nullptr;
    e->prev = nullptr;
    e->flags = 3;
    e->vt = &g_render_cmd_vt;
    e->mask = mask;
    e->vt = &g_render_effect_vt;
    e->name = nullptr;
    e->keys_tail = nullptr;
    e->keys = nullptr;
    e->list2_tail = 0;
    e->list2 = 0;
    e->enabled = 1;
    if (!g_007f0e8c.get()) g_007f0e8c = mem::pool_create(mem::heap_current(), 0x14, 0x40, 0, 4);
    if (!g_007f0e90.get()) g_007f0e90 = mem::pool_create(mem::heap_current(), 0x24, 4, 0, 4);
    render_effect_keys_clear(e);
    e->_30 = 0;
}

// @gow2 00278294
void render_effect_claim(RenderEffect* e, u32 kind) { g_007f0e78[kind] = addr_of(e); }

// ---- references to effects by name

namespace {
// a registered reference to an effect (type 0xd): its kind and, once bound, the effect
struct EffectRef {
    be<u32> type;     // 0x00 0xd
    be<s32> kind;     // 0x04 an index into the effect of each kind (0x7f0e78)
    be<u32> effect;   // 0x08 0: not bound yet
    be<u32> _0c;      // 0x0c class 0x16's slot 0x48 value
};
}  // namespace

// @gow2 00278224  a reference bound: its kind's effect, and class 0x16's slot 0x48 value
void effect_ref_bind2(void* p) {
    auto* r = static_cast<EffectRef*>(p);
    r->effect = u32(g_007f0e78[s32(r->kind)]);
    engine::ObjClass* c = engine::class_by_type(0x16);
    r->_0c = c->vt->slot_48(c);
}

// @gow2 00278508  an object by name: in `level` (else the current frame / world), else the one registered under
// the name's hash; an unbound effect reference found that way is bound first (in a level: the level's class slot
// 0x40 on it, then class 0x16's slot 0x44)
u32 effect_find2(const char* name, engine::ObjClass* level) {
    u32 r = level ? engine::level_find(reinterpret_cast<u8*>(level), name) : addr_of(engine::find_named(name));
    if (r) return r;
    void* f = engine::find_named_hash2(engine::name_hash_or0(name), nullptr);
    if (!f) return 0;
    auto* ref = static_cast<EffectRef*>(f);
    if (u32(ref->type) != 0xd || u32(ref->effect) != 0) return addr_of(f);
    if (level) {
        engine::ObjClass* c = engine::obj_class_of(&level->hdr);
        c->vt->slot_40(c, &level->hdr);
        effect_ref_bind2(ref);
        engine::ObjClass* c16 = engine::class_by_type(0x16);
        c16->vt->slot_44(c16);
    } else {
        effect_ref_bind2(ref);
    }
    return addr_of(f);
}

// @gow2 00278abc  effect_find2 by name hash: in `level` (else the current frame / world), else the one registered
// under the hash; an unbound effect reference found that way is bound first (as effect_find2)
u32 effect_find_hash2(u32 hash, engine::ObjClass* level) {
    u32 r = level ? engine::level_find_hash(reinterpret_cast<u8*>(level), hash) : addr_of(engine::find_hashed(hash));
    if (r) return r;
    void* f = engine::find_named_hash2(hash, reinterpret_cast<u8*>(level));
    if (!f) return 0;
    auto* ref = static_cast<EffectRef*>(f);
    if (u32(ref->type) != 0xd || u32(ref->effect) != 0) return addr_of(f);
    if (level) {
        engine::ObjClass* c = engine::obj_class_of(&level->hdr);
        c->vt->slot_40(c, &level->hdr);
        effect_ref_bind2(ref);
        engine::ObjClass* c16 = engine::class_by_type(0x16);
        c16->vt->slot_44(c16);
    } else {
        effect_ref_bind2(ref);
    }
    return addr_of(f);
}

// ---- Bloom

// @gow2 002c5524
void bloom_params_construct(BloomParams* p) {
    for (auto& row : p->color)
        for (auto& f : row) f = 1.0f;
    p->split = 0;
    p->mode = 1;
    p->_40 = 0.0f;
    p->_44 = 0.5f;
    p->_48 = 1.0f;
    p->scale_x = 0.0f;
    p->scale_y = 0.0f;
}

// @gow2 002c6518 @gow2 002c6748
void bloom_construct(void* fx, u32 mask) {
    auto* b = static_cast<Bloom*>(fx);
    render_effect_construct(b, mask);
    b->vt = &g_bloom_base_vt;
    bloom_params_construct(&b->params);
    b->vt = &g_bloom_vt;
    b->arena = effect_arena_new(0x6c0);
    b->_a4 = 1;
    b->arena_big = effect_arena_new(0x1f80);
    b->passes = 4;
}

namespace {
// @gow2 0042d36c
void bloom_base_dtor(RenderCmd* c) {
    c->vt = &g_bloom_base_vt;
    c->vt = &g_render_cmd_vt;
}
// @gow2 0042d330
void bloom_base_destroy(RenderCmd* c) {
    bloom_base_dtor(c);
    mem::free(c);
}
// @gow2 002c6458 @gow2 002c5c30
void bloom_dtor(RenderCmd* c) {
    auto* b = static_cast<Bloom*>(c);
    b->vt = &g_bloom_vt;
    arena_drop(b->arena.get());
    arena_drop(b->arena_big.get());
    bloom_base_dtor(c);
}
// @gow2 002c638c
void bloom_destroy(RenderCmd* c) {
    bloom_dtor(c);
    mem::free(c);
}
}  // namespace

// ---- CameraFilter

namespace {
void tint_construct(EffectTint* t, u32 _8c) {
    for (auto& row : t->color)
        for (auto& f : row) f = 0.0f;
    t->_80 = 0.0f;
    t->_84 = 0.5f;
    t->_88 = 1.0f;
    t->_8c = _8c;
}
}  // namespace

// @gow2 002c74c8 @gow2 002c7218
void camera_filter_construct(void* fx, u32 mask) {
    auto* f = static_cast<CameraFilter*>(fx);
    render_effect_construct(f, mask);
    f->vt = &g_camera_filter_base_vt;
    tint_construct(&f->tint, 0);
    f->vt = &g_camera_filter_vt;
    f->arena = effect_arena_new(0x1400);
}

namespace {
// @gow2 0042d3bc
void camera_filter_base_dtor(RenderCmd* c) {
    c->vt = &g_camera_filter_base_vt;
    c->vt = &g_render_cmd_vt;
}
// @gow2 0042d380
void camera_filter_base_destroy(RenderCmd* c) {
    camera_filter_base_dtor(c);
    mem::free(c);
}
// @gow2 002c7448 @gow2 002c7198
void camera_filter_dtor(RenderCmd* c) {
    auto* f = static_cast<CameraFilter*>(c);
    f->vt = &g_camera_filter_vt;
    arena_drop(f->arena.get());
    camera_filter_base_dtor(c);
}
// @gow2 002c73bc
void camera_filter_destroy(RenderCmd* c) {
    camera_filter_dtor(c);
    mem::free(c);
}
}  // namespace

// ---- Fog

// @gow2 002c4da0 @gow2 002c481c  (0x2c481c: the other copy, the same code but the register save order)
void fog_construct(void* fx, u32 mask) {
    auto* f = static_cast<Fog*>(fx);
    render_effect_construct(f, mask);
    f->vt = &g_fog_base_vt;
    tint_construct(&f->tint, 0x10000);
    f->scroll_rate[2] = 0.0f;
    f->light_level = -1;
    f->scroll_rate[0] = 0.0f;
    f->scroll_rate[1] = 0.0f;
    f->layered = 0;
    f->strength = 1.0f;
    f->material[0] = 0;
    f->mode = 0;
    f->vt = &g_fog_vt;
    f->on = 0;
    f->arenas[0] = effect_arena_new(0xb80);
    f->arenas[1] = effect_arena_new(0x2040);
    f->arenas[2] = effect_arena_new(0x2180);
    auto* cl = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x8c0, 0x10));
    f->cluts = cl;
    f->clut2 = cl + 0x460;
    f->_138 = 0;
    for (int i = 0; i < 16; i++) f->mtx[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    for (auto& v : f->step) v = 0.0f;
    f->roll = 0.0f;
    f->u[0] = -0.5f;
    f->u[1] = -0.5f;
    f->material_seen[0] = 0;
    f->u[2] = 0.5f;
    f->texture = 0;
    f->u[3] = 0.5f;
    f->v[2] = -0.375f;
    f->v[0] = -0.375f;
    f->v[1] = 0.375f;
    f->_11c = -1.0f;
    f->_120 = -1;
    f->v[3] = 0.375f;
    f->_110[0] = -1;
    f->_110[1] = -1;
    f->_110[2] = -1;
    // both palettes: grey with alpha 0x80 falling by one every two entries, in the PS2 CSM1 order (entries
    // 8..15 and 16..23 of every 32 swapped), after a 0x10-byte header
    for (u32 i = 0; i < 0x100; i++) {
        const u32 c = ((0x80u - (i >> 1)) << 24) | 0x808080u;
        u32 off = ((i & 7) + (i & ~0x1fu)) * 4 + 0x10;
        if (i & 0x10) off += 0x20;
        if (i & 8) off += 0x40;
        *reinterpret_cast<be<u32>*>(f->cluts.get() + off) = c;
        *reinterpret_cast<be<u32>*>(f->clut2.get() + off) = c;
    }
}

namespace {
// @gow2 0042cbf0
void fog_base_dtor(RenderCmd* c) {
    c->vt = &g_fog_base_vt;
    c->vt = &g_render_cmd_vt;
}
// @gow2 0042cbb4
void fog_base_destroy(RenderCmd* c) {
    fog_base_dtor(c);
    mem::free(c);
}
// @gow2 002c471c @gow2 002c3600
void fog_dtor(RenderCmd* c) {
    auto* f = static_cast<Fog*>(c);
    f->vt = &g_fog_vt;
    for (auto& a : f->arenas) arena_drop(a.get());
    mem::free(f->cluts.get());
    fog_base_dtor(c);
}
// @gow2 002c4610
void fog_destroy(RenderCmd* c) {
    fog_dtor(c);
    mem::free(c);
}
}  // namespace

// ---- FSWarp

// @gow2 002c803c  the 10-byte state FSWarp's first buffer holds
void warp_state_construct(u8* s) {
    s[4] = 0;
    s[8] = 0;
    s[9] = 0;
    s[6] = 1;
    s[0] = 1;
    s[1] = 0;
    s[2] = 0;
    s[3] = 0;
    s[5] = 1;
}

// @gow2 002c7c38 @gow2 002cb16c  0x50 bytes of zeros with 1 at +0x3c
void warp_block_construct(be<f32>* w) {
    for (int i = 0; i < 0x13; i++) w[i] = 0.0f;
    w[0xf] = 1.0f;
}

// @gow2 002cc8a4 @gow2 002cc6ac  (the stores through self-relative fields are 0x42d684..0x42d6f0, one per field)
// @gow2-inline 0042d684 @gow2-inline 0042d690 @gow2-inline 0042d69c @gow2-inline 0042d6a8 @gow2-inline 0042d6b4
// @gow2-inline 0042d6c0 @gow2-inline 0042d6cc @gow2-inline 0042d6d8 @gow2-inline 0042d6e4 @gow2-inline 0042d6f0
void warp_buffers_construct(WarpBuffers* w) {
    auto* s = static_cast<u8*>(mem::alloc(10));
    warp_state_construct(s);
    self_rel(w->rel[0], s);
    self_rel(w->rel[1], mem::alloc(0x1c));
    self_rel(w->rel[2], mem::alloc(8));
    self_rel(w->rel[3], mem::alloc(0x18));
    self_rel(w->rel[4], mem::heap_alloc(mem::heap_current(), 0x20, 0x10));
    self_rel(w->rel[5], mem::heap_alloc(mem::heap_current(), 0x20, 0x10));
    auto* b = static_cast<be<f32>*>(mem::heap_alloc(mem::heap_current(), 0x50, 0x10));
    warp_block_construct(b);
    self_rel(w->rel[6], b);
    self_rel(w->rel[7], mem::heap_alloc(mem::heap_current(), 0x40, 0x10));
    self_rel(w->rel[8], mem::heap_alloc(mem::heap_current(), 8, 0x10));
    self_rel(w->rel[9], mem::heap_alloc(mem::heap_current(), 0x20, 0x10));
    w->ready = 0;
}

// @gow2 002ca8ec @gow2 002cafb0  the first four were alloc'd (free_checked), the rest heap_alloc'd
void warp_buffers_destruct(WarpBuffers* w) {
    for (int i = 0; i < 4; i++)
        if (u8* p = self_rel_get(w->rel[i])) mem::free_checked(p);
    for (int i = 4; i < 10; i++)
        if (u8* p = self_rel_get(w->rel[i])) mem::free(p);
}

// @gow2 002c8420  every grid cell to zero offsets and a grey colour
void fswarp_grid_reset(FSWarp* w) {
    const s32 n = s32(w->cols) * s32(w->rows);
    for (s32 i = 0; i < n; i++) {
        WarpCell& c = w->grid.get()[i];
        for (auto& d : c.d) d = 0.0f;
        c.color = 0x80808080u;
    }
}

// @gow2 002cd8d8 @gow2 002cd068
void fswarp_construct(void* fx, u32 mask) {
    auto* w = static_cast<FSWarp*>(fx);
    render_effect_construct(w, mask);
    w->vt = &g_fswarp_base_vt;
    warp_buffers_construct(&w->bufs);
    w->vt = &g_fswarp_vt;
    const s32 width = s32(u32(g_video.render_w));
    w->cols = width;
    w->rows = s32((u32(g_video.render_h) >> 5) + 1);
    w->arena = effect_arena_new(width < 0x280 ? 0x6f00 : 0x8a80);
    w->cols = (s32(w->cols) >> 5) + 1;
    w->grid = static_cast<WarpCell*>(mem::alloc(u32(s32(w->cols) * s32(w->rows) * 0x14)));
    fswarp_grid_reset(w);
    w->_f8 = 0;
    w->_de = 0;
    w->_100 = 1;
    w->_dc = -1;
    w->_c4 = 0;
    w->_ec = 0;
    w->_f0 = 1;
    w->_f4 = -1;
    w->_d8 = -1;
}

namespace {
// @gow2 0042d75c
void fswarp_base_dtor(RenderCmd* c) {
    auto* w = static_cast<FSWarp*>(c);
    w->vt = &g_fswarp_base_vt;
    warp_buffers_destruct(&w->bufs);
    w->vt = &g_render_cmd_vt;
}
// @gow2 0042d6fc
void fswarp_base_destroy(RenderCmd* c) {
    fswarp_base_dtor(c);
    mem::free(c);
}
// @gow2 002cbbe0 @gow2 002cbc90
void fswarp_dtor(RenderCmd* c) {
    auto* w = static_cast<FSWarp*>(c);
    w->vt = &g_fswarp_vt;
    if (w->grid.get()) mem::free_checked(w->grid.get());
    arena_drop(w->arena.get());
    fswarp_base_dtor(c);
}
// @gow2 002cbb24
void fswarp_destroy(RenderCmd* c) {
    fswarp_dtor(c);
    mem::free(c);
}
}  // namespace

// ---- the spare-target command

// @gow2 002cdf4c @gow2 002cdca0
void spare_target_cmd_construct(void* fx, u32 mask) {
    auto* c = static_cast<SpareTargetCmd*>(fx);
    c->next = nullptr;
    c->prev = nullptr;
    c->vt = &g_render_cmd_vt;
    c->flags = 3;
    c->vt = &g_spare_target_vt;
    c->mask = mask;
    c->arena = effect_arena_new(0x5c0);
}

namespace {
// @gow2 002cddf0 @gow2 002cde5c
void spare_target_dtor(RenderCmd* c) {
    auto* s = static_cast<SpareTargetCmd*>(c);
    s->vt = &g_spare_target_vt;
    arena_drop(s->arena.get());
    s->vt = &g_render_cmd_vt;
}
// @gow2 002cdec8
void spare_target_destroy(RenderCmd* c) {
    spare_target_dtor(c);
    mem::free(c);
}
// @gow2 002cdbb8  video mode bit 0x40: the spare target goes back into the colour target (once: the command is
// pending again); otherwise, when the command is pending, the colour target is saved to the spare one
void spare_target_apply(RenderCmd* c, View*) {
    auto* s = static_cast<SpareTargetCmd*>(c);
    const u32 bit = u32(g_video.mode) & 0x40;
    if (bit) {
        s->save = 0;
        spare_target_restore();   // (the PS3 code passes restored != 0, which restore does not read)
        s->flags = u32(s->flags) | 2;
        s->restored = 1;
    } else if (s->vt->pending(s)) {
        s->restored = bit;
        s->save = 1;
        s->flags = u32(s->flags) & ~6u;
    }
    if (u32(s->save)) spare_target_save();
}
}  // namespace

// ---- the effects' script objects (SCR_Bloom / SCR_FSWarp / SCR_CameraFilter / SCR_Fog, class 4): their first
// callback makes their data (+0x44, little-endian in the level file) big-endian

namespace {
u32 bswap32(u32 v) { return (v >> 24) | ((v >> 8) & 0xff00u) | ((v << 8) & 0xff0000u) | (v << 24); }
u8* script_data(void* o) { return ptr<u8>(u32(*reinterpret_cast<be<u32>*>(static_cast<u8*>(o) + 0x44))); }
// the words from byte `from` to byte `to` (inclusive) of the data swapped
void swap_words(u8* d, u32 from, u32 to) {
    for (u32 off = from; off <= to; off += 4) {
        auto* w = reinterpret_cast<u32*>(d + off);
        *w = bswap32(*w);
    }
}
}  // namespace

// @gow2 002787fc  the data's head is an effect reference: registered in the current frame as "FSE_" and the
// object's name past its first four characters, its four words made big-endian, and bound to its kind's effect
// @lib gow2 00373638 sprintf
void effect_script_setup2(void* o) {
    char name[0x20];
    std::snprintf(name, sizeof name, "FSE_%s", static_cast<const char*>(o) + 0xc);
    engine::frame_register(engine::current_frame(), name, addr_of(script_data(o)));
    u8* d = script_data(o);
    swap_words(d, 0, 0xc);
    effect_ref_bind2(d);
}

// @gow2 004262d8  SCR_Bloom's setup: the reference, then the words 0x10..0x58
void bloom_script_setup2(void* o) {
    effect_script_setup2(o);
    swap_words(script_data(o), 0x10, 0x58);
}

// @gow2 00425904  SCR_FSWarp's setup: the reference only (an empty function, 0x2cb168, then gets the data)
void fswarp_script_setup2(void* o) { effect_script_setup2(o); }

// @gow2 0042612c  SCR_CameraFilter's setup: the reference, then the words 0x10..0x4c
void camera_filter_script_setup2(void* o) {
    effect_script_setup2(o);
    swap_words(script_data(o), 0x10, 0x4c);
}

// @gow2 00425e64  SCR_Fog's (and SCR_LayeredFog's) setup: the reference, then the words 0x10..0x5c and 0x78..0x80
void fog_script_setup2(void* o) {
    effect_script_setup2(o);
    u8* d = script_data(o);
    swap_words(d, 0x10, 0x5c);
    swap_words(d, 0x78, 0x80);
}

// ---- the effects' script objects' callbacks (class 4 runs; GOW2 only). The object keeps a 4-byte state (+0x50): the
// effect reference its setup registered ("FSE_" and the name), found on the first run. Each kind has its own copy
// of the three functions, differing only in the callbacks the run installs.

namespace {
u32 w32o(const u8* o, u32 off) { return *reinterpret_cast<const be<u32>*>(o + off); }
void set32o(u8* o, u32 off, u32 v) { *reinterpret_cast<be<u32>*>(o + off) = v; }

// the reference's effect (+8) keyed on (key 0, the reference, 1.0)
void effect_script_key(u8* o) {
    u8* ref = ptr<u8>(w32o(ptr<u8>(w32o(o, 0x50)), 0));
    render_effect_key_add(ptr<RenderEffect>(w32o(ref, 8)), 0, addr_of(ref), 1.0f);
}

// the run: the state made on the first run; the release (+0x48) set; an active object whose owner (+0x18) is not
// paused (its +4 bit 0) gets the activate callback (+0x3c) and, unless it waits (+0x2a < 0), its key
void effect_script_run(u8* o, void (*release)(engine::C4Obj*), void (*activate)(engine::C4Obj*)) {
    if (w32o(o, 0x50) == 0) {
        auto* d = static_cast<be<u32>*>(mem::alloc(4));
        char name[0x20];
        std::snprintf(name, sizeof name, "FSE_%s", ptr<const char>(w32o(o, 0x1c) + 0xc));
        d[0] = addr_of(engine::find_named(name));
        set32o(o, 0x50, addr_of(d));
    }
    set32o(o, 0x48, bfn<void(engine::C4Obj*)>::to_addr(release));
    if (!(*reinterpret_cast<const be<u16>*>(o + 4) & engine::kObjStateActive)) return;
    if (const u32 owner = w32o(o, 0x18)) {
        if (*reinterpret_cast<const be<u16>*>(ptr<u8>(owner) + 4) & 1) return;
    }
    set32o(o, 0x3c, bfn<void(engine::C4Obj*)>::to_addr(activate));
    if (s16(*reinterpret_cast<const be<u16>*>(o + 0x2a)) < 0) return;
    effect_script_key(o);
}
}  // namespace

// @gow2 004257a8 @gow2 00425940 @gow2 0042597c @gow2 004259b8  the activate callback: the effect keyed again
void effect_script_activate2(engine::C4Obj* o) { effect_script_key(reinterpret_cast<u8*>(o)); }

// @gow2 004257e4 @gow2 0042582c @gow2 00425874 @gow2 004258bc  the release: the state freed
void effect_script_release2(engine::C4Obj* o) {
    u8* b = reinterpret_cast<u8*>(o);
    if (const u32 d = w32o(b, 0x50)) mem::free_checked(ptr<void>(d));
    set32o(b, 0x50, 0);
}

// @gow2 00425c18  SCR_Bloom's run
void bloom_script_run2(engine::C4Obj* o) {
    effect_script_run(reinterpret_cast<u8*>(o), effect_script_release2, effect_script_activate2);
}
// @gow2 00425d20  SCR_FSWarp's run
void fswarp_script_run2(engine::C4Obj* o) {
    effect_script_run(reinterpret_cast<u8*>(o), effect_script_release2, effect_script_activate2);
}
// @gow2 00425a08  SCR_CameraFilter's run
void camera_filter_script_run2(engine::C4Obj* o) {
    effect_script_run(reinterpret_cast<u8*>(o), effect_script_release2, effect_script_activate2);
}
// @gow2 00425b10  SCR_Fog's (and SCR_LayeredFog's) run
void fog_script_run2(engine::C4Obj* o) {
    effect_script_run(reinterpret_cast<u8*>(o), effect_script_release2, effect_script_activate2);
}

}  // namespace gowc::render
