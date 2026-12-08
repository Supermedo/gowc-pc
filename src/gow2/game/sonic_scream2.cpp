// SuperMedo God of War Collection PC - decompiled GOW2: SCR_SonicScream (registered in tmove2.cpp; GOW1's is
// scr_sonic_scream 0xf9940 in src/gow1/magic/sonic_scream.cpp). GOW2 names the mouth joint by a hash (+0x2c), keeps
// the query's block on the stack (q.data) and pushes through slot 11; the cone test is GOW1's (0xefae8) with the
// vectors in another order.
#include <cmath>

#include "gow1/core/trig.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/magic/sonic_scream.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;      // the object handle table (12-byte entries from +8: handle, instance, object)
extern gowc::be<gowc::u32> g_006b9ce8;      // the default level
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];    // the time-scale groups' rates
}

namespace gowc::game {
s32 model_find_joint2(engine::Model* m, u32 hash);   // 0x256c6c (creature2.cpp)
f32 hv_take_hit2(f32 dmg, u8* hv, u32 r4, u32 attacker, s32 move, s32 cls, u32 want, engine::Vec4 push, u32 team,
                 u32 flags);   // 0xeeeac (combat_contact2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
f32 f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the live object of a handle (top bits clear, the table entry still holding it), else null
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(u32(w(e, 8))) : nullptr;
}
// an instance's world matrix (brought up to date when it hangs from a parent)
u8* instance_world(u8* in) {
    if (s16(at<be<u16>>(in, 0x60)) == -1) return in + 0x20;
    if (u64(at<be<u64>>(in, 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
    return in + 0x70;
}
// a model's joint j world matrix (the model brought up to date first)
u8* joint_world(engine::Model* m, s32 j) {
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    return reinterpret_cast<u8*>(m->world_joints.get() + j);
}

// the scream's block (q.data): the mouth, the cone's apex and axis, the template, the cone's cosine
struct ScreamBlock2 {
    engine::Vec4 origin;   // 0x00
    engine::Vec4 apex;     // 0x10
    engine::Vec4 axis;     // 0x20
    be<u32> tweak;         // 0x30
    be<f32> cone_cos;      // 0x34
};
}  // namespace

// @gow2 00118310  (GOW1 cone_test 0xefae8, the same body; GOW2 passes origin, dir, p) nonzero: the upright segment
// from p, `len` long, touches the cone at `origin` along `dir` whose half angle has cosine `cos` (p itself inside: at
// once; else the quadratic along +y). Checked against the asm (tools/gow2_diff.py: only the argument slots differ).
u32 cone_test2(f32 cos, f32 len, engine::Vec4 origin, engine::Vec4 dir, engine::Vec4 p) {
    const f32 dy = f32(p.y) - f32(origin.y);
    const f32 dx = f32(p.x) - f32(origin.x);
    const f32 dz = f32(p.z) - f32(origin.z);
    const f32 ax = dir.x, ay = dir.y, az = dir.z;
    const f32 l2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    const f32 l = std::sqrt(l2);
    f32 nx = dx, ny = dy, nz = dz;
    if (l != 0.0f) {
        const f32 inv = 1.0f / l;
        nz = dz * inv;
        nx = dx * inv;
        ny = dy * inv;
    }
    const f32 dot = std::fmaf(nz, az, std::fmaf(nx, ax, ny * ay));
    if (dot > cos) return 1;
    if (dot < 0.0f) return 0;
    const f32 eps = 1e-05f;
    const f32 c2 = cos * cos;
    const f32 a = std::fmaf(ay, ay, -c2);
    const f32 b0 = std::fmaf(dz, az, std::fmaf(dx, ax, dy * ay));
    const f32 b = std::fmaf(b0, ay, -(dy * c2));
    const f32 c = std::fmaf(b0, b0, -(l2 * c2));
    if (!(std::fabs(a) >= eps)) {
        if (std::fabs(b) >= eps) return 1;
        return std::fabs(c) >= eps ? 0 : 1;
    }
    const f32 disc = std::fmaf(b, b, -(a * c));
    if (disc < 0.0f) return 0;
    const f32 inv_a = 1.0f / a;
    const f32 root = std::sqrt(disc);
    const f32 t1 = inv_a * (-b - root);
    if (!(t1 < 0.0f) && t1 <= len) return 1;
    const f32 t2 = inv_a * (root - b);
    if (t2 < 0.0f) return 0;
    return t2 > len ? 0 : 1;
}

// @gow2 0013e014  (CollQuery report; GOW1 scream_report 0xf9084) SCR_SonicScream's sphere query: the hit shape's
// instance's first live object (its handle list +0xf4), when its upright segment (slot 24 x 16 tall) touches the
// cone, is pushed away from the mouth, harder the nearer (the template's near +0x20 / far +0x24 strengths over its
// range +0x14; byte +0x28 bit 7: level only), times the frame's step, over its mass (slot 23), through slot 11; an
// object with +0x16c bit 2 and hit volumes first takes a 0-damage hit (team 2). Goes on (0xb). Checked against the asm.
s32 scream_report2() {
    const u32 shape = coll_hit2().shape;
    u8* in = p8(shape ? u32(*ptr<be<u32>>(shape + 0x18)) : 0u);
    u32 h = 0;
    if (const u32 ring = w(in, 0xf4)) {
        for (u32 n = *ptr<be<u32>>(ring); n != ring; n = *ptr<be<u32>>(n))
            if ((u32(*ptr<be<u32>>(n + 8)) & 0xe0000000u) == 0) {
                h = *ptr<be<u32>>(n + 8);
                break;
            }
    }
    u8* obj = handle_obj(h);
    if (!obj) return 0xb;
    auto* q = ptr<ScreamBlock2>(u32(coll_query2().data));
    u8* m = instance_world(in);
    const f32 x = at<be<f32>>(m, 0x30), y = at<be<f32>>(m, 0x34), z = at<be<f32>>(m, 0x38), ww = at<be<f32>>(m, 0x3c);
    const f32 cos = q->cone_cos;
    if (cone_test2(cos, engine::vcall<f32>(obj, 24) * 16.0f, q->apex, q->axis, engine::Vec4{x, y, z, ww}) == 0) return 0xb;
    const f32 height = engine::vcall<f32>(obj, 24);
    u8* tw = p8(u32(q->tweak));
    const f32 dx = (x + 0.0f) - f32(q->origin.x);
    const f32 dz = (z + 0.0f) - f32(q->origin.z);
    f32 dy = 0.0f, dy2 = 0.0f;
    if (!(tw[0x28] & 0x80)) {
        dy = std::fmaf(height * 0.75f, 16.0f, y) - f32(q->origin.y);
        dy2 = dy * dy;
    }
    const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy2)));
    const f32 near_s = f(tw, 0x20), range = f(tw, 0x14), far_s = f(tw, 0x24);
    if (u32(w(obj, 0x16c)) & 4) {
        if (u8* hv = p8(u32(w(obj, 0x1c0))))
            hv_take_hit2(0.0f, hv, 0, 0, -1, -1, 0, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 2, 0);
    }
    const f32 span = near_s - far_s;
    const f32 step = f32(g_0056bafc[0]) * f32(g_0056baf0);
    f32 force = std::fmaf(dist / (range * -16.0f), span, span);
    force = ((far_s + force) * 16.0f) * step;
    const f32 mass = engine::vcall<f32>(obj, 23);
    const f32 k = force / mass;
    const engine::Vec4 push{(dx / dist) * k, (dy / dist) * k, (dz / dist) * k,
                            (((ww + 0.0f) - f32(q->origin.w)) / dist) * k};
    engine::vcall<void>(obj, 11, push, 0u);
    return 0xb;
}

// @gow2 0013dc20  (GOW1 scr_sonic_scream 0xf9940) SCR_SonicScream (runs every frame; template +0x6c): a sphere query
// (radius 8 x the range +0x14, about the mouth: the joint hashed at +0x2c, else three quarters up the creature) whose
// report (scream_report2) pushes the objects in the cone along the template's axis (scream_axis) away; the cone's
// half angle is atan((+0x18 - +0x1c) / +0x14), its apex +0x1c / that x 16 behind the mouth. Checked against the asm.
void scr_sonic_scream2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* obj = handle_obj(w(o, 0x64));
    if (!obj) return;
    u8* tw = p8(w(o, 0x6c));
    u8* in = p8(w(obj, 4));
    auto* model = ptr<engine::Model>(u32(w(in, 0xfc)));
    s32 j = -1;
    if (const u32 hash = w(tw, 0x2c)) j = model_find_joint2(model, hash);
    const f32 slope = (f(tw, 0x18) - f(tw, 0x1c)) / f(tw, 0x14);
    const f32 back = f(tw, 0x1c) / slope;
    ScreamBlock2 sq;
    f32 cx, cy, cz;
    const engine::Mat4* axis_m;
    if (j != -1) {
        u8* jm = joint_world(model, j);
        cx = at<be<f32>>(jm, 0x30), cy = at<be<f32>>(jm, 0x34), cz = at<be<f32>>(jm, 0x38);
        sq.origin = engine::Vec4{cx, cy, cz, f32(at<be<f32>>(jm, 0x3c))};
        sq.tweak = addr_of(tw);
        axis_m = reinterpret_cast<const engine::Mat4*>(joint_world(model, j));
    } else {
        u8* m = instance_world(in);
        const f32 x = at<be<f32>>(m, 0x30), ww = at<be<f32>>(m, 0x3c), z = at<be<f32>>(m, 0x38), y = at<be<f32>>(m, 0x34);
        const f32 h = engine::vcall<f32>(obj, 24);
        sq.tweak = addr_of(tw);
        cx = x + 0.0f;
        cz = z + 0.0f;
        cy = std::fmaf(h * 0.75f, 16.0f, y);
        sq.origin = engine::Vec4{cx, cy, cz, ww + 0.0f};
        axis_m = reinterpret_cast<const engine::Mat4*>(instance_world(in));
    }
    const engine::Vec4 axis = magic::scream_axis(tw, axis_m);
    const f32 b = back * 16.0f;
    sq.axis = axis;
    sq.apex = engine::Vec4{f32(sq.origin.x) - b * f32(axis.x), f32(sq.origin.y) - b * f32(axis.y),
                           f32(sq.origin.z) - b * f32(axis.z), f32(sq.origin.w) - b * f32(axis.w)};
    sq.cone_cos = math::sin_cos(math::atan_poly(slope), 1);
    CollQuery2& q = coll_query2();
    q._00 = 0x80000u;
    q._20 = 0u;
    q.flags = 2u;
    q.report = scream_report2;
    q._10[1] = addr_of(in);
    q.data = addr_of(&sq);
    q.mask = 0u;
    q._10[0] = 0u;
    q._10[2] = 0u;
    const f32 range = f(tw, 0x14);
    level_touch_bounds2(range * 8.0f, u32(g_006b9ce8), engine::Vec4{cx, cy, cz, range * 16.0f});
}

}  // namespace gowc::game
