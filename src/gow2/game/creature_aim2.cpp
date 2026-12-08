// SuperMedo God of War Collection PC - decompiled GOW2: the creature's look-at joint (0x6cb24, 0x6ce10; GOW1
// rope::vec_turn_within 0x80df0 and creature_aim_joint 0x87d5c in src/gow1/rope/bar_soldier.cpp). The turn itself is
// shared (engine::aim_joint_turn, src/engine/game/aim_joint.cpp).
#include <cmath>

#include "gow2/engine/pc_frames2.h"   // PC: per-frame shares at an unlocked frame rate
#include "engine/game/aim_joint.h"
#include "gow1/core/quat.h"
#include "gow1/core/trig.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/render/view.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries: +8 the handle, +0x10 the object)
}

namespace gowc::game {

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
}  // namespace

// @gow2 0006cb24  (GOW1 vec_turn_within 0x80df0 does it the other way round) `from` turned towards `to` by `max`
// radians when they are further apart than that (from . to below cos max), else `to`: about the normalized to x from
// axis, the sign from (from x axis) . to (0 when that is 0)
engine::Vec4* vec_turn_within2(f32 max, engine::Vec4* out, engine::Vec4 from, engine::Vec4 to) {
    const f32 fx = from.x, fy = from.y, fz = from.z, fw = from.w;
    const f32 tx = to.x, ty = to.y, tz = to.z, tw = to.w;
    const f32 cmax = math::sin_cos(max, 1);
    if (std::fmaf(tz, fz, std::fmaf(tx, fx, ty * fy)) >= cmax) {
        *out = engine::Vec4{tx, ty, tz, tw};
        return out;
    }
    f32 ay = std::fmaf(tx, fz, -(tz * fx));
    f32 ax = std::fmaf(tz, fy, -(ty * fz));
    f32 az = std::fmaf(ty, fx, -(tx * fy));
    const f32 len = std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, ay * ay)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        az = az * inv;
        ax = ax * inv;
        ay = ay * inv;
    }
    const f32 s = std::fmaf(std::fmaf(fx, ay, -(fy * ax)), tz,
                            std::fmaf(std::fmaf(fy, az, -(fz * ay)), tx, std::fmaf(fz, ax, -(fx * az)) * ty));
    const f32 sign = s < 0.0f ? -1.0f : (s <= 0.0f ? 0.0f : 1.0f);
    engine::Mat4 r;
    for (int i = 0; i < 16; i++) r.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    render::mat4_axis_rotation(max * sign, &r, engine::Vec4{ax, ay, az, 0.0f});
    auto M = [&](int i) { return f32(r.m[i]); };
    out->x = std::fmaf(fw, M(12), std::fmaf(fz, M(8), std::fmaf(fx, M(0), fy * M(4))));
    out->w = std::fmaf(fw, M(15), std::fmaf(fz, M(11), std::fmaf(fx, M(3), fy * M(7))));
    out->y = std::fmaf(fw, M(13), std::fmaf(fz, M(9), std::fmaf(fx, M(1), fy * M(5))));
    out->z = std::fmaf(fw, M(14), std::fmaf(fz, M(10), std::fmaf(fx, M(2), fy * M(6))));
    return out;
}

// @gow2 0006ce10  (GOW1 creature_aim_joint 0x87d5c) the look-at joint (+0x27c): its blend +0x288 eases 5% of the way
// to +0x28c (cleared for the next frame); from 0.01 on the joint turns to the point (slot 32) of the object the hit
// volume set (+0x1c0) looks at (its +0x48 handle), tilted back by +0x280 radians, at most +0x284 radians
// (engine::aim_joint_turn).
void creature_aim_joint2(u8* c) {
    const f32 a0 = f(c, 0x288);
    const f32 a = std::fmaf(f32(f(c, 0x28c)) - a0, engine::pc_ease2(0.05f), a0);
    w(c, 0x28c) = 0;
    f(c, 0x288) = a;
    if (a < 0.01f) return;
    const u32 h = w(p8(u32(w(c, 0x1c0))), 0x48);
    const s32 jb = s16(at<be<u16>>(c, 0x27c));
    if (h & 0xe0000000u) return;
    u8* e = p8(u32(g_00577518) + (h & 0x1ff) * 12 + 8);
    if (u32(w(e, 0)) != h) return;
    void* target = p8(u32(w(e, 8)));
    if (u32(w(e, 8)) == 0) return;
    engine::Model* m = ptr<engine::Model>(u32(w(p8(u32(w(c, 4))), 0xfc)));
    engine::aim_joint_turn(m, jb, target, 32, f(c, 0x280), f(c, 0x284), a, vec_turn_within2);
}

}  // namespace gowc::game
