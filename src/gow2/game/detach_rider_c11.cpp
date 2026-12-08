// SuperMedo God of War Collection PC - decompiled GOW2: SCR_DetachRider (registered in tmove2.cpp). Checked against the asm. The mount / rider links are the ones seek_mount2.cpp makes: the rider's +0x1b4 the
// mount's handle, the mount's +0x1b8 the rider's, the rider's +0x168 bit 0x2000 while it sits on the mount.
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries from +8: handle, instance, object)
extern gowc::be<gowc::u32> g_006b9ce8;   // the default collision level
}

namespace gowc::engine {
ObjClass* obj_class_by_index(u32 i);
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
void* find_named_hash2(u32 hash, u8* level);                          // 0x232f44 (named_find.cpp)
}  // namespace gowc::engine

namespace gowc::game {
using engine::Vec4;
void creature_listener_check2(u8* c);                            // 0x1363b4 (shield_c8.cpp)
void anim_ctl_forget2(u8* ctl, u32 anim);                        // 0xcf2c0 (blades2.cpp)
void hit_volumes_reset2(u8* hv);                                 // 0xe5704 (creature2.cpp)
void hit_volumes_frame2(u8* hv);                                 // 0xef69c (hit_volume2.cpp)
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now);        // 0xec2e0 (reactive2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
u32 first_handle(u8* a) {
    u8* list = p8(w(p8(w(a, 4)), 0xf4));
    if (!list) return 0;
    for (u8* n = p8(w(list, 0)); n != list; n = p8(w(n, 0)))
        if (!(u32(w(n, 8)) & 0xe0000000u)) return w(n, 8);
    return 0;
}
u8* world_matrix(u8* in) {
    if (s16(u16(*reinterpret_cast<be<u16>*>(in + 0x60))) == -1) return in + 0x20;
    if (u64(*reinterpret_cast<be<u64>*>(in + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
    return in + 0x70;
}
struct Msg {
    be<u16> type;
    u8 _pad[2];
    be<u32> a, b, c, d;
};
}  // namespace

// @gow2 00130688  SCR_DetachRider's run (one shot: +0x2a -1). The mount (+0x64) lets its rider go when the rider's
// mount is this one: both links cleared. A rider not sitting on it is sent messages 0x3f4 (the mount's first handle)
// and 0x404 through the post office. A sitting one is put down: at the mount's controller's joint (+0xea) the line
// to the rider's place is tested (category 0x80000000, mask 0x49a20000, the mount's node left out) and the rider
// placed at the first wall or at its own place (slot 5), its listener checked, its +0x168 low half cleared, its
// velocity zeroed (slot 11, 1), its animation player taken off the mount's controller, its hit volumes reset and run
// once, and the script data's (+0x6c) set (+0x14, a name hash) started at once (-1). (A stale mount handle: the PS3
// reads its rider at address 0x1b8; left out here.)
void scr_detach_rider_c11(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* data = p8(w(o, 0x6c));
    u8* mount = handle_obj(w(o, 0x64));
    u8* rider = mount ? handle_obj(w(mount, 0x1b8)) : nullptr;
    if (rider && handle_obj(w(rider, 0x1b4)) == mount) {
        w(rider, 0x1b4) = 0u;
        w(mount, 0x1b8) = 0u;
        if (!(u32(w(rider, 0x168)) & 0x2000u)) {
            Msg a{}, b{};
            a.type = 0x3f4;
            a.a = first_handle(mount);
            b.type = 0x404;
            engine::ObjClass* po = engine::obj_class_by_index(19);
            engine::message_post2(po, p8(w(rider, 4)), &a);
            engine::message_post2(po, p8(w(rider, 4)), &b);
        } else {
            u8* mctl = engine::vcall<u8*>(mount, 13);
            const s16 joint = s16(u16(*reinterpret_cast<be<u16>*>(mctl + 0xea)));
            const u32 mnode = w(mount, 4);
            auto* model = ptr<engine::Model>(u32(w(p8(mnode), 0xfc)));
            if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
            u8* jm = reinterpret_cast<u8*>(model->world_joints.get()) + s32(joint) * 64;
            const Vec4 from{f32(f(jm, 0x30)), f32(f(jm, 0x34)), f32(f(jm, 0x38)), f32(f(jm, 0x3c))};
            u8* hv = p8(w(rider, 0x1c0));
            engine::Mat4 m;
            u8* wm = world_matrix(p8(w(rider, 4)));
            for (u32 i = 0; i < 16; ++i) m.m[i] = f32(f(wm, i * 4));
            creature_listener_check2(rider);
            w(rider, 0x168) = u32(w(rider, 0x168)) & 0xffff0000u;
            engine::vcall<void>(rider, 11, Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 1u);
            CollQuery2& q = coll_query2();
            q._00 = 0x80000000u;
            q._20 = 0u;
            q.mask = 0x49a20000u;
            q.flags = 2u;
            q._10[1] = mnode;
            q.report = nullptr;
            q._10[0] = 0u;
            q._10[2] = 0u;
            q.data = 0u;
            const Vec4 to{f32(m.m[12]), f32(m.m[13]), f32(m.m[14]), f32(m.m[15])};
            if (level_hit_segment2(u32(g_006b9ce8), from, to)) {
                const CollHit2& hit = coll_hit2();
                m.m[12] = f32(hit.point.x);
                m.m[13] = f32(hit.point.y);
                m.m[14] = f32(hit.point.z);
                m.m[15] = f32(hit.point.w);
            }
            engine::vcall<void>(rider, 5, &m);
            u8* mc = engine::vcall<u8*>(mount, 13);
            u8* rc = engine::vcall<u8*>(rider, 13);
            anim_ctl_forget2(mc, w(rc, 0x90));
            hit_volumes_reset2(hv);
            hit_volumes_frame2(hv);
            if (const u32 hash = w(data, 0x14))
                if (void* set = engine::find_named_hash2(hash, nullptr)) hit_volumes_set2(-1.0f, hv, static_cast<u8*>(set), 1);
        }
    }
    *reinterpret_cast<be<s16>*>(o + 0x2a) = s16(-1);
}

}  // namespace gowc::game
