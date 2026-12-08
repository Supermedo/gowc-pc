// SuperMedo God of War Collection PC - decompiled GOW2: SCR_Spawn (registered in tmove2.cpp; GOW1 magic::scr_spawn
// 0xf8bb8). A script object (class 4) keeps the creature's handle at +0x64 and its definition's data at +0x6c.
#include <cmath>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;      // the object handle table (12-byte entries from +8: handle, instance, object)
extern gowc::be<gowc::s32> g_0054339c, g_005433a0;   // the class indices of two handler kinds (script_vars.cpp)
}

namespace gowc::engine {
u32 site_nearest2(u8* s, Vec4 p, f32 width, const Mat4* m);   // 0x52c4c (enemy1_2.cpp)
Vec4* waypoint_point(Vec4* out, const u8* wp, u16 i);         // 0x2bd934 (src/engine/engine/waypoint_point.cpp)
void model_update(Model* m, u64 stamp);                       // 0x25881c (gow2/engine/model.cpp)
}  // namespace gowc::engine

namespace gowc::game {
u8* spawn_handler_find2(const char* name, u32 level);                                   // 0x1b910 (act_level_obj2.cpp)
void spawn_handler_params2(u8* h, u8* out);                                             // 0x2ce00 (act_level_obj2.cpp)
engine::Instance* spawn_handler_spawn2(u8* h, u8* data, const engine::Mat4* place);     // 0x2d630 (act_level_obj2.cpp)
u8* hv_target2(u8* hv);                                                                 // 0xe35a0 (hit_volume2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);                                      // 0x256c6c (creature2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
engine::ObjClass* cls(u32 i) { return engine::obj_class_by_index(i); }   // (g_00821fc8's table)
// an instance's level (class 1, slot 20)
u8* level_of(u32 instance) {
    engine::ObjClass* c = cls(1);
    return static_cast<u8*>(c->vt->slot_50(c, ptr<engine::ObjHdr>(instance)));
}
// a world node's matrix: its local one when it follows no joint, else its world one (brought up to date)
const be<f32>* node_m(u8* n) {
    if (s16(at<be<s16>>(n, 0x60)) == -1) return &at<be<f32>>(n, 0x20);
    if (u64(at<be<u64>>(n, 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(n), engine::g_xform_stamp);
    return &at<be<f32>>(n, 0x70);
}
}  // namespace

// @gow2 0013e430  SCR_Spawn's run (GOW2's own way): the spawn handler named by the data (+0x18, self-relative) in
// the creature's level, placed at the creature (or its joint, the hash +0x1c); flag +1 bit 0: on the ground under
// it (the nearest site point's waypoint). With a move set (+0x1c0) the place faces its target (+0x14 bit 1) or
// the creature's forward, upright. In the handler's level: an enemy handler kind (g_0054339c) spawns with its own
// data (+0x14 bit 2: the creature's team, +0x1b0 +0x30); a g_005433a0 kind is moved there (+4..+0x40) and runs
// (slot 6). Then it never runs again (+0x2a -1). Checked against the asm.
void scr_spawn2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_obj(w(o, 0x64));
    u8* tw = p8(w(o, 0x6c));
    if (c && tw) {
        const u32 rn = w(tw, 0x18);
        const char* name = rn ? ptr<const char>(addr_of(tw + 0x18) + rn) : nullptr;
        u8* spawn = spawn_handler_find2(name, w(level_of(w(c, 4)), 0x88));
        if (!spawn) {   // (the PS3 goes on through a null handler; never seen)
            at<be<s16>>(o, 0x2a) = -1;
            return;
        }
        f32 m[16];
        {
            const be<f32>* src;
            if (const u32 joint = w(tw, 0x1c)) {
                auto* model = ptr<engine::Model>(u32(w(p8(w(c, 4)), 0xfc)));
                const s32 j = model_find_joint2(model, joint);
                if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
                src = &at<be<f32>>(p8(w(model, 0x54)), u32(j) << 6);
            } else {
                src = node_m(p8(w(c, 4)));
            }
            for (u32 i = 0; i < 16; ++i) m[i] = src[i];
        }
        if (tw[1] & 1) {
            engine::Mat4 id{};
            for (u32 i = 0; i < 16; ++i) id.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
            u8* nav = p8(w(p8(w(c, 0x1b0)), 0x2c));
            const u32 tri = engine::site_nearest2(nav, engine::Vec4{m[12], m[13], m[14], m[15]}, 0.0f, &id);
            engine::Vec4 g;
            engine::waypoint_point(&g, p8(w(nav, 0x10)), u16(tri));
            m[12] = g.x, m[13] = g.y, m[14] = g.z, m[15] = g.w;
        }
        if (u8* hv = p8(w(c, 0x1c0))) {
            u8* target = hv_target2(hv);
            f32 dx, dy, dz;
            if ((tw[0x14] & 2) && target) {
                const f32 pz = m[14], py = m[13], px = m[12];
                const be<f32>* tm = node_m(p8(w(target, 4)));
                dz = pz - f32(tm[14]);
                dx = px - f32(tm[12]);
                dy = py - f32(tm[13]);
            } else {
                dx = m[8], dy = m[9], dz = m[10];
            }
            f32 fx = dx, fy = dy, fz = dz;
            if (const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))); len != 0.0f) {
                const f32 k = 1.0f / len;
                fz = dz * k, fx = dx * k, fy = dy * k;
            }
            // row 0 = (0, 1, 0) x forward, row 1 = (0, 1, 0), row 2 = row 0 x (0, 1, 0) (zero products kept)
            const f32 zero = 0.0f;
            const f32 fyz = fy * zero, fzz = fz * zero;
            const f32 r0x = fz - fyz;
            const f32 r0y = std::fmaf(fx, zero, -fzz);
            const f32 r0z = fyz - fx;
            const f32 r0xz = r0x * zero, r0yz = r0y * zero;
            const f32 v[12] = {r0x, r0y, r0z, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                               r0yz - r0z, std::fmaf(r0z, zero, -r0xz), r0x - r0yz, 0.0f};
            for (u32 i = 0; i < 12; ++i) m[i] = v[i];
        }
        // the handler's level entered
        u8* hl = p8(w(level_of(w(spawn, 0x5c)), 0x88));
        engine::ObjClass* lc = cls(u32(at<be<u16>>(hl, 6)));
        lc->vt->slot_40(lc, reinterpret_cast<engine::ObjHdr*>(hl + 4));
        const s32 kind = s32(u32(at<be<u16>>(spawn, 0x48)));
        engine::Mat4 place;
        for (u32 i = 0; i < 16; ++i) place.m[i] = m[i];
        if (kind == s32(g_0054339c)) {
            alignas(16) u8 data[0x40];
            spawn_handler_params2(spawn, data);
            if (tw[0x14] & 4) at<be<u16>>(data, 4) = at<be<u16>>(p8(w(c, 0x1b0)), 0x30);
            spawn_handler_spawn2(spawn, data, &place);
        } else if (kind == s32(g_005433a0)) {
            for (u32 i = 0; i < 16; ++i) at<be<f32>>(spawn, 4 + 4 * i) = m[i];
            engine::vcall<void>(spawn, 6);
        }
        engine::ObjClass* world = cls(0x16);
        world->vt->slot_44(world);
    }
    at<be<s16>>(o, 0x2a) = -1;
}

}  // namespace gowc::game
