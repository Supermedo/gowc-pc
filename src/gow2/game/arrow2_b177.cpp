// SuperMedo God of War Collection PC - decompiled GOW2: projectile (arrow) helpers below 0x100000 (GOW1's arrows are src/gow1/orb/arrow.cpp). Checked against the asm.
#include "gowc/types.h"
#include <cmath>
#include "gow1/engine/object.h"
#include "gow1/engine/c13_part.h"
#include "engine/game/obj_handles.h"
#include "gow2/game/effect_handle2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;      // the object handle table
extern gowc::be<gowc::u32> g_007eec74[];    // the child-list slot of each class
extern gowc::u8 g_00821fc8[0x414];          // the engine's class table (+0x58 the level class 0x822020)
}

namespace gowc::engine {
Instance* instance_from_name2(const char* name);             // 0x24ee58 (instance2.cpp)
void instance_set_time_group2(Instance* in, s16 group);      // 0x24c484 (instance2.cpp)
}
namespace gowc::orb {
void fx_handle_construct_named_up2(FxHandle2* h, const char* name, u32 flags, engine::Vec4 pos, engine::Vec4 up,
                                   engine::Instance* parent, s32 joint);   // 0xc806c (effect_handle2.cpp)
}

namespace gowc::game {
void c13_part_set_alpha2(engine::C13Part* o, f32 alpha);    // 0x27c620 (creature2.cpp)
extern const orb::GameHandleVt k_arrow_handle_vt_b181;       // 0x511e70 (arrow_flight_b181.cpp)

namespace {
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
be<u32>& wr(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }
be<f32>& fr(void* p, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(p) + off); }
// a self-relative pointer at p (0: none)
u32 self_rel(const u8* p) {
    const u32 off = word(p, 0);
    return off ? off + addr_of(p) : 0u;
}
}  // namespace

// @gow2 000bdda0  a frame looking along `dir` at `pos`: row 2 = -dir normalized (w -dir.w), row 0 = (0, 1, 0) x
// row 2 normalized ((1, 0, 0) x row 2 when that is shorter than 0.5^2), row 1 = row 2 x row 0 (w 0), row 3 = pos.
// A dir of length^2 <= 0.01 only sets row 3. (The PS3 multiplies the constant zeros out.)
engine::Mat4* frame_from_dir_b177(engine::Mat4* out, engine::Vec4 dir, engine::Vec4 pos) {
    be<f32>* m = out->m;
    const f32 dx = dir.x, dy = dir.y, dz = dir.z;
    if (std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)) > 0.01f) {
        f32 X = -dx, Y = -dy, Z = -dz;
        const f32 l = std::sqrt(std::fmaf(Z, Z, std::fmaf(X, X, Y * Y)));
        if (l != 0.0f) {
            const f32 inv = 1.0f / l;
            Z = -dz * inv;
            X = -dx * inv;
            Y = -dy * inv;
        }
        const f32 X0 = X * 0.0f, Z0 = Z * 0.0f, Y0 = Y * 0.0f;
        // (0, 1, 0) x row 2
        f32 ax = Z - Y0, ay = X0 - Z0, az = Y0 - X;
        f32 l2 = std::fmaf(az, az, std::fmaf(ax, ax, ay * ay));
        const f32 la = std::sqrt(l2);
        if (la != 0.0f) {
            const f32 inv = 1.0f / la;
            ax = ax * inv;
            ay = ay * inv;
            az = az * inv;
            l2 = std::fmaf(az, az, std::fmaf(ay, ay, ax * ax));
        }
        if (l2 < 0.5f) {
            // (1, 0, 0) x row 2
            const f32 by = X0 - Z, bx = Z0 - Y0, bz = Y - X0;
            ax = bx;
            ay = by;
            az = bz;
            const f32 lb = std::sqrt(std::fmaf(bz, bz, std::fmaf(bx, bx, by * by)));
            if (lb != 0.0f) {
                const f32 inv = 1.0f / lb;
                az = bz * inv;
                ax = bx * inv;
                ay = by * inv;
            }
        }
        m[0] = ax;
        m[1] = ay;
        m[2] = az;
        m[3] = 0.0f;
        m[4] = std::fmaf(az, Y, -(Z * ay));
        m[7] = 0.0f;
        m[5] = std::fmaf(Z, ax, -(az * X));
        m[6] = std::fmaf(ay, X, -(ax * Y));
        m[8] = X;
        m[11] = -f32(dir.w);
        m[9] = Y;
        m[10] = Z;
    }
    m[12] = pos.x;
    m[15] = pos.w;
    m[13] = pos.y;
    m[14] = pos.z;
    return out;
}

// @gow2 000be654 @gow2 000be12c  (GOW1 arrow_construct 0xabd70, reworked; 0xbe12c is a byte-identical copy) a new arrow h (handle tables 0x511e90, then 0x511e70; an
// object handle of kind 5): template t (+0x2c), its object (+0x30) spawned by the template's name (+0x18; none: dead
// at once, flag 0x80000000) and placed at pos looking along dir (0xbdda0); +0x44 and the four words +0x48 cleared.
// +0x38 the shooter's handle and +0x40 its instance's +0xec word (bit 0: the arrow's object in time group 2 with its
// +0xf0 bit 0x10 cleared); the model part's alpha 1; +0x34 the trail effect (the template's +0x1c name, made on the
// arrow's place with row 0 as up, flags 1, joint -3) when it is live; +0xc the velocity dir x t+8; +0x58 0, +0x5c
// the gravity, +0x3c the target, +0x1c the aim point, flags 0
void arrow_construct_b177(u8* h, u8* t, u32 owner, engine::Vec4 pos, engine::Vec4 dir, f32 gravity, u32 target,
                          engine::Vec4 aim) {
    wr(h, 0) = 0x00511e90u;
    wr(h, 4) = 0u;
    be<u32> handle;
    engine::obj_handle_create(&handle, ptr<engine::HandleTable>(u32(g_00577518)), nullptr, h, 5);
    reinterpret_cast<orb::GameHandle*>(h)->vt = &k_arrow_handle_vt_b181;   // (table 0x511e70)
    wr(h, 8) = u32(handle);
    wr(h, 0x2c) = addr_of(t);
    engine::Instance* in = engine::instance_from_name2(ptr<const char>(self_rel(t + 0x18)));
    wr(h, 0x30) = addr_of(in);
    wr(h, 0x44) = 0u;
    for (u32 i = 0; i < 4; ++i) wr(h, 0x48 + 4 * i) = 0u;
    if (!word(h, 0x30)) {
        wr(h, 4) = word(h, 4) | 0x80000000u;
        return;
    }
    engine::Mat4 m;
    frame_from_dir_b177(&m, dir, pos);
    in = ptr<engine::Instance>(word(h, 0x30));
    in->local = m;
    engine::node_touch(in);
    wr(h, 0x38) = owner;
    const u32 e = u32(g_00577518) + 8 + (owner & 0x1ff) * 12;
    wr(h, 0x40) = 0u;
    if (word(ptr<u8>(e), 0) == owner) {
        if (const u32 oin = word(ptr<u8>(e), 4)) {
            wr(h, 0x40) = word(ptr<u8>(oin), 0xec);
            if (word(ptr<u8>(oin), 0xec) & 1u) {
                engine::instance_set_time_group2(ptr<engine::Instance>(word(h, 0x30)), 2);
                auto* f0 = reinterpret_cast<be<u16>*>(ptr<u8>(word(h, 0x30)) + 0xf0);
                *f0 = u16(u16(*f0) & ~0x10u);
            }
        }
    }
    {   // the model part (class 15's child slot)
        const u32 link = word(ptr<u8>(word(h, 0x30)), 0xb8 + u32(g_007eec74[15]) * 4);
        if (link && link - 0x14) c13_part_set_alpha2(ptr<engine::C13Part>(link - 0x14), 1.0f);
    }
    wr(h, 0x34) = 0u;
    // (NB the PS3 reads the name's first byte at 0 for a template without a trail name)
    const u32 trail = self_rel(t + 0x1c);
    if (trail && *ptr<const char>(trail) != 0) {
        u8* o = ptr<u8>(word(h, 0x30));
        const engine::Vec4 p{fr(o, 0x50), fr(o, 0x54), fr(o, 0x58), fr(o, 0x5c)};
        const engine::Vec4 up{fr(o, 0x20), fr(o, 0x24), fr(o, 0x28), fr(o, 0x2c)};
        engine::ObjClass* lc = ptr<engine::ObjClass>(word(g_00821fc8, 0x58));
        orb::FxHandle2* fx = orb::fx_handle_alloc2(ptr<u8>(u32(lc->vt->slot_48(lc))));
        if (fx) orb::fx_handle_construct_named_up2(fx, ptr<const char>(trail), 1, p, up, nullptr, -3);   // (PC: no handle, none)
        if (fx && s32(u32(fx->flags)) >= 0) wr(h, 0x34) = u32(fx->handle);
    }
    const f32 v = fr(ptr<u8>(word(h, 0x2c)), 8);
    fr(h, 0xc) = v * f32(dir.x);
    fr(h, 0x18) = v * f32(dir.w);
    fr(h, 0x10) = v * f32(dir.y);
    fr(h, 0x14) = v * f32(dir.z);
    wr(h, 0x58) = 0u;
    fr(h, 0x5c) = gravity;
    wr(h, 0x3c) = target;
    wr(h, 4) = 0u;
    fr(h, 0x1c) = aim.x;
    fr(h, 0x28) = aim.w;
    fr(h, 0x20) = aim.y;
    fr(h, 0x24) = aim.z;
}

}  // namespace gowc::game
