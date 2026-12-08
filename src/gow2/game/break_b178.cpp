// SuperMedo God of War Collection PC - decompiled GOW2: SCR_Break, a model broken into free-falling pieces (GOW2 only). Checked against the asm.
//
// The pieces are an "SPartArray" record (0xc04 bytes from the level's pool, 0x58cd7c): +0xc00 the count, then 48-byte
// pieces: +0x00 the position, +0x10 the velocity (w 1), +0x20 the joint's local matrix (the model's +0x50 array),
// +0x24 the joint, +0x28 9.82 (not read here), +0x2c bit 0: still on its joint's animation (followed, not falling).
#include <cmath>
#include <cstring>

#include "gow1/engine/object.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/render/view.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_006b9ce8;     // the default (collision) level
extern gowc::be<gowc::f32> g_0056baf0;     // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];   // the time-scale groups' rates
extern gowc::be<gowc::u32> g_00577518;     // the object handle table
extern gowc::u8 g_00821fc8[0x414];         // the engine's class table (+0x58 the level class)
extern gowc::u8 g_0058cd7c[0x14];          // the "SPartArray" dyna descriptor
}

namespace gowc::engine {
struct Instance;
mem::Pool* dyna_pool_find(u8* desc, mem::Heap* heap);   // 0x2abbb8
}

namespace gowc::game {
void* pool_fe140_b173(const u8* level);   // 0xfe140 (pools_b173.cpp)
void spart_array_drop2(const u8* o);      // 0xfe18c (vslots_b173.cpp)
void instance_children_switch2(engine::Instance* in, u32 mode, u32 cls, u32 kind);   // 0x1e924 (script_handlers2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the model's world joints brought up to date (as model_update's callers do)
void model_fresh(u8* m) {
    if (u64(at<be<u64>>(m, 0x40)) != u64(engine::g_xform_stamp))
        engine::model_update(ptr<engine::Model>(addr_of(m)), engine::g_xform_stamp);
}
u8* world_joint(u8* m, u32 j) { return p8(u32(w(m, 0x54)) + j * 64); }
// an object handle's object (0: a stale or flagged handle)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(u32(w(e, 8))) : nullptr;
}
// the level class's slot 18: the current level
u8* level_now() {
    engine::ObjClass* lc = ptr<engine::ObjClass>(u32(*reinterpret_cast<be<u32>*>(g_00821fc8 + 0x58)));
    return p8(u32(lc->vt->slot_48(lc)));
}
}  // namespace

// @gow2 000fe280  the pieces' frame (the instance in, its model +0xfc): a piece still on its joint follows the joint's
// world place (its velocity the move over the frame step) and falls once a segment from 1.6 above its old place to 16
// below the joint misses ground within 1.6 of the model's root joint height (or hits it further off). A falling piece
// takes gravity (-640 a second) and moves by its velocity; a segment through the move (1.6 above / below) that hits
// the level bounces it (the old velocity quartered and mirrored on the hit's normal, the move redone with it). Its
// joint's local matrix is then the joint's world matrix with the new place under the parent joint's inverse. The query
// (category 0x80000000, mask 0x4b330000) skips the instance. At the end the transform stamp goes up by one and the
// model's own stamp is cleared (its joints are recomputed).
void scr_break_frame2(u8* in, u8* arr) {
    u8* m = p8(u32(w(in, 0xfc)));
    model_fresh(m);
    u8* joints = p8(u32(w(m, 0x5c)));
    const u32 root = at<be<u16>>(m, 0x8a);
    const f32 root_y = f(world_joint(m, root), 0x34);
    CollQuery2& q = coll_query2();
    q._00 = 0x80000000u;
    q._20 = 0u;
    q.mask = 0x4b330000u;
    q.flags = 2u;
    q._10[1] = addr_of(in);
    q.report = nullptr;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    const s32 n = s32(w(arr, 0xc00));
    engine::Mat4 inv{};
    s32 last_parent = -1;
    for (s32 i = 0; i < n; ++i) {
        u8* e = arr + u32(i) * 0x30;
        const u32 j = w(e, 0x24);
        model_fresh(m);
        engine::Mat4 wm;
        std::memcpy(&wm, world_joint(m, j), sizeof wm);
        const f32 jx = wm.m[12], jy = wm.m[13], jz = wm.m[14], jw = wm.m[15];
        if (u32(w(e, 0x2c)) & 1) {
            const f32 ex = f(e, 0), ey = f(e, 4), ez = f(e, 8), ew = f(e, 0xc);
            const f32 rate = g_0056bafc[0], step = g_0056baf0;
            const engine::Vec4 a{ex + 0.0f, ey + 1.6f, ez + 0.0f, ew + 0.0f};
            const f32 below = jy - 16.0f;
            const engine::Vec4 b{jx, below, jz, jw};
            f32 d;
            if (level_hit_segment2(u32(g_006b9ce8), a, b) != 0) d = -std::fabs(f32(coll_hit2().point.y) - root_y);
            else d = below - root_y;
            if (d < -1.6f) w(e, 0x2c) = u32(w(e, 0x2c)) & ~1u;
            if (u32(w(e, 0x2c)) & 1) {
                const f32 dt = rate * step;
                f(e, 0x10) = (jx - ex) / dt;
                f(e, 0x14) = (jy - ey) / dt;
                f(e, 0x1c) = (jw - ew) / dt;
                f(e, 0x18) = (jz - ez) / dt;
                f(e, 0xc) = jw;
                f(e, 0) = jx;
                f(e, 4) = jy;
                f(e, 8) = jz;
                continue;
            }
        }
        // falling: the parent joint's inverse (kept while the parents repeat)
        const s32 parent = s16(u16(at<be<u16>>(joints + j * 16, 8)));
        if (parent != last_parent) {
            model_fresh(m);
            engine::Mat4 t;
            render::mat4_inverse_affine(&t, ptr<engine::Mat4>(addr_of(world_joint(m, u32(parent)))));
            inv = t;
        }
        const f32 dt = f32(g_0056bafc[0]) * f32(g_0056baf0);
        const f32 ex = f(e, 0), ey = f(e, 4), ez = f(e, 8), ew = f(e, 0xc);
        f32 vx = f(e, 0x10), vz = f(e, 0x18), vw = f(e, 0x1c);
        f32 vy = std::fmaf(dt, -640.0f, f32(f(e, 0x14)));
        f32 nx = std::fmaf(dt, vx, ex), ny = std::fmaf(dt, vy, ey), nz = std::fmaf(dt, vz, ez);
        const f32 nw = std::fmaf(dt, vw, ew);
        const engine::Vec4 a{ex + 0.0f, ey + 1.6f, ez + 0.0f, ew + 0.0f};
        const engine::Vec4 b{nx, ny - 1.6f, nz, nw};
        if (level_hit_segment2(u32(g_006b9ce8), a, b) != 0) {
            const CollHit2& h = coll_hit2();
            const f32 qy = f32(f(e, 0x14)) * 0.25f, qx = f32(f(e, 0x10)) * 0.25f, qz = f32(f(e, 0x18)) * 0.25f;
            const f32 dt2 = f32(g_0056bafc[0]) * f32(g_0056baf0);
            f32 k = std::fmaf(qz, f32(h.normal.z), std::fmaf(qx, f32(h.normal.x), qy * f32(h.normal.y)));
            k = k + k;
            vx = qx - k * f32(h.normal.x);
            vy = qy - k * f32(h.normal.y);
            vz = qz - k * f32(h.normal.z);
            vw = std::fmaf(f32(f(e, 0x1c)), 0.25f, -(k * f32(h.normal.w)));
            nx = std::fmaf(vx, dt2, ex);
            ny = std::fmaf(vy, dt2, ey);
            nz = std::fmaf(vz, dt2, ez);
        }
        wm.m[12] = nx;
        wm.m[13] = ny;
        wm.m[14] = nz;
        wm.m[15] = 1.0f;
        u8* local = p8(u32(w(e, 0x20)));
        engine::Mat4 lm;
        render::mat4_mul(&lm, &wm, &inv);
        std::memcpy(local, &lm, sizeof lm);
        last_parent = parent;
        f(e, 0x1c) = vw;
        f(e, 0x10) = vx;
        f(e, 0x14) = vy;
        f(e, 0x18) = vz;
        f(e, 0xc) = 1.0f;
        f(e, 0) = nx;
        f(e, 4) = ny;
        f(e, 8) = nz;
    }
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    at<be<u64>>(m, 0x40) = 0u;
}

// @gow2 000fe97c  SCR_Break (a class-4 script type; its object +0x64 the handle of the object to break, +0x78 the
// pieces, +0x2c flag 0x4000 once made): the first run sets the release (+0x48, 0xfe18c) and, when the object's
// instance has a model and the level's "SPartArray" pool is missing or has one free, takes a record and makes one
// piece for each leaf joint (no child) from the root's first child on, each at its joint's world place, on its joint;
// the instance's class 0x19 children are switched on. Without a model or a record the object stops (+0x2a -1). Later
// runs move the pieces (0xfe280).
void scr_break2(engine::C4Obj* obj) {
    u8* o = reinterpret_cast<u8*>(obj);
    if (u32(at<be<u16>>(o, 0x2c)) & 0x4000) {
        u8* t = handle_obj(w(o, 0x64));
        scr_break_frame2(p8(u32(w(t, 4))), p8(u32(w(o, 0x78))));   // (NB the PS3 reads +4 of 0 for a stale handle)
        return;
    }
    u8* t = handle_obj(w(o, 0x64));
    at<bfn<void(const u8*)>>(o, 0x48) = spart_array_drop2;
    u8* m = p8(u32(w(p8(u32(w(t, 4))), 0xfc)));
    u8* arr = nullptr;
    if (m != nullptr) {
        bool room = true;
        if (engine::dyna_pool_find(g_0058cd7c, ptr<mem::Heap>(u32(w(level_now(), 0x9c)))) != nullptr) {
            mem::Pool* p = engine::dyna_pool_find(g_0058cd7c, ptr<mem::Heap>(u32(w(level_now(), 0x9c))));
            room = u32(w(p, 4)) != 0;
        }
        if (room) arr = static_cast<u8*>(pool_fe140_b173(level_now()));
    }
    if (arr == nullptr) {
        instance_children_switch2(ptr<engine::Instance>(u32(w(t, 4))), 1, 0x19, 0);
        w(o, 0x78) = 0u;
        at<be<s16>>(o, 0x2a) = -1;
        return;
    }
    u8* joints = p8(u32(w(m, 0x5c)));
    w(arr, 0xc00) = 0u;
    const u32 num = at<be<u16>>(m, 0x60);
    const u32 local = w(m, 0x50);
    const u32 first = u32(s32(s16(u16(at<be<u16>>(joints + u32(at<be<u16>>(m, 0x8a)) * 16, 4)))));
    for (u32 j = first; num > j; ++j) {
        if (s16(u16(at<be<u16>>(joints + j * 16, 4))) != -1) continue;
        const u32 k = w(arr, 0xc00);
        w(arr, 0xc00) = k + 1;
        u8* e = arr + k * 0x30;
        model_fresh(m);
        u8* wj = world_joint(m, j);
        f(e, 4) = f(wj, 0x34);
        f(e, 0) = f(wj, 0x30);
        f(e, 8) = f(wj, 0x38);
        f(e, 0xc) = f(wj, 0x3c);
        f(e, 0x1c) = 1.0f;
        w(e, 0x10) = 0u;
        w(e, 0x14) = 0u;
        w(e, 0x18) = 0u;
        w(e, 0x24) = j;
        f(e, 0x28) = 9.82f;   // 0x411d1eb8
        w(e, 0x20) = local + j * 64;
        w(e, 0x2c) = 1u;
    }
    instance_children_switch2(ptr<engine::Instance>(u32(w(t, 4))), 1, 0x19, 0);
    w(o, 0x78) = addr_of(arr);
    at<be<u16>>(o, 0x2c) = 0x4000;
}

}  // namespace gowc::game
