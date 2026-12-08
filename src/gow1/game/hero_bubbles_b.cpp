// SuperMedo God of War Collection PC - decompiled GOW1: the hero's water effects' own
// code not in player.cpp: the bubbles' particle frame (HeroBubbles' "gobubpart" system calls it instead of
// its render frame's block work), the two effects' destructors and the player brain's destructors (table
// 0x4d2a88 slots 0 / 4).
#include <cmath>

#include "gow1/engine/c13_part.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/fx/particle_iter.h"
#include "gow1/game/player.h"
#include "gow1/mem/heap.h"
#include "gow1/rope/creature.h"

extern "C" {
extern gowc::be<gowc::f32> g_0052b750;   // the frame step (60ths)
}

namespace gowc::game {

extern const void* const g_player_brain_vt;        // player.cpp: 0x4d2a88
extern const void* const g_player_brain_base_vt;   // player.cpp: 0x4d2aa8
void player_brain_free(void* b);                   // player.cpp 0xd4e80

namespace {

// an effect instance put away (deactivated when active) and destroyed
void fx_instance_drop(engine::Instance* in) {
    auto* h = reinterpret_cast<engine::ObjHdr*>(in);
    if (u16(h->state) & engine::kObjStateActive) {
        engine::ObjClass* c = engine::obj_class_of(h);
        c->vt->deactivate(c, h);
    }
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->destroy(c, h);
}

// a joint's world position (the model's world joints brought up to date first)
void joint_pos(engine::Model* m, s32 joint, f32 out[4]) {
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    const engine::Mat4& j = m->world_joints.get()[joint];
    out[0] = j.m[12];
    out[1] = j.m[13];
    out[2] = j.m[14];
    out[3] = j.m[15];
}

}  // namespace

// @gow1 000d54d4 @gow2-twin 000dec9c @gow2-twin 000df2f8 @gow2-twin 000df4bc  the bubbles' "gobubpart" instance put away and destroyed
void hero_bubbles_destruct(HeroBubbles* b) { fx_instance_drop(b->fx.get()); }

// @gow1 000d5728 @gow1 000d5b48  the ripples' "goRipples" instance put away and destroyed (two copies)
void hero_ripples_destruct(HeroRipples* r) { fx_instance_drop(r->fx.get()); }

// @gow1 000d5910 @gow1 000d5a2c  slot 0 (two copies): the water effects freed, the class 26 node destroyed,
// then the base table
void player_brain_destruct(PlayerBrain* b) {
    HeroBubbles* bub = b->bubbles.get();
    b->vt = g_player_brain_vt;
    if (bub) {
        hero_bubbles_destruct(bub);
        mem::free_checked(bub);
    }
    if (HeroRipples* rip = b->ripples.get()) {
        hero_ripples_destruct(rip);
        mem::free_checked(rip);
    }
    auto* node = reinterpret_cast<engine::ObjHdr*>(b->node.get());
    if (u16(node->state) & engine::kObjStateActive) {
        engine::ObjClass* c = engine::obj_class_of(node);
        c->vt->deactivate(c, node);
        node = reinterpret_cast<engine::ObjHdr*>(b->node.get());
    }
    engine::ObjClass* c = engine::obj_class_of(node);
    c->vt->destroy(c, node);
    b->node = nullptr;
    b->vt = g_player_brain_base_vt;
}

// @gow1 000d57e4  slot 4: destructed, back to the brain pool
void player_brain_destroy(PlayerBrain* b) {
    player_brain_destruct(b);
    player_brain_free(b);
}

// @gow1 000d5c04  the bubbles' particle frame (arg: the HeroBubbles). While the amount (+0x20) is at least 1,
// a dead particle (age < 0) comes back at a random point of one of four body segments (a foot or a wrist
// towards the pelvis or the neck; squared random, so near the limb's end), still, rising 8..16 units a
// frame, and the amount drops by 1 each time. Live ones age by 0.01 and rise; they die at age 1 or above
// the creature's water surface (+0x21c). +0x28 gets how many were born or moved; an amount still at 1 or
// more after the walk is reset to 0.
void hero_bubbles_frame(f32 step, u32 arg, engine::C13Part* part) {
    auto* b = ptr<HeroBubbles>(arg);
    rope::Creature* cr = b->creature.get();
    engine::Model* model = cr->instance->model.get();
    f32 limb[4][4];   // lMetatarsal, rMetatarsal, lwrist, rwrist
    f32 base[2][4];   // pelvis (for the feet), neck (for the wrists)
    if (f32(b->_20) >= 1.0f) {
        joint_pos(model, b->joints[0], limb[0]);
        joint_pos(model, b->joints[1], limb[1]);
        joint_pos(model, b->joints[2], base[0]);
        joint_pos(model, b->joints[3], limb[2]);
        joint_pos(model, b->joints[4], limb[3]);
        joint_pos(model, b->joints[5], base[1]);
        cr = b->creature.get();
    }
    s32 moved = 0;
    const f32 surface = *reinterpret_cast<const be<f32>*>(&cr->_21c);
    fx::BlockIter it;
    fx::block_iter_begin(&it, part, step);
    while (it.block) {
        const u8 f_age = it.format[0];
        f32 age = *ptr<be<f32>>(u32(it.base[2 + (f_age & 3)]) + (f_age & 0xf0) + 0xc);
        if (!(age >= 0.0f)) {
            // dead: born again while the amount lasts
            if (f32(b->_20) >= 1.0f) {
                moved += 1;
                const s32 seg = engine::rng_below(&engine::g_rng, 4);
                f32 t = engine::rng_next(&engine::g_rng);
                t = t * t;
                const f32* a = limb[seg];
                const f32* e = base[seg >> 1];
                const f32 py = std::fmaf(e[1] - a[1], t, a[1]);
                const f32 px = std::fmaf(e[0] - a[0], t, a[0]);
                const f32 pz = std::fmaf(e[2] - a[2], t, a[2]);
                const f32 r = engine::rng_next(&engine::g_rng);
                b->_20 = f32(b->_20) - 1.0f;
                const f32 rise = std::fmaf(r, 0.5f, 0.5f) * 16.0f * f32(g_0052b750);
                be<f32>* p = fx::block_iter_write(it, it.format[1], 0xf0);
                p[2] = pz;
                p[0] = px;
                p[1] = py;
                be<f32>* v = fx::block_iter_write(it, it.format[2], 0xf0);
                v[1] = rise;
                v[2] = 0.0f;
                v[0] = 0.0f;
                age = 0.0f;
            }
        } else {
            age = age + 0.01f;
            const be<f32>* p = fx::block_iter_read(it, it.format[1], 0xf0);
            const be<f32>* v = fx::block_iter_read(it, it.format[2], 0xf0);
            if (age >= 1.0f || surface < f32(p[1])) {
                age = -1.0f;
            } else {
                moved += 1;
                const f32 nx = f32(p[0]) + f32(v[0]), ny = f32(p[1]) + f32(v[1]), nz = f32(p[2]) + f32(v[2]);
                be<f32>* o = fx::block_iter_write(it, it.format[1], 0xf0);
                o[2] = nz;
                o[0] = nx;
                o[1] = ny;
            }
        }
        *fx::block_iter_write(it, it.format[0], 0xfc) = age;
        fx::block_iter_next(it);
    }
    b->_28 = u32(s32(moved) + s32(u32(b->_28)));
    if (f32(b->_20) >= 1.0f) b->_20 = 0.0f;
}

}  // namespace gowc::game
