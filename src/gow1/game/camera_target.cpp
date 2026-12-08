// SuperMedo God of War Collection PC - decompiled GOW1: the camera targets (10 slots of 0x4c bytes at
// 0x53a360, the unit 0x5d9a8-0x5e048): points the cameras look at, each following an object by its handle
// (a model joint, a node, an instance's position) or fixed, with an offset.
#include "gow1/game/camera_target.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/hero_camera.h"

#include <cmath>

#include <cstring>

extern "C" {
extern gowc::bep<void> g_0053a6b4;   // the object handle table (level_loader.cpp)
extern gowc::be<gowc::u32> g_hero_cam;   // the hero camera (hero_camera.cpp)
}

namespace gowc::game {

CamTargets g_cam_targets;   // @gow1 0053a360

namespace {

constexpr u32 kHandleMask = 0x1ff;

// the handle table's entry for h (0x53a6b4 +8 + 12 i: handle, instance, object), or null when stale
const be<u32>* handle_entry(u32 h) {
    const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & kHandleMask) * 12;
    return u32(*ptr<be<u32>>(e)) == h ? ptr<be<u32>>(e) : nullptr;
}
u8* handle_instance(u32 h) {
    const be<u32>* e = handle_entry(h);
    return e ? ptr<u8>(u32(e[1])) : nullptr;
}

// the first object handle on the instance's +0xf4 list (0: none)
u32 first_handle(u8* in) {
    auto* list = ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(in + 0xf4)));
    if (!list || u32(list[0]) == addr_of(list)) return 0;
    return *ptr<be<u32>>(u32(list[0]) + 8);
}

void add_offset(be<f32>* out, const f32 v[4], const CamTarget* t) {
    for (int i = 0; i < 4; ++i) out[i] = v[i] + f32(t->offset[i]);
}

}  // namespace

// @gow1 0005d9a8
void cam_target_init(CamTarget* t) {
    t->_01 = 1;
    t->joint = -1;
    t->used = 0;
    t->handle = 0u;
    for (int i = 0; i < 4; ++i) t->offset[i] = 0.0f;
    t->local[0] = 0.0f;
    t->local[1] = 0.0f;
    t->local[2] = 0.0f;
    t->local[3] = 1.0f;
    t->_48 = 7u;
    t->_40 = 0.0f;
    t->_44 = 1.0f;
    t->_3c = 0.0f;
}

// @gow1 0005dafc  the target's point now
be<f32>* cam_target_pos(be<f32>* out, const CamTarget* t) {
    const s32 k = t->joint;
    f32 v[4] = {0, 0, 0, 0};
    if (k >= 0) {
        auto* in = reinterpret_cast<engine::Instance*>(handle_instance(t->handle));
        engine::Model* m = in->model.get();
        if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
        const engine::Mat4& j = m->world_joints.get()[k];
        for (int c = 0; c < 4; ++c)
            v[c] = f32(j.m[12 + c]) * f32(t->local[3]) +
                   (f32(j.m[8 + c]) * f32(t->local[2]) +
                    (f32(j.m[c]) * f32(t->local[0]) + f32(j.m[4 + c]) * f32(t->local[1])));
        add_offset(out, v, t);
    } else if (k == -3) {
        u8* n = handle_instance(t->handle);
        const be<f32>* row;
        if (s16(*reinterpret_cast<be<s16>*>(n + 0x60)) == -1) {
            row = reinterpret_cast<be<f32>*>(n + 0x20 + 0x30);
        } else {
            if (u64(*reinterpret_cast<be<u64>*>(n + 0x68)) != u64(engine::g_xform_stamp))
                engine::node_update_world(reinterpret_cast<engine::WorldNode*>(n), engine::g_xform_stamp);
            row = reinterpret_cast<be<f32>*>(n + 0x70 + 0x30);
        }
        for (int i = 0; i < 4; ++i) v[i] = row[i];
        add_offset(out, v, t);
    } else if (k == -1) {
        for (int i = 0; i < 4; ++i) out[i] = f32(t->offset[i]);
    } else if (k == -4) {
        // the instance's first object handle of type 0 (top 3 bits clear), its object's position (+0xc8)
        u8* in = handle_instance(t->handle);
        u32 h = 0;
        auto* list = ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(in + 0xf4)));
        if (list) {
            for (u32 l = list[0]; l != addr_of(list); l = *ptr<be<u32>>(l)) {
                const u32 hh = *ptr<be<u32>>(l + 8);
                if ((hh & 0xe0000000u) == 0) {
                    h = hh;
                    break;
                }
            }
        }
        const be<u32>* e = handle_entry(h);
        u8* o = e ? ptr<u8>(u32(e[2])) : nullptr;
        for (int i = 0; i < 4; ++i) v[i] = *reinterpret_cast<be<f32>*>(o + 0xc8 + 4 * i);
        add_offset(out, v, t);
    } else {
        for (int i = 0; i < 4; ++i) out[i] = 0.0f;
    }
    return out;
}

// @gow1 0005dee8  a free slot made a target on the instance (its first object handle) and joint; null when
// all 10 are in use
CamTarget* cam_target_create(void* instance, s32 joint) {
    CamTargets& ts = g_cam_targets;
    CamTarget* t = nullptr;
    for (CamTarget& s : ts.slots)
        if (s.used == 0) {
            t = &s;
            break;
        }
    if (!t) return nullptr;
    ts.count = s32(ts.count) + 1;
    cam_target_init(t);
    t->used = 1;
    t->handle = first_handle(static_cast<u8*>(instance));
    t->joint = joint;
    be<f32> p[4];
    cam_target_pos(p, t);
    std::memcpy(t->pos, p, sizeof p);
    return t;
}

// @gow1 0005e00c  every target dropped
void cam_targets_clear() {
    g_cam_targets.count = 0;
    std::memset(&g_cam_targets, 0, sizeof g_cam_targets);
}

// @gow1 0005d984  a target let go (null: nothing)
void cam_target_free(CamTarget* t) {
    if (!t) return;
    t->used = 0;
    g_cam_targets.count = s32(g_cam_targets.count) - 1;
}

// @gow1 0005da10  the target's point when it was made (or last pulled along)
be<f32>* cam_target_rest(be<f32>* out, const CamTarget* t) {
    for (int i = 0; i < 4; ++i) out[i] = f32(t->pos[i]);
    return out;
}

// @gow1 0005e048  whether the target still follows something: its object gone (the handle stale, or its
// instance dropped) lets the target go; then "live" (+1) and "used"
bool cam_target_live(CamTarget* t) {
    if (t->used) {
        const u32 h = t->handle;
        const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & kHandleMask) * 12;
        if (u32(*ptr<be<u32>>(e)) != h)
            cam_target_free(t);
        else if (!u32(*ptr<be<u32>>(e + 4)))
            cam_target_free(t);
    }
    return t->_01 ? t->used != 0 : false;
}

// @gow1 0005e0e8  the targets following the instance (null: those whose object is gone) let go
void cam_targets_drop(void* instance) {
    for (CamTarget& t : g_cam_targets.slots) {
        if (!t.used) continue;
        const u32 h = t.handle;
        const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & kHandleMask) * 12;
        if (u32(*ptr<be<u32>>(e)) == h) {
            if (u32(*ptr<be<u32>>(e + 4)) != addr_of(instance)) continue;
        } else if (instance) {
            continue;
        }
        cam_target_free(&t);
    }
}

CamFocus g_cam_focus;   // @gow1 0053a65c

namespace {

// the focus instance's world joint matrix j (its model brought up to date)
const be<f32>* focus_joint(const CamFocus* f, s16 j) {
    auto* in = reinterpret_cast<engine::Instance*>(f->instance.get());
    engine::Model* m = in->model.get();
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    return m->world_joints.get()[j].m;
}

}  // namespace

// @gow1 0005da3c  whether the focus is on: an instance set, or still blending out
bool cam_focus_on(const CamFocus* f) {
    if (f->instance) return true;
    return f32(f->blend) > 0.0f;
}

// @gow1 0005da80  the focus point
be<f32>* cam_focus_point(be<f32>* out, const CamFocus* f) {
    for (int i = 0; i < 4; ++i) out[i] = f32(f->point[i]);
    return out;
}

// @gow1 0005e1b0  the CamPos joint's local position (row 3 of its local matrix; the model is not updated)
be<f32>* cam_focus_campos_local(be<f32>* out, const CamFocus* f) {
    auto* in = reinterpret_cast<engine::Instance*>(f->instance.get());
    const be<f32>* m = in->model->local_joints.get()[s16(f->campos)].m;
    for (int i = 0; i < 4; ++i) out[i] = f32(m[12 + i]);
    return out;
}

// @gow1 0005e1fc  the distance from the focus point to the Width joint (kept at +0x18)
f32 cam_focus_width(CamFocus* f) {
    be<f32> p[4];
    cam_focus_point(p, f);
    const be<f32>* m = focus_joint(f, s16(f->width));
    const f32 dy = f32(p[1]) - f32(m[13]);
    const f32 dx = f32(p[0]) - f32(m[12]);
    const f32 dz = f32(p[2]) - f32(m[14]);
    const f32 d = std::sqrt(dz * dz + (dx * dx + dy * dy));
    f->dist = d;
    return d;
}

// @gow1 0005e2bc  the CamPos joint's world up axis (row 1)
be<f32>* cam_focus_campos_up(be<f32>* out, const CamFocus* f) {
    const be<f32>* m = focus_joint(f, s16(f->campos));
    for (int i = 0; i < 4; ++i) out[i] = f32(m[4 + i]);
    return out;
}

// @gow1 0005e6e4  the CamPos joint's world position (row 3)
be<f32>* cam_focus_campos(be<f32>* out, const CamFocus* f) {
    const be<f32>* m = focus_joint(f, s16(f->campos));
    for (int i = 0; i < 4; ++i) out[i] = f32(m[12 + i]);
    return out;
}

// @gow1 0005e35c  the focus's frame: the point follows the AimJoint and the blend rises 0.01 a frame (to
// 1); while on, the hero camera is told (+0x75c), its distance (+0x758) is the Width distance / 16 and its
// up axis (+0x740) the CamPos joint's; when it goes off the camera's focus fields are reset
void cam_focus_frame(CamFocus* f) {
    if (!f->instance) {
        f->blend = 0.0f;
    } else {
        const be<f32>* m = focus_joint(f, s16(f->aim));
        for (int i = 0; i < 4; ++i) f->point[i] = f32(m[12 + i]);
        const f32 b = f32(f->blend) + 0.01f;
        f->blend = b;
        if (b > 1.0f) f->blend = 1.0f;
    }
    u8* cam = ptr<u8>(u32(g_hero_cam));
    if (cam_focus_on(f)) {
        if (cam) cam[0x75c] = 1;
        if (f->instance) {
            const f32 w = cam_focus_width(f) * 0.0625f;
            cam = ptr<u8>(u32(g_hero_cam));
            *reinterpret_cast<be<f32>*>(cam + 0x758) = w;   // NB unchecked on the PS3 too
            be<f32> up[4];
            cam_focus_campos_up(up, f);
            cam = ptr<u8>(u32(g_hero_cam));
            if (cam) std::memcpy(cam + 0x740, up, sizeof up);
        }
        hero_cam_set_fade(f->blend);
        return;
    }
    if (!cam || !cam[0x75c]) return;
    hero_cam_set_fade_now(0.0f);
    cam = ptr<u8>(u32(g_hero_cam));
    if (!cam) return;
    auto* up = reinterpret_cast<be<f32>*>(cam + 0x740);
    up[3] = 0.0f;
    up[1] = 1.0f;
    up[0] = 0.0f;
    up[2] = 0.0f;
    cam = ptr<u8>(u32(g_hero_cam));
    if (!cam) return;
    cam[0x75c] = 0;
    cam = ptr<u8>(u32(g_hero_cam));
    if (!cam) return;
    *reinterpret_cast<be<f32>*>(cam + 0x758) = 1.5f;
}

// @gow1 0005e58c  every frame: the focus, then each target's point pulled along behind what it follows (it
// trails by at most its +0x3c)
void cam_targets_frame() {
    cam_focus_frame(&g_cam_focus);
    for (CamTarget& t : g_cam_targets.slots) {
        if (!t.used) continue;
        be<f32> p[4];
        cam_target_pos(p, &t);
        const f32 dy = f32(p[1]) - f32(t.pos[1]);
        const f32 dx = f32(p[0]) - f32(t.pos[0]);
        const f32 dz = f32(p[2]) - f32(t.pos[2]);
        const f32 d = std::sqrt(dz * dz + (dx * dx + dy * dy));
        const f32 slack = t._3c;
        if (!(d > slack)) continue;
        const f32 over = d - slack;
        const f32 dw = f32(p[3]) - f32(t.pos[3]);
        f32 nx = dx, ny = dy, nz = dz;
        if (d != 0.0f) {
            const f32 k = 1.0f / d;
            nz = dz * k;
            nx = dx * k;
            ny = dy * k;
        }
        t.pos[0] = nx * over + f32(t.pos[0]);
        t.pos[1] = ny * over + f32(t.pos[1]);
        t.pos[2] = nz * over + f32(t.pos[2]);
        t.pos[3] = dw * over + f32(t.pos[3]);
    }
}

// @gow1 0005e784  the focus set on the instance (null: off): it needs the model joints "AimJoint", "CamPos"
// and "Width"
void cam_focus_set(CamFocus* f, void* instance) {
    f->instance = nullptr;
    if (!instance) return;
    engine::Model* m = static_cast<engine::Instance*>(instance)->model.get();
    if (!m) return;
    f->aim = u16(engine::model_find_joint(m, engine::name_hash("AimJoint", 0)));
    f->campos = u16(engine::model_find_joint(m, engine::name_hash("CamPos", 0)));
    const s16 w = s16(engine::model_find_joint(m, engine::name_hash("Width", 0)));
    f->width = u16(w);
    if (s16(f->aim) == -1 || s16(f->campos) == -1 || w == -1) return;
    f->instance = static_cast<u8*>(instance);
}

}  // namespace gowc::game
