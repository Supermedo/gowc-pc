// SuperMedo God of War Collection PC - decompiled GOW1: the hero camera (the unit 0x51088-0x5d2ac, its state
// 0x8e4 bytes made by the hero handle's first run, 0x352454): the game camera ("The_Viewport"'s camera at +8),
// a template mode (+0x10) and a ring of 4 camera modes (+0x178, 0x164 bytes each; head +0x708, tail +0x70c)
// blended from one "RCM_<name>" camera definition to the next.
#include "gow1/engine/pc_frames.h"
#include "gow1/game/hero_camera.h"
#include "gow1/core/quat.h"
#include "gow1/core/trig.h"
#include "gow1/engine/channel_set.h"
#include "gow1/game/camera_target.h"
#include "gow1/game/player.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/level_set.h"
#include "sdk/libc.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/script_entities.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/engine/coll_query.h"
#include "gow1/render/view.h"
#include "platform/pc_camera.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
gowc::be<gowc::u32> g_hero_cam;      // @gow1 0053a1ac the hero camera (its +0x8b0: the flashing light level)
gowc::bep<gowc::u8> g_cam_mode_objs[3];   // @gow1 0053a1d8 the "Follow", "Swimming" and "Flying" class 9 objects
gowc::be<gowc::u32> g_cam_volumes_on;      // @gow1 00505058 the camera definition's +0xb0 (1 for the default)
// 0x6cfdfc (the object told the camera, +0xc = the camera) is the class 26 state's +0xb0 = its default
// listener node (level_sets.cpp g_006cfd4c): the camera becomes the node's owner, so the listener follows it
extern gowc::u8 g_006cfd4c[0xc0];
extern gowc::be<gowc::u32> g_player_obj;   // the player controller (player.cpp)
extern gowc::be<gowc::f32> g_0052b750;   // the frame step (60ths)
extern gowc::u8 g_006d0754[];            // the pad: +0x70 / +0x74 the right stick
gowc::be<gowc::u32> g_cam_follow_flags;          // @gow1 0053a1b0 the followed definition's flags this frame
gowc::be<gowc::u32> g_cam_follow_flags_last;          // @gow1 0053a1e8 ... and the frame before
gowc::be<gowc::s32> g_cam_controls_hold;          // @gow1 0053a1e4 frames the controls are not turned with the camera
gowc::be<gowc::s32> g_cam_water_level = 0x200;  // @gow1 0052b5cc under water: the muffled level of pairs 0, 3..5
gowc::be<gowc::s32> g_cam_water_level2 = -1524;  // @gow1 0052b5d0 ... their second value
gowc::be<gowc::s32> g_cam_water_level1 = 0x300;  // @gow1 0052b5d4 ... pair 1's level
gowc::be<gowc::f32> g_cam_water_time = 0.2f;   // @gow1 0052b5d8 ... the time it takes
// not decompiled yet
extern gowc::bep<void> g_00563984;   // the collision world
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a690;   // the CameraFilter template
}

namespace gowc::render {
struct View;
void view_add_camera(View* v, engine::Camera* cam, u32 priority);   // 0x1a200c game_view.cpp
void view_remove_camera(View* v, engine::Camera* cam);               // 0x1a2390 game_view.cpp
void mat4_mul(engine::Mat4* out, const engine::Mat4* a, const engine::Mat4* b);   // 0x1cbe10 view.cpp
}

namespace gowc::game {
void cam_mode_from_def(CamMode* m, const u8* def);                     // 0x5cf2c camera_mode_b.cpp
void cam_focus_turn(f32 fade, u8* cam, engine::Mat4* m, be<f32>* fov);  // 0x53010 hero_camera_b.cpp
void cam_viewer_frame(u8* cam);   // 0x5595c hero_camera_b.cpp (B): state 2's frame
void cam_free_frame(u8* cam);     // 0x550d4 hero_camera_b.cpp (B): state 3's frame

namespace {

template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

constexpr u32 kModeSize = 0x164;
constexpr u32 kModes = 0x178;   // the ring of 4
constexpr u32 kHead = 0x708, kTail = 0x70c;

const char* const kModeNames[3] = {"Follow", "Swimming", "Flying"};   // 0x4d03ac

u8* mode_at(u8* cam, s32 i) { return cam + kModes + u32(i) * kModeSize; }
s32 ring_next(s32 i) { return (i + 1) % 4; }

}  // namespace

// @gow1 0005aab8 @gow1 0005b480 @gow1 0005b47c (0x5b480 / 0x5b47c: tail-call thunks)  a camera mode back to its start (identity matrix, no definition); its first 0x80 bytes are
// kept at +0xe4 before the last fields are set
void cam_mode_reset(u8* m) {
    auto f = [&](u32 off) -> be<f32>& { return at<be<f32>>(m, off); };
    for (u32 i = 0; i < 16; ++i) f(4 * i) = (i % 5 == 0) ? 1.0f : 0.0f;
    at<be<u32>>(m, 0x40) = 0u;
    at<be<u32>>(m, 0x44) = 0u;
    f(0x48) = -1.0f;
    f(0x4c) = -1.0f;
    f(0x50) = -1.0f;
    m[0x54] = 0;
    for (u32 o = 0x64; o <= 0x70; o += 4) f(o) = 0.0f;
    f(0x74) = -90.0f;
    f(0x84) = 200.0f;
    f(0x78) = 0.0f;
    f(0xc4) = 0.0f;
    f(0x80) = 0.0f;
    f(0x7c) = 0.0f;
    f(0x88) = 0.0f;
    for (u32 o = 0x94; o <= 0xc0; o += 4) f(o) = 0.0f;
    for (u32 o = 0xcc; o <= 0xd8; o += 4) f(o) = 0.0f;
    std::memmove(m + 0xe4, m, 0x80);
    f(0x15c) = -1.0f;
    f(0x60) = 0.0f;
    at<be<u32>>(m, 0x58) = 0u;
    f(0xdc) = 0.0f;
    f(0x5c) = 0.0f;
}

// @gow1 0005b484  a mode let go: its definition's instance (when it played one) stops its animations
void cam_mode_release(u8* m) {
    if (m[0x54] && at<be<u32>>(m, 0x40))
        engine::instance_deactivate_anims(ptr<engine::Instance>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(m, 0x40))), 0x18))));
    cam_mode_reset(m);
}

// @gow1 00051088 @gow1 00051998  the shake state (+0x8b4): all 0, its +0x1c 1
void cam_shake_init(u8* s) {
    for (u32 o = 0; o <= 0x14; o += 4) at<be<f32>>(s, o) = 0.0f;
    at<be<u32>>(s, 0x18) = 0u;
    at<be<u32>>(s, 0x20) = 0u;
    at<be<f32>>(s, 0x1c) = 1.0f;
}

// @gow1 000518c4  the "Follow", "Swimming" and "Flying" instances' class 9 objects
void cam_modes_find() {
    for (int i = 0; i < 3; ++i) {
        // 0x15d63c: the named definition made an instance (class 1 create + activate)
        engine::ObjClass* c1 = g_006cffd0[1].get();
        auto* def = static_cast<const engine::ObjDef*>(engine::find_named(kModeNames[i]));
        engine::ObjHdr* in = c1->vt->create(c1, def);
        c1->vt->activate(c1, in);
        const u32 link = at<be<u32>>(in, 0xb8 + 4 * u32(g_00698648[9]));
        g_cam_mode_objs[i] = link ? ptr<u8>(link - 0x14) : nullptr;
    }
}

// @gow1 00051594  the hero's camera point: the world position of the joint the hero instance's
// class 15 part names (its +0xe8 -> +0 -> +0x34)
void cam_hero_point(be<f32>* out) {
    u8* p = ptr<u8>(u32(g_player_obj));
    u8* creature = ptr<u8>(u32(at<be<u32>>(p, 4)));
    u8* in = ptr<u8>(u32(at<be<u32>>(creature, 4)));
    auto* m = ptr<engine::Model>(u32(at<be<u32>>(in, 0xfc)));
    const u32 link = at<be<u32>>(in, 0xb8 + 4 * u32(g_00698648[15]));
    u8* part = link ? ptr<u8>(link - 0x14) : nullptr;   // the instance's class 15 part
    u8* look = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(part, 0xe8))), 0)));
    const u32 joint = at<be<u32>>(look, 0x34);
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    const be<f32>* row = m->world_joints.get()[joint].m + 12;
    for (int i = 0; i < 4; ++i) out[i] = f32(row[i]);
}

// the camera volumes the hero's point is in this frame (0x53a0a8; filled by the hit callbacks)
struct CamVolumes {
    be<s32> count;      // 0x00
    be<u32> ids[32];    // 0x04 the volume objects (their +0x1c: the definition)
    be<u32> names[32];  // 0x84 their names
};
GOWC_SIZE(CamVolumes, 0x104);
CamVolumes g_cam_volumes;   // @gow1 0053a0a8 @gow2-twin 00576b68

// @gow1 00050f8c  a volume added to this frame's list (once)
void cam_volume_add(const char* name, u32 id) {
    CamVolumes& v = g_cam_volumes;
    for (s32 i = 0; i < s32(v.count); ++i)
        if (u32(v.ids[i]) == id) return;
    const s32 n = v.count;
    v.ids[n] = id;
    v.names[n] = addr_of(name);
    v.count = n + 1;
}

char g_cam_volume_name[0x20];   // @gow1 0053a1b8 (g_cam_volumes + 0x110) "RCM_<name>"

// @gow1 000517b0  a camera volume named by a script ("RCM_" added when missing) added; with `cut` the
// camera cuts to it (its +0x75d)
void cam_volume_select(const char* name, u32 cut) {
    char* full = g_cam_volume_name;
    if (sdk::strnicmp(name, "RCM_", 4) == 0) {
        std::strncpy(full, name, 0x1f);
    } else {
        std::memcpy(full, "RCM_", 5);
        std::strncpy(full + 4, name, 0x1b);
    }
    full[0x1f] = 0;
    void* found = engine::find_named(full);
    if (!found) return;
    cam_volume_add(full + 4, addr_of(found));
    if (cut == 1) at<u8>(ptr<u8>(u32(g_hero_cam)), 0x75d) = 1;
}

// @gow1 00050ff0 @gow2-twin 00056604  the hero camera's viewport told whether something covers it (its +0x3a8: 0 or 1)
void hero_cam_viewport_flag(u32 on) {
    u8* cam = ptr<u8>(u32(g_hero_cam));
    if (!cam || !u32(at<be<u32>>(cam, 8))) return;
    u8* vp = ptr<u8>(u32(at<be<u32>>(cam, 0xc)));
    if (!vp) return;
    at<be<u32>>(vp, 0x3a8) = on ? 1u : 0u;
}

// @gow1 00051970  the camera's last volume name
const char* hero_cam_last_volume_name() { return ptr<const char>(u32(g_hero_cam) + 0x7c0); }
// @gow1 00051984  the camera's volume name
const char* hero_cam_volume_name() { return ptr<const char>(u32(g_hero_cam) + 0x7a8); }

// @gow1 0005103c @gow2-twin 00017760  the camera volumes looked up (or not) at the hero's point
void hero_cam_set_volumes(u32 on) { g_cam_volumes_on = on; }

// @gow1 00051048 @gow2-twin 0005afac @gow2-twin 000722c0 @gow2-twin 000722c4  (empty)
void hero_cam_nop() {}

// @gow1 0005104c  the hero camera's fade target (+0x754)
void hero_cam_set_fade(f32 v) {
    if (u8* cam = ptr<u8>(u32(g_hero_cam))) at<be<f32>>(cam, 0x754) = v;
}

// @gow1 00051068  the hero camera's fade set at once (+0x754 and +0x750)
void hero_cam_set_fade_now(f32 v) {
    if (u8* cam = ptr<u8>(u32(g_hero_cam))) {
        at<be<f32>>(cam, 0x754) = v;
        at<be<f32>>(cam, 0x750) = v;
    }
}

// @gow1 00050e84  the hero's state as camera-definition bits: 1 in a group whose +0x1a0 is set; the
// creature's +0x160 flags 3: 2, 0x400: 4, 0x30: 8, 0x40: 0x10, 0x380: 0x20, 4: 0x40, 8: 0x80
u32 cam_hero_state() {
    u8* creature = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(g_player_obj)), 4)));
    u8* link = static_cast<u8*>(engine::vcall<void*>(creature, 15));
    u32 r = 0;
    if (u8* g = ptr<u8>(u32(at<be<u32>>(link, 0xc)))) r = g[0x1a0] != 0 ? 1u : 0u;
    const u32 f = at<be<u32>>(creature, 0x160);
    if (f & 3) r |= 2;
    if (f & 0x400) r |= 4;
    if (f & 0x30) r |= 8;
    if (f & 0x40) r |= 0x10;
    if (f & 0x380) r |= 0x20;
    if (f & 4) r |= 0x40;
    if (f & 8) r |= 0x80;
    return r;
}

// the level object a hit shape belongs to (+0x28; its header at +4) made the current level of its class
void shape_level_enter(u32 level) {
    auto* h = ptr<engine::ObjHdr>(level + 4);
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->slot_40(c, h);
}
void world_level_leave() {
    engine::ObjClass* world = g_006cffd0[27].get();
    world->vt->slot_44(world);
}

// @gow1 000526d0  the point query's report: a hit volume (the hit's material names it) found in the hit
// shape's level and added (past its 4-character prefix); keeps looking
s32 cam_volume_hit_report() {
    engine::CollHit& hit = engine::g_coll_hit;
    if (const u32 level = hit.group) {
        const u32 name = hit.material;
        shape_level_enter(level);
        void* found = engine::find_named(ptr<const char>(name));
        world_level_leave();
        if (found) cam_volume_add(ptr<const char>(name + 4), addr_of(found));
    }
    return engine::kCollContinue;
}

// @gow1 0005207c  the segment query's filter: a type-6 zone of a level shape names a volume "RCM_<name>"
// (the name 24 bytes; tried again with each 16-bit pair of it byte-swapped when not found); one found is
// added. Always 0 (the zone is not tested further).
u32 cam_volume_zone_filter(u32 shape, u32 type, u32, be<u32>* cursor) {
    if (type != 6 || u32(at<be<u32>>(ptr<u8>(shape), 0x28)) == 0) return 0;
    char name[0x18] = {};
    std::memcpy(name, ptr<const char>(u32(*cursor)), sizeof(name));
    char full[0x18 + 8];
    std::sprintf(full, "RCM_%s", name);
    shape_level_enter(at<be<u32>>(ptr<u8>(shape), 0x28));
    void* found = engine::find_named(full);
    if (!found) {
        for (u32 i = 0; i < sizeof(name); i += 2) {
            const char t = name[i];
            name[i] = name[i + 1];
            name[i + 1] = t;
        }
        std::sprintf(full, "RCM_%s", name);
        found = engine::find_named(full);
        world_level_leave();
        if (!found) return 0;
    } else {
        world_level_leave();
    }
    cam_volume_add(name, addr_of(found));
    return 0;
}

// @gow1 000527ac  the camera volume for the point p: (while g_cam_volumes_on is set) the volumes at p, and those
// crossed since the last point, collected; the active list (+0x7d8 count, +0x7dc) keeps the ones still hit
// and adds the new ones; of those whose definition (+0x1c) allows the hero's state (+0x14), the highest
// priority (+0x5c, a later one wins a tie) is picked, unless one names the current definition as sticky.
// A new pick sets *blend (the definition's +0x58, or the +0x18 of its entry naming the current one) and the
// names (+0x7c0 the last, +0x7a8 the new). Returns the picked volume (else the current one, +0x85c).
u8* cam_volume_at(u8* cam, const engine::Vec4& p, be<u32>* blend) {
    CamVolumes& v = g_cam_volumes;
    auto* last = reinterpret_cast<be<f32>*>(cam + 0x730);
    if (g_cam_volumes_on) {
        u8* world = static_cast<u8*>(g_00563984.get());
        engine::CollQuery& q = engine::g_coll_query;
        at<be<u32>>(world, 0x1054) = u32(at<be<u32>>(world, 0x1040));
        q._10[5] = 0u;
        q._00 = 0u;
        q.mask = 0u;
        q.flags = 0u;
        for (int i = 0; i < 5; ++i) q._10[i] = 0u;
        q.report = cam_volume_hit_report;
        engine::level_hit_point(static_cast<engine::ObjClass*>(g_00563984.get()), p);
        at<be<u32>>(world, 0x1054) = u32(at<be<u32>>(world, 0x103c));
        const f32 x = p.x, y = p.y, z = p.z, w = p.w;
        if (u32(at<be<u32>>(cam, 0x7a4)) &&
            (f32(last[0]) != x || f32(last[1]) != y || f32(last[2]) != z || f32(last[3]) != w)) {
            for (int i = 0; i < 6; ++i) q._10[i] = 0u;
            q._10[3] = bfn<u32(u32, u32, u32, be<u32>*)>::to_addr(cam_volume_zone_filter);
            q.flags = 4u;
            q._00 = 0u;
            q.mask = 0u;
            q.report = nullptr;
            f32 dy = y - f32(last[1]), dx = x - f32(last[0]), dz = z - f32(last[2]);
            const f32 len = std::sqrt(dz * dz + dx * dx + dy * dy);
            if (len != 0.0f) {
                const f32 k = 1.0f / len;
                dz *= k;
                dx *= k;
                dy *= k;
            }
            constexpr f32 e = 0.01f;   // 0x4fb854
            const f32 dw = (w - f32(last[3])) * e;
            engine::Vec4 a, b;
            a.x = f32(last[0]) - dx * e;
            a.y = f32(last[1]) - dy * e;
            a.z = f32(last[2]) - dz * e;
            a.w = f32(last[3]) - dw;
            b.x = dx * e + x;
            b.y = y + dy * e;
            b.z = z + dz * e;
            b.w = w + dw;
            engine::level_hit_segment(static_cast<engine::ObjClass*>(g_00563984.get()), a, b);
        }
        last[3] = w;
        last[0] = x;
        last[1] = y;
        last[2] = z;
        at<be<u32>>(cam, 0x7a4) = 1u;
        const s32 forced = at<be<s32>>(cam, 0x860);
        if (forced >= 0) {
            cam_volume_add(kModeNames[forced], addr_of(g_cam_mode_objs[forced].get()));
            at<be<s32>>(cam, 0x860) = -1;
        }
    }
    auto& n = at<be<s32>>(cam, 0x7d8);
    auto* active = reinterpret_cast<be<u32>*>(cam + 0x7dc);
    // the active volumes no longer hit dropped (a negative count keeps them all)
    for (s32 j = 0; j < s32(n); ++j) {
        const s32 c = v.count;
        if (c < 0) continue;
        bool hit = false;
        for (s32 i = 0; i < c && !hit; ++i) hit = u32(v.ids[i]) == u32(active[j]);
        if (hit) continue;
        n = s32(n) - 1;
        for (s32 k = j; k < s32(n); ++k) active[k] = u32(active[k + 1]);
        --j;
    }
    // the new ones added
    for (s32 i = 0; i < s32(v.count); ++i) {
        bool known = false;
        for (s32 j = 0; j < s32(n) && !known; ++j) known = u32(active[j]) == u32(v.ids[i]);
        if (!known) {
            active[s32(n)] = u32(v.ids[i]);
            n = s32(n) + 1;
        }
    }
    u32 cur = at<be<u32>>(cam, 0x85c);
    const u32 state = cam_hero_state();
    const char* cur_name = reinterpret_cast<const char*>(cam + 0x7a8);
    if (s32(n) > 0) {
        s32 best = -1;
        s32 best_pri = INT32_MIN;
        for (s32 k = 0; k < s32(n); ++k) {
            u8* d = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(active[k])), 0x1c)));
            if (!(state & u32(at<be<u32>>(d, 0x14)))) continue;
            const s32 pri = at<be<s32>>(d, 0x5c);
            const s32 cnt = at<be<s32>>(d, 0x6c);
            u8* e = ptr<u8>(u32(at<be<u32>>(d, 0x70)));
            bool sticky = false;
            for (s32 t = 0; t < cnt; ++t, e += 0x20) {
                if (sdk::stricmp(reinterpret_cast<const char*>(e), cur_name) != 0) continue;
                if (u32(at<be<u32>>(e, 0x1c))) {
                    sticky = true;
                    if (pri == best_pri) {
                        const u32 tmp = active[k];
                        active[k] = u32(active[best]);
                        active[best] = tmp;
                        best = k;
                    }
                }
                break;
            }
            if (sticky) continue;
            if (best_pri <= pri) {
                best = k;
                best_pri = pri;
            }
        }
        if (best >= 0 && s32(v.count) > 0) {
            const u32 obj = active[best];
            s32 idx = 0;
            while (idx < s32(v.count) && u32(v.ids[idx]) != obj) ++idx;
            if (idx < s32(v.count) && cur != obj) {
                u8* d = ptr<u8>(u32(at<be<u32>>(ptr<u8>(obj), 0x1c)));
                *blend = u32(at<be<u32>>(d, 0x58));
                const s32 cnt = at<be<s32>>(d, 0x6c);
                u8* e = ptr<u8>(u32(at<be<u32>>(d, 0x70)));
                for (s32 t = 0; t < cnt; ++t, e += 0x20)
                    if (sdk::stricmp(reinterpret_cast<const char*>(e), cur_name) == 0) {
                        *blend = u32(at<be<u32>>(e, 0x18));
                        break;
                    }
                std::strcpy(reinterpret_cast<char*>(cam + 0x7c0), cur_name);
                std::strcpy(reinterpret_cast<char*>(cam + 0x7a8), ptr<const char>(u32(v.names[idx])));
                cur = obj;
            }
        }
    }
    v.count = 0;
    return ptr<u8>(cur);
}

// @gow1 0005d2ac  a mode started for the volume def (its definition +0x1c), from the previous mode (copied
// when given) over `blend`: the definition's filter (+0x50 in the CameraFilter template) taken, the live
// half (+0x64..0xe3) kept at +0xe4; a definition with flag 0x1000 restarts the volume's animation
void cam_mode_start(u8* m, u8* def, u8* prev, f32 blend) {
    if (prev) std::memcpy(m, prev, kModeSize);
    u8* d = ptr<u8>(u32(at<be<u32>>(def, 0x1c)));
    at<bep<u8>>(m, 0x40) = def;
    m[0x54] = 0;
    at<be<f32>>(m, 0x4c) = blend;
    at<be<u32>>(m, 0xc4) = 0u;
    at<be<f32>>(m, 0x50) = -1.0f;
    const u32 v = at<be<u32>>(d, 0x74);
    if (u32(at<be<u32>>(m, 0x44)) != v) {
        at<be<u32>>(m, 0x44) = v;
        at<be<f32>>(m, 0x48) = -1.0f;
    }
    at<be<u32>>(m, 0xc8) = u32(at<be<u32>>(d, 0x48));
    u8* t = reinterpret_cast<u8*>(
        vfs::template_instance(g_0053a690.get(), u16(u32(at<be<u32>>(d, 0x50))), true));
    std::memcpy(m + 0x94, t + 0x14, 0x30);
    std::memcpy(m + 0xcc, t + 0x44, 0xc);
    std::memmove(m + 0xe4, m + 0x64, 0x80);
    at<be<u32>>(m, 0xdc) = 0u;
    at<be<f32>>(m, 0x15c) = -1.0f;
    if (u32(at<be<u32>>(def, 0x104)) && (u32(at<be<u32>>(d, 0x14)) & 0x1000)) {
        engine::Obj* a = engine::camera_owner_anim(reinterpret_cast<engine::Obj*>(def));
        if (!(u16(a->state) & 4)) {
            engine::anim_player_restart(engine::camera_owner_anim(reinterpret_cast<engine::Obj*>(def)));
            engine::instance_activate_anims(ptr<engine::Instance>(u32(at<be<u32>>(def, 0x18))));
            m[0x54] = 1;
        }
    }
    cam_mode_frame(reinterpret_cast<CamMode*>(m), 0);
}

// @gow1 00051670  a new mode at the ring's head for the definition (the oldest dropped when all 4 are used),
// blended in from the current one over `blend`; the instance's script told (0x40d)
void cam_mode_push(u8* cam, u8* def, f32 blend) {
    const s32 head = at<be<s32>>(cam, kHead);
    const s32 next = ring_next(head);
    const s32 tail = at<be<s32>>(cam, kTail);
    if (next == tail) {
        cam_mode_release(mode_at(cam, next));
        at<be<s32>>(cam, kTail) = ring_next(s32(at<be<s32>>(cam, kTail)));
    } else if (tail < 0) {
        at<be<s32>>(cam, kTail) = next;
    }
    cam_mode_start(mode_at(cam, next), def, head >= 0 ? mode_at(cam, head) : nullptr, blend);
    at<bep<u8>>(cam, 0x50) = def;
    at<be<s32>>(cam, kHead) = next;
    u8* d = ptr<u8>(u32(at<be<u32>>(def, 0x1c)));
    script_event_post(0x40d, addr_of(d + 0x7c), 0, 0, nullptr);
}

// @gow1 00053470  the camera reset to a camera record (its name at +0, its level's name at +0x18, a word at
// +0xb0; the definition is "RCM_<name>", found with its level entered; null: the definition at the hero's
// point): "Follow" when not found. The modes dropped, the template reset and copied to every slot.
void hero_cam_reset(u8* cam, const char* name) {
    at<be<f32>>(cam, 0x750) = 0.0f;
    at<be<u32>>(cam, 0x174) = 0u;
    at<be<u32>>(cam, 0x7d8) = 0u;
    at<be<u32>>(cam, 0x7a4) = 0u;
    at<be<f32>>(cam, 0x754) = 0.0f;
    cam[0x75c] = 0;
    cam[0x75d] = 0;
    at<be<f32>>(cam, 0x7a0) = 0.0f;
    at<be<f32>>(cam, 0x740) = 0.0f;
    at<be<f32>>(cam, 0x74c) = 0.0f;
    at<be<f32>>(cam, 0x744) = 1.0f;
    at<be<f32>>(cam, 0x748) = 0.0f;
    be<f32> pt[4];
    cam_hero_point(pt);
    std::memcpy(cam + 0x720, pt, sizeof pt);
    std::memcpy(cam + 0x730, pt, sizeof pt);
    const s32 head = at<be<s32>>(cam, kHead);
    if (head >= 0) {
        s32 i = at<be<s32>>(cam, kTail);
        s32 n = head - i + 1;
        if (n <= 0) n += 4;
        for (; n > 0; --n) {
            cam_mode_release(mode_at(cam, i));
            i = ring_next(i);
        }
    }
    cam_mode_reset(cam + 0x10);
    for (s32 i = 0; i < 4; ++i) std::memcpy(mode_at(cam, i), cam + 0x10, kModeSize);
    at<be<s32>>(cam, kHead) = -1;
    at<be<s32>>(cam, kTail) = -1;
    at<be<u32>>(cam, 0x85c) = 0u;
    if (!name) {
        std::memcpy(cam + 0x7a8, "default", 8);
        be<u32> blend;
        u8* def = cam_volume_at(cam, *reinterpret_cast<const engine::Vec4*>(cam + 0x720), &blend);
        cam_mode_push(cam, def ? def : g_cam_mode_objs[0].get(), 0.0f);
        g_cam_volumes_on = 1u;
    } else {
        char rcm[0x20];
        std::memcpy(rcm, "RCM_", 5);
        std::strncpy(rcm + 4, name, 0x1b);
        rcm[0x1f] = 0;
        std::strcpy(reinterpret_cast<char*>(cam + 0x7a8), name);
        // the current world level's class: its definition's level entered while the definition is found
        engine::ObjClass* c27 = g_006cffd0[27].get();
        u8* cls = reinterpret_cast<u8*>(c27);
        const u32 idx = at<be<u32>>(cls, 0x44);
        u8* entry = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(cls, 0x24)) + idx * 12), 0)));
        const u32 lw = at<be<u32>>(entry, 4 * u32(at<be<u32>>(cls, 0xd4)));
        auto* lc = lw ? ptr<engine::LevelClass>(lw - 4) : nullptr;
        u8* level = reinterpret_cast<u8*>(engine::level_class_find(lc, name + 0x18));
        engine::ObjHdr* lh = reinterpret_cast<engine::ObjHdr*>(level + 4);
        engine::ObjClass* lcls = g_006cffd0[engine::obj_class(u32(lh->id))].get();   // the id's low half (level +6)
        lcls->vt->slot_40(lcls, lh);
        void* def = engine::find_named(rcm);
        cam_mode_push(cam, def ? static_cast<u8*>(def) : g_cam_mode_objs[0].get(), 0.0f);
        c27->vt->slot_44(c27);
        g_cam_volumes_on = u32(at<be<u32>>(const_cast<char*>(name), 0xb0));
        cam_mode_from_def(reinterpret_cast<CamMode*>(mode_at(cam, at<be<s32>>(cam, kHead))), reinterpret_cast<const u8*>(name));
    }
    cam[0] = 1;
    at<be<u32>>(cam, 0x7a4) = 0u;
}

// @gow1 00053f5c @gow1 000541e0  the hero camera for the hero handle o: the modes reset, the game camera made under the
// handle's instance and put on "The_Viewport" (priority 0x200); then reset to the default definition
void hero_cam_construct(u8* c, engine::C4Obj* o) {
    at<be<u32>>(c, 0xc) = 0u;
    at<be<u32>>(c, 8) = 0u;
    cam_mode_reset(c + 0x10);
    for (s32 i = 0; i < 4; ++i) cam_mode_reset(mode_at(c, i));
    at<be<f32>>(c, 0x71c) = 1.0f;
    at<be<f32>>(c, 0x718) = 0.0f;
    at<be<f32>>(c, 0x714) = 0.0f;
    at<be<f32>>(c, 0x710) = 0.0f;
    at<be<u32>>(c, 0x7d8) = 0u;
    at<be<u32>>(c, 0x85c) = 0u;
    at<be<s32>>(c, 0x860) = -1;
    at<be<u32>>(c, 0x864) = 0u;
    at<be<u32>>(c, 0x868) = 0u;
    at<be<u32>>(c, 0x86c) = 0u;
    at<be<s32>>(c, 0x8b0) = -1;
    cam_shake_init(c + 0x8b4);
    at<be<f32>>(c, 0x8d8) = 0.0f;
    at<be<f32>>(c, 0x8e0) = 1.0f;
    at<be<u32>>(c, 0x8dc) = 0u;
    at<be<u16>>(c, 2) = 1;
    at<be<u16>>(c, 4) = 3;
    g_hero_cam = addr_of(c);
    at<be<f32>>(c, 0x758) = 1.5f;
    cam_modes_find();
    at<be<s32>>(c, kHead) = -1;
    at<be<s32>>(c, kTail) = -1;
    at<be<u32>>(c, 0x864) = u32(at<be<u32>>(ptr<u8>(u32(g_player_obj)), 8));
    engine::Camera* cam = engine::camera_alloc();
    engine::camera_construct(cam, &engine::g_camera_def_null);
    at<bep<engine::Camera>>(c, 8) = cam;
    engine::instance_add_child(o->owner.get(), reinterpret_cast<engine::Obj*>(cam));
    engine::ObjClass* c9 = g_006cffd0[9].get();
    auto* mgr = ptr<engine::ObjClass>(c9->vt->slot_48(c9));
    mgr->vt->construct(mgr, reinterpret_cast<engine::ObjHdr*>(cam), nullptr);
    auto* ch = reinterpret_cast<engine::ObjHdr*>(cam);
    engine::ObjClass* cc = g_006cffd0[u32(ch->id) & 0xffff].get();
    cc->vt->activate(cc, ch);
    u8* vp = static_cast<u8*>(engine::find_named("The_Viewport"));
    at<bep<u8>>(c, 0xc) = vp;
    at<be<u32>>(vp, 0x3b0) = 0x45u;
    render::view_add_camera(reinterpret_cast<render::View*>(vp), cam, 0x200);
    u8* told = reinterpret_cast<bep<u8>*>(g_006cfd4c + 0xb0)->get();   // @gow1 006cfdfc
    at<bep<u8>>(c, 0x868) = told;
    if (told) at<bep<engine::Camera>>(told, 0xc) = cam;   // NB the PS3 code writes it unchecked
    std::memcpy(c + 0x7a8, "None", 5);
    hero_cam_reset(c, nullptr);
}

namespace {

// the game camera's local matrix changed: a new stamp, its projection redone (+0x100), +0xf0 cleared
void cam_local_set(engine::Camera* c, const engine::Mat4& m) {
    c->local = m;
    engine::node_touch(c);
    c->dirty = 1u;
    c->_f0 = 0u;
}

engine::Camera* game_cam(u8* cam) { return at<bep<engine::Camera>>(cam, 8).get(); }
CamMode* cur_mode(u8* cam) { return ptr<CamMode>(u32(at<be<u32>>(cam, 0x174))); }

// PC feature (no PS3 counterpart): solid-wall segment raycast for pc_camera::gameplay (issue #100: prevents
// CameraDistance > 100% and right-stick orbit nudge from pushing the camera behind level walls/ceilings/floors).
// Saves and restores g_coll_query / g_coll_hit so game physics are completely untouched.
bool gow1_cam_wall_ray(const float from[3], const float to[3], float* hit_dist) {
    auto* world = static_cast<engine::ObjClass*>(g_00563984.get());
    if (!world) return false;
    const engine::CollQuery saved_q = engine::g_coll_query;
    const engine::CollHit saved_h = engine::g_coll_hit;
    engine::CollQuery& q = engine::g_coll_query;
    q = engine::CollQuery{};
    q._00 = 0x80000000u;     // static level sheets only (ignores creatures, Kratos, triggers)
    q.mask = 0x0d330042u;    // skip water / camera / non-solid sheets (matches blood_spots.cpp)
    q.flags = 2u;            // nearest contact
    const s32 hit = engine::level_hit_segment(
        world, engine::Vec4{from[0], from[1], from[2], 1.0f}, engine::Vec4{to[0], to[1], to[2], 1.0f});
    bool blocked = false;
    if (hit != 0) {
        const float dx = f32(engine::g_coll_hit.point.x) - from[0];
        const float dy = f32(engine::g_coll_hit.point.y) - from[1];
        const float dz = f32(engine::g_coll_hit.point.z) - from[2];
        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (std::isfinite(d)) {
            *hit_dist = d;
            blocked = true;
        }
    }
    engine::g_coll_query = saved_q;
    engine::g_coll_hit = saved_h;
    return blocked;
}

engine::Camera* g_photo_cam = nullptr;   // PC feature: camera pointer active when photo mode started

}  // namespace

// PC feature (no PS3 counterpart): photo mode's camera (platform/pc_camera.h), from the playing frame while the
// world is held: The_Viewport's first camera (the hero camera's, or a script's in front of it) is flown, and given
// back as it was when photo mode ends.
void pc_photo_camera_frame() {
    auto* vp = static_cast<render::View*>(engine::find_named("The_Viewport"));
    engine::Camera* c = nullptr;
    if (vp) {
        auto* head = reinterpret_cast<render::ViewLink*>(&vp->cameras);
        render::ViewLink* first = vp->cameras.next.get();
        if (first && first != head) c = first->camera.get();
    }
    if (!c || s16(c->joint) != -1 || (g_photo_cam && g_photo_cam != c)) {
        g_photo_cam = nullptr;
        platform::pc_camera::photo_abort();
        return;
    }
    float m[16], f = f32(c->fov);
    for (int i = 0; i < 16; ++i) m[i] = f32(c->local.m[i]);
    if (!platform::pc_camera::photo_frame(m, &f)) {
        g_photo_cam = nullptr;
        return;
    }
    g_photo_cam = platform::pc_camera::photo_active() ? c : nullptr;
    engine::Mat4 pc;
    for (int i = 0; i < 16; ++i) pc.m[i] = m[i];
    cam_local_set(c, pc);
    c->fov = f;
    c->dirty = 1u;
}

// @gow1 00051158  under water (the followed definition's flag 0x8000) the sound is muffled over 0.2 s
// (0x52b5d8, +0x7a0 the time in), and back out of it: the 16 sound pairs' levels lerp from 0x400 to
// 0x200 (pairs 0, 3..5, 0x52b5cc) / 0x300 (pair 1, 0x52b5d4), pairs 0, 3..5 and 10 their second value
// to -1524 (0x52b5d0)
void cam_water_sound(u8* cam) {
    const f32 dur = g_cam_water_time;
    f32 t = at<be<f32>>(cam, 0x7a0);
    t = (u32(g_cam_follow_flags) & 0x8000) ? t + f32(g_0052b750) : t - f32(g_0052b750);
    at<be<f32>>(cam, 0x7a0) = t;
    if (!(t > 0.0f)) t = 0.0f;
    if (!(t < dur)) t = dur;
    at<be<f32>>(cam, 0x7a0) = t;
    const f32 k = t / f32(g_cam_water_time);
    const s32 low = s32(k * f32(s32(g_cam_water_level2)));
    engine::sound_pairs_set(0x39, u32(s32(k * f32(s32(g_cam_water_level) - 0x400)) + 0x400), u32(low));
    engine::sound_pairs_set(2, u32(s32(k * f32(s32(g_cam_water_level1) - 0x400)) + 0x400), 0);
    engine::sound_pairs_set(0x400, 0x400, u32(low));
}

// @gow1 00051300  the ring's frame: each mode's blend clock runs on (to its blend time; the template's
// last +0x78 -2); the modes before the newest fully blended one are let go; then each mode's frame, each
// blended over the one before into the template (+0x10), and +0x174 the result (the template's look made
// its matrix when more than one mode is live)
void cam_modes_frame(u8* cam) {
    f32 frac[4] = {};
    auto* tmpl = reinterpret_cast<CamMode*>(cam + 0x10);
    tmpl->last._78 = -2.0f;
    s32 tail = at<be<s32>>(cam, kTail);
    s32 head = at<be<s32>>(cam, kHead);
    s32 n = head - tail + 1;
    if (n <= 0) n += 4;
    s32 done = tail;
    for (s32 i = tail; n > 0; --n) {
        auto* m = reinterpret_cast<CamMode*>(mode_at(cam, i));
        f32 bt = 0.0f;
        if (!(f32(m->blend_t) < 0.0f)) bt = f32(m->blend_t) + f32(g_0052b750);
        m->blend_t = bt;
        const f32 b = m->blend;
        if (bt >= b) {
            done = i;
            m->blend_t = b;
        } else {
            frac[i] = bt / b;
        }
        i = (i + 1) % 4;
    }
    tail = at<be<s32>>(cam, kTail);
    if (tail != done) {
        s32 d = done - tail;
        if (d < 0) d += 4;
        for (s32 i = tail; d != 0; --d) {
            cam_mode_release(mode_at(cam, i));
            i = (i + 1) % 4;
        }
        at<be<s32>>(cam, kTail) = done;
        tail = done;
    }
    head = at<be<s32>>(cam, kHead);
    n = head - tail + 1;
    if (n <= 0) n += 4;
    at<be<u32>>(cam, 0x174) = 0u;
    for (s32 i = tail; n != 0; --n) {
        auto* m = reinterpret_cast<CamMode*>(mode_at(cam, i));
        cam_mode_frame(m, cam[0x75c]);
        if (CamMode* cur = cur_mode(cam)) {
            cam_mode_blend(frac[i], cur, m, tmpl);
            at<be<u32>>(cam, 0x174) = addr_of(tmpl);
        } else {
            at<be<u32>>(cam, 0x174) = addr_of(m);
        }
        i = (i + 1) % 4;
    }
    if (s32(at<be<s32>>(cam, kHead)) != s32(at<be<s32>>(cam, kTail))) cam_look_to_mat(&tmpl->xform, &tmpl->look);
}

// @gow1 00052e74  the volume the hero's point is in (+0x720, +0x85c; state 0: "Follow" at once): a new one
// is pushed, the controls turned with the change unless held (0x53a1e4 frames) or the game var says not
void cam_volume_update(u8* cam) {
    be<f32> p[4];
    cam_hero_point(p);
    std::memcpy(cam + 0x720, p, sizeof p);
    be<u32> blend_bits;
    u8* v = cam_volume_at(cam, *reinterpret_cast<const engine::Vec4*>(cam + 0x720), &blend_bits);
    at<be<u32>>(cam, 0x85c) = addr_of(v);
    f32 blend = std::bit_cast<f32>(u32(blend_bits));
    if (u16(at<be<u16>>(cam, 2)) == 0) {
        blend = 0.0f;
        v = g_cam_mode_objs[0].get();
    }
    if (v) {
        CamMode* cur = cur_mode(cam);
        if (!cur || addr_of(cur->volume.get()) != addr_of(v)) {
            if (!s32(g_cam_controls_hold) && !game_var0()) {
                u8* js = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(g_player_obj)), 8)));
                player_control_tween(js, blend, cam[0x75d] ? reinterpret_cast<const engine::Mat4*>(cam + 0x760) : nullptr);
                cam[0x75d] = 0;
            }
            cam_mode_push(cam, v, blend);
        }
    }
    if (s32(g_cam_controls_hold)) g_cam_controls_hold = s32(g_cam_controls_hold) - 1;
}

// @gow1 000533c8  the game camera's local matrix kept (+0x870) for the next frame's start (+0x86c set)
void cam_keep_local(u8* cam) {
    at<be<u32>>(cam, 0x86c) = 1u;
    std::memcpy(cam + 0x870, &game_cam(cam)->local, sizeof(engine::Mat4));
}

// @gow1 00054fc8  the game camera's local matrix put back (when one was kept: the shake undone)
void cam_restore_local(u8* cam) {
    if (!u32(at<be<u32>>(cam, 0x86c))) return;
    at<be<u32>>(cam, 0x86c) = 0u;
    cam_local_set(game_cam(cam), *reinterpret_cast<const engine::Mat4*>(cam + 0x870));
}

// @gow1 00054464 @gow1-inline 000549a0  the follow camera's frame: the targets and focus, the volume (first when +0x75d asks),
// the ring; the right stick turns a free look (the definition's pitch / yaw modes other than 0 and 4,
// not in state 1 or input mode 3) kept as a quaternion (+0x710) eased 0.1 a frame; the game camera is
// that turn on the modes' matrix and their fov; the focus's fade (+0x750 eased to +0x754, which is reset)
// points it at the focus (flag 0x2000); the listener (+0x868) sits reach * 16 towards the camera from the
// point looked at
void cam_follow_frame(u8* cam) {
    cam_targets_frame();
    if (cam[0x75d]) cam_volume_update(cam);
    auto* head = reinterpret_cast<CamMode*>(mode_at(cam, at<be<s32>>(cam, kHead)));
    const engine::CameraParams& prm = cam_params(head->volume.get());
    g_cam_follow_flags_last = u32(g_cam_follow_flags);
    g_cam_follow_flags = u32(prm.flags);
    cam_modes_frame(cam);
    engine::Mat4 rot;
    for (int i = 0; i < 16; ++i) rot.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    if (u16(at<be<u16>>(cam, 2)) != 1 && u16(at<be<u16>>(cam, 4)) != 3) {
        constexpr f32 kTurn = -0.523598671f;   // 0x4fb880 (-30 degrees)
        const s16 pm = s16(prm.pitch_mode), ym = s16(prm.yaw_mode);
        if (pm != 0 && pm != 4) engine::mat_rotate_x(&rot, at<be<f32>>(g_006d0754, 0x74) * kTurn);
        if (ym != 0 && ym != 4) engine::mat_rotate_y(&rot, at<be<f32>>(g_006d0754, 0x70) * kTurn);
    }
    be<f32> q[4];
    math::mat3_to_quat(q, rot.m);
    auto* turn = reinterpret_cast<be<f32>*>(cam + 0x710);
    be<f32> qs[4];
    math::quat_slerp(engine::pc_ease(0.1f), 0.0f, qs, turn, q);   // (PC: a tenth a 60 Hz frame)
    const f32 x = qs[0], y = qs[1], z = qs[2], w = qs[3];
    turn[2] = z;
    turn[3] = w;
    turn[0] = x;
    turn[1] = y;
    {
        const f32 x2 = x + x, y2 = y + y, z2 = z + z;
        const f32 xx = x * x2, yy = y * y2, zz = z * z2;
        const f32 xw = x2 * w, zw = z2 * w, yw = y2 * w;
        const f32 xz = x * z2, xy = x * y2, yz = y * z2;
        rot.m[8] = xz + yw;
        rot.m[4] = xy - zw;
        rot.m[9] = yz - xw;
        rot.m[1] = zw + xy;
        rot.m[2] = xz - yw;
        rot.m[6] = yz + xw;
        rot.m[0] = 1.0f - (zz + yy);
        rot.m[10] = 1.0f - (yy + xx);
        rot.m[5] = 1.0f - (zz + xx);
        rot.m[11] = 0.0f;
        rot.m[3] = 0.0f;
        rot.m[7] = 0.0f;
    }
    CamMode* cur = cur_mode(cam);
    engine::Mat4 out;
    render::mat4_mul(&out, &rot, &cur->xform);
    be<f32> fov = cur->look.fov;
    const f32 fade = (f32(at<be<f32>>(cam, 0x754)) - f32(at<be<f32>>(cam, 0x750))) * 0.1f + f32(at<be<f32>>(cam, 0x750));
    at<be<f32>>(cam, 0x750) = fade;
    bool focused = false;
    if (fade > 0.01f && (u32(prm.flags) & 0x2000)) {
        focused = true;
        cam_focus_turn(fade, cam, &out, &fov);
    }
    at<be<f32>>(cam, 0x754) = 0.0f;
    engine::Camera* gc = game_cam(cam);
    {
        // PC feature (no PS3 counterpart): the camera options - field of view, distance (clamped against level walls),
        // nudge, the debug free camera (platform/pc_camera.h; all off: nothing changes). Yields to exact PS3 framing
        // (weight = 0) during cutscenes / QTEs (controls locked), scripted focus pans, animated fly-in cameras, or
        // when a higher-priority script camera owns The_Viewport. The listener below keeps the PS3's matrix.
        bool yield_ps3 = game_var0() != 0 || focused;
        if (!yield_ps3 && cur->anim != 0 && cur->volume) {
            if (engine::Obj* a = engine::camera_owner_anim(reinterpret_cast<engine::Obj*>(cur->volume.get()))) {
                const f32 alen = engine::anim_player_length(a);
                if (alen > 0.0f && engine::anim_player_time(a) < alen) yield_ps3 = true;
            }
        }
        if (!yield_ps3) {
            if (auto* vp = at<bep<render::View>>(cam, 0xc).get()) {
                auto* vhead = reinterpret_cast<render::ViewLink*>(&vp->cameras);
                render::ViewLink* first = vp->cameras.next.get();
                if (first && first != vhead && first->camera.get() != gc) yield_ps3 = true;
            }
        }
        float m[16], f = f32(fov);
        for (int i = 0; i < 16; ++i) m[i] = f32(out.m[i]);
        const float focus[3] = {f32(cur->look.point[0]), f32(cur->look.point[1]), f32(cur->look.point[2])};
        if (platform::pc_camera::gameplay(m, &f, focus, yield_ps3 ? 0.0f : 1.0f, gow1_cam_wall_ray)) {
            engine::Mat4 pc;
            for (int i = 0; i < 16; ++i) pc.m[i] = m[i];
            cam_local_set(gc, pc);
            fov = f;
        } else {
            cam_local_set(gc, out);
        }
    }
    gc->fov = f32(fov);
    gc->dirty = 1u;
    // the flashing light level's CameraFilter instance (else the followed definition's own, +0x50); the
    // PS3 then hands its fields to 0x19ae9c, which is empty
    if (s32(at<be<s32>>(cam, 0x8b0)) < 0) {
        const u8* d = reinterpret_cast<const u8*>(cur->volume->def.get());
        vfs::template_instance(g_0053a690.get(), u16(u32(at<be<u32>>(const_cast<u8*>(d), 0x50))), true);
    } else {
        vfs::template_instance(g_0053a690.get(), u16(u32(at<be<u32>>(cam, 0x8b0))), true);
    }
    cur = cur_mode(cam);
    const f32 py = cur->look.point[1], px = cur->look.point[0], pz = cur->look.point[2];
    f32 dy = f32(out.m[13]) - py, dx = f32(out.m[12]) - px, dz = f32(out.m[14]) - pz;
    const f32 reach = f32(cur->look.reach) * 16.0f;
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        dz *= k;
        dx *= k;
        dy *= k;
    }
    out.m[12] = std::fmaf(reach, dx, px);
    out.m[13] = std::fmaf(reach, dy, py);
    out.m[14] = std::fmaf(reach, dz, pz);
    out.m[15] = 1.0f;
    if (u8* told = at<bep<u8>>(cam, 0x868).get()) {   // NB the PS3 code writes it unchecked
        std::memcpy(told + 0x10, &out, sizeof out);
        at<be<u32>>(told, 0xc) = 0u;
    }
    cam_water_sound(cam);
    if (!cam[0x75d] && !focused) cam_volume_update(cam);
    cam[0] = 0;
    cam[0x75d] = 0;
}

// @gow1 00054d74  the shake (+0x8dc its definition, +0x8d8 the time in, +0x8e0 a scale): while it lasts
// (+0x14) the game camera rolls (+0x18 degrees) and bobs (+0x1c, times 16) on a cosine of +0x20 Hz, dying
// out linearly
void cam_shake_frame(u8* cam) {
    u8* s = ptr<u8>(u32(at<be<u32>>(cam, 0x8dc)));
    if (!s) return;
    const f32 t = f32(at<be<f32>>(cam, 0x8d8)) + f32(g_0052b750);
    at<be<f32>>(cam, 0x8d8) = t;
    const f32 dur = at<be<f32>>(s, 0x14);
    if (dur <= t) {
        at<be<u32>>(cam, 0x8dc) = 0u;
        return;
    }
    const f32 c = math::sin_cos(t * 6.28318024f * f32(at<be<f32>>(s, 0x20)), 1);
    const f32 fall = (dur - f32(at<be<f32>>(cam, 0x8d8))) * f32(at<be<f32>>(cam, 0x8e0)) / dur;
    const f32 roll = c * (fall * f32(at<be<f32>>(s, 0x18)));
    const f32 bob = c * (fall * f32(at<be<f32>>(s, 0x1c)));
    engine::Mat4 m;
    engine::mat_from_angles(roll / 180.0f * 3.14159203f, 0.0f, 0.0f, &m);
    m.m[12] = 0.0f;
    m.m[13] = bob * 16.0f;
    m.m[14] = 0.0f;
    m.m[15] = 1.0f;
    engine::Camera* gc = game_cam(cam);
    engine::Mat4 r;
    render::mat4_mul(&r, &m, &gc->local);
    cam_local_set(gc, r);
}

// the pads' channel descriptions (control_descs.cpp)
extern engine::ChannelDesc g_pad_desc_free, g_pad_desc_viewer, g_pad_desc_play, g_pad_desc_play_free;

// @gow1 00055db0  the hero camera's frame (by state +2): the matrix the shake moved put back first; 0 and 1
// follow (the controls' description 0x52bf4c), 2 and 3 their own frames (0x52bf2c / 0x52bf0c), 4 and 5
// only the controls' description (0x52bf4c / 0x52bf6c)
void hero_cam_frame(u8* cam) {
    // TEMP (GOWC_CAMLOG): every 60 frames the state, volume names, head mode and camera place
    if (static const bool log = std::getenv("GOWC_CAMLOG") != nullptr; log) {
        static u32 n = 0;
        if (n++ % 60 == 0) {
            auto* hm = reinterpret_cast<CamMode*>(mode_at(cam, at<be<s32>>(cam, kHead)));
            const engine::Mat4& l = game_cam(cam)->local;
            std::fprintf(stderr, "s81cam st %u vol '%s' last '%s' head %d vol %08x on %u local %.1f %.1f %.1f fwd %.2f %.2f %.2f\n",
                         u32(u16(at<be<u16>>(cam, 2))), reinterpret_cast<const char*>(cam + 0x7a8),
                         reinterpret_cast<const char*>(cam + 0x7c0), s32(at<be<s32>>(cam, kHead)),
                         addr_of(hm->volume.get()), u32(g_cam_volumes_on), f32(l.m[12]), f32(l.m[13]), f32(l.m[14]),
                         f32(l.m[8]), f32(l.m[9]), f32(l.m[10]));
            if (engine::Camera* vc = hm->volume.get()) {
                const engine::CameraParams& q = cam_params(vc);
                const engine::Mat4& vw = cam_node_world(vc);
                std::fprintf(stderr, "s81cam  fl %08x pm %u ym %u follow %.2f r0 %.2f %.2f r1 %.2f %.2f pr %.1f yr %.1f r2 %.2f %.2f r3 %.2f %.2f damp %.2f off %.2f %.2f %.2f curve %08x t %.3f jump %u drop %.1f base %.1f pt %.1f %.1f %.1f yaw %.1f pitch %.1f vol@ %.1f %.1f %.1f\n",
                             u32(q.flags), u32(u16(q.pitch_mode)), u32(u16(q.yaw_mode)), f32(q.follow), f32(q.range0_max),
                             f32(q.range0_min), f32(q.range1_max), f32(q.range1_min), f32(q.pitch_range), f32(q.yaw_range),
                             f32(q.range2_max), f32(q.range2_min), f32(q.range3_min), f32(q.range3_max), f32(q.damping),
                             f32(q.offset[0]), f32(q.offset[1]), f32(q.offset[2]), addr_of(hm->curve.get()), f32(hm->curve_t),
                             u32(hm->jump), f32(hm->drop), f32(hm->base_y), f32(hm->look.point[0]), f32(hm->look.point[1]),
                             f32(hm->look.point[2]), f32(hm->look.yaw), f32(hm->look.pitch), f32(vw.m[12]), f32(vw.m[13]), f32(vw.m[14]));
            }
        }
    }
    cam_restore_local(cam);
    auto* js = ptr<engine::ChannelSet>(u32(at<be<u32>>(cam, 0x864)));
    switch (u16(at<be<u16>>(cam, 2))) {
    case 0:
    case 1:
        engine::channel_set_set_desc(js, &g_pad_desc_play);
        cam_follow_frame(cam);
        cam_keep_local(cam);
        cam_shake_frame(cam);
        break;
    case 2:
        engine::channel_set_set_desc(js, &g_pad_desc_viewer);
        cam_viewer_frame(static_cast<u8*>(cam));
        break;
    case 3:
        engine::channel_set_set_desc(js, &g_pad_desc_free);
        cam_free_frame(static_cast<u8*>(cam));
        break;
    case 4:
        engine::channel_set_set_desc(js, &g_pad_desc_play);
        break;
    case 5:
        engine::channel_set_set_desc(js, &g_pad_desc_play_free);
        break;
    default:
        break;
    }
}

// @gow1 000523a8 @gow1 0005253c  the hero camera taken down: its engine camera off the viewport, out of the hero
// instance's children, deactivated and destructed; the three mode objects deactivated (when active) and
// destroyed; no hero camera
void hero_cam_destruct(u8* c) {
    auto* cam = at<bep<engine::Camera>>(c, 8).get();
    render::view_remove_camera(at<bep<render::View>>(c, 0xc).get(), cam);
    u8* creature = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(g_player_obj)), 4)));
    engine::instance_remove_child(ptr<engine::Instance>(u32(at<be<u32>>(creature, 4))),
                                  reinterpret_cast<engine::Obj*>(at<bep<engine::Camera>>(c, 8).get()));
    auto* ch = reinterpret_cast<engine::ObjHdr*>(at<bep<engine::Camera>>(c, 8).get());
    engine::ObjClass* cc = engine::obj_class_of(ch);
    cc->vt->deactivate(cc, ch);
    if (engine::Camera* k = at<bep<engine::Camera>>(c, 8).get()) engine::camera_destruct(k);
    u32 last = 0;
    for (u32 i = 0; i < 3; ++i) {   // (the PS3 walks the names list to its terminator)
        auto* h = ptr<engine::ObjHdr>(u32(at<be<u32>>(g_cam_mode_objs[i].get(), 0x18)));
        engine::ObjClass* mc = engine::obj_class_of(h);
        if (u16(h->state) & engine::kObjStateActive) mc->vt->deactivate(mc, h);
        mc = engine::obj_class_of(h);
        mc->vt->destroy(mc, h);
        g_cam_mode_objs[i] = nullptr;
    }
    g_hero_cam = last;
}

namespace {

// @gow1 00352448  the hero handle's run after its first: the camera's frame
void hero_handle_tick(engine::C4Obj* o) { hero_cam_frame(static_cast<u8*>(o->type_state.get())); }

// @gow1 003517dc  the hero handle let go: the camera destroyed and freed
void hero_handle_release(engine::C4Obj* o) {
    if (void* cam = o->type_state.get()) {
        hero_cam_destruct(static_cast<u8*>(cam));
        mem::free(cam);
    }
    o->type_state = nullptr;
}

}  // namespace

// @gow1 00352454  the hero handle's first run: the camera made (0x8e4 bytes); once the handle's instance
// is awake and not asleep (+4 bit 0), the run becomes 0x352448 and the camera's first frame runs
void hero_handle_run(engine::C4Obj* o) {
    if (!o->type_state) {
        void* cam = mem::heap_alloc(mem::heap_current(), 0x8e4, 0x10);
        hero_cam_construct(static_cast<u8*>(cam), o);
        o->type_state = cam;
    }
    o->release = hero_handle_release;
    if (!(u16(o->state) & 4)) return;
    if (engine::Instance* in = o->owner.get())
        if (u16(at<be<u16>>(in, 4)) & 1) return;
    o->run = hero_handle_tick;
    if (s16(o->delay) < 0) return;
    hero_cam_frame(static_cast<u8*>(o->type_state.get()));
}

// @gow1 000519d0  the controls stay unturned with the camera for `frames` frames; the player's control
// hold (its joint set's +0x100) ends
void cam_controls_hold(s32 frames) {
    u8* js = static_cast<u8*>(ptr<PlayerCtl>(u32(g_player_obj))->joints.get());
    *reinterpret_cast<be<s32>*>(js + 0x100) = 0;
    g_cam_controls_hold = frames;
}


namespace {
// the level (class 1's slot 0x50) an object's instance lives in: its world level (+0x88)
engine::ObjClass* obj_world_level(u32 obj) {
    engine::ObjClass* c1 = g_006cffd0[1];
    auto* in = ptr<engine::ObjHdr>(u32(*reinterpret_cast<const be<u32>*>(ptr<u8>(obj) + 0x18)));
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, in));
    return ptr<engine::ObjClass>(u32(*reinterpret_cast<const be<u32>*>(lvl + 0x88)));
}
}  // namespace

// @gow1 0005d188  a camera mode's settings for the save (+0x64..+0xe4 to +0x30, +0x48 to +0xb4)
void hero_cam_mode_snapshot(const u8* mode, u8* dst) {
    std::memcpy(dst + 0x30, mode + 0x64, 0x80);
    std::memcpy(dst + 0xb4, mode + 0x48, 4);
}

// @gow1 00051f94  the camera for the save: its volume name (+0x7a8), its definition's level's name (+0x18),
// the volumes switch (+0xb0) and the head mode's settings
void hero_cam_snapshot(u8* dst) {
    u8* cam = ptr<u8>(u32(g_hero_cam));
    std::strcpy(reinterpret_cast<char*>(dst), reinterpret_cast<const char*>(cam + 0x7a8));
    const engine::ObjClass* level = obj_world_level(at<be<u32>>(cam, 0x50));
    std::strcpy(reinterpret_cast<char*>(dst + 0x18),
                ptr<const char>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(level) + 0x34)) + 0x34));
    *reinterpret_cast<be<u32>*>(dst + 0xb0) = u32(g_cam_volumes_on);
    hero_cam_mode_snapshot(cam + kModes + kModeSize * u32(at<be<s32>>(cam, kHead)), dst);
}

// @gow1 00053d28  a level goes: the camera forgets what it had from it (+8, its volume +0x85c: reset; the
// modes of its ring from the tail: their definitions dropped, a reset when it was the head's)
void hero_cam_level_gone(u8* cam, engine::ObjClass* level) {
    if (u32 o = at<be<u32>>(cam, 8); o != 0 && obj_world_level(o) == level) at<be<u32>>(cam, 8) = 0u;
    if (u32 v = at<be<u32>>(cam, 0x85c); v != 0 && obj_world_level(v) == level) {
        at<be<u32>>(cam, 0x85c) = 0u;
        hero_cam_reset(cam, nullptr);
    }
    s32 i = at<be<s32>>(cam, kTail);
    const s32 d = s32(at<be<s32>>(cam, kHead)) - i;
    s32 n = d + 1;
    if (n <= 0) {
        n = d + 5;
        if (n == 0) return;
    }
    do {
        --n;
        u8* m = mode_at(cam, i);
        const engine::ObjClass* lvl = obj_world_level(at<be<u32>>(m, 0x40));
        if (lvl == level) {
            at<be<u32>>(m, 0x40) = 0u;
            if (s32(at<be<s32>>(cam, kHead)) == i) {
                hero_cam_reset(cam, nullptr);
                return;
            }
        }
        i = ring_next(i);
    } while (n != 0);
}

// @gow1 00053f40  (the hero camera, if any)
void hero_camera_level_gone(engine::ObjClass* level) {
    if (u32 cam = g_hero_cam) hero_cam_level_gone(ptr<u8>(cam), level);
}

// @gow1 00053bc8  the player put somewhere else: the camera reset (cutting) and moved by the same change
// (+0x760: `to` times the inverse of `from`), then its volumes looked up again
void hero_cam_follow_place(const engine::Mat4* from, const engine::Mat4* to) {
    cam_targets_frame();
    u8* cam = ptr<u8>(u32(g_hero_cam));
    hero_cam_reset(cam, nullptr);
    at<u8>(cam, 0x75d) = 1;
    engine::Mat4 inv;
    render::mat4_inverse_rigid(&inv, from);
    render::mat4_mul(reinterpret_cast<engine::Mat4*>(cam + 0x760), to, &inv);
    cam_volume_update(cam);
}

}  // namespace gowc::game
