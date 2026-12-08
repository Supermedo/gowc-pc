// SuperMedo God of War Collection PC - decompiled GOW1: the lights' table and the lights on a sphere
// (see light.h).
#include "gowc/game.h"
#include "gow1/engine/light.h"

#include <cmath>

#include "gow1/engine/sphere_table.h"
#include "gow1/engine/view_camera.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::bep<gowc::engine::ObjClass> g_006a0fc8;   // the lights' default level (level_sets.cpp)
extern gowc::bep<gowc::render::View> g_006a0fe0;       // the view being drawn (server_class.cpp)
}

namespace gowc::engine {

namespace {
inline f32 fmadd(f32 a, f32 b, f32 c) { return std::fma(a, b, c); }   // PPU fmadds: one rounding

constexpr f32 kMaxRadius = 1000.0f;     // TOC 0x4fffa0
constexpr f32 kMinStrength = 1e-5f;     // TOC 0x4fffb8 (0x3727c5ac)

// one of the two light slots of the block: the summed direction, the brightest colour and how many lights
struct Slot {
    f32 x = 0.0f, y = 0.0f, z = 0.0f;
    f32 r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
    u32 count = 0;
};

inline f32 keep_max(f32 old, f32 v) { return old > v ? old : v; }

// the slot written into the block: its direction (normalized) turned into view space by the view matrix's
// rotation (its translation row times 0), its colour and the largest of alpha, blue, red and green
void slot_store(LightsBlock* out, u32 k, const Slot& s, const Mat4& V) {
    f32 x = s.x, y = s.y, z = s.z;
    const f32 len = std::sqrt(fmadd(z, z, fmadd(x, x, y * y)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        z = z * inv;
        x = inv * x;
        y = y * inv;
    }
    // the PS3's compare chain (its NaN cases differ between the two paths, kept)
    f32 m0, m;
    bool to_green;
    if (s.a >= s.b) {
        m0 = s.a;
        to_green = s.g >= s.r;
    } else {
        m0 = s.b;
        to_green = !(s.g < s.r);
    }
    if (to_green) m = m0 > s.g ? m0 : s.g;
    else m = m0 <= s.r ? s.r : m0;
    auto col = [&](int c) {
        f32 v = y * f32(V.m[4 + c]);
        v = fmadd(x, V.m[c], v);
        v = fmadd(z, V.m[8 + c], v);
        return fmadd(V.m[12 + c], 0.0f, v);
    };
    out->dir_z[k] = col(2);
    out->dir_x[k] = col(0);
    out->dir_y[k] = col(1);
    be<f32>* c = k ? out->color1 : out->color0;
    c[3] = m;
    c[0] = s.r;
    c[1] = s.g;
    c[2] = s.b;
}

void slot_clear(LightsBlock* out, u32 k) {
    out->dir_x[k] = 0.0f;
    out->dir_y[k] = 0.0f;
    out->dir_z[k] = 0.0f;
    be<f32>* c = k ? out->color1 : out->color0;
    c[3] = 0.0f;
    c[0] = 0.0f;
    c[1] = 0.0f;
    c[2] = 0.0f;
}
}  // namespace

// @gow1 00188874 @gow2 0027db68  a lights server's active lights: the always-on ones into the default level's list, the
// others into the table (their position and range)
void lights_add_server(ObjClass* server, SphereTable* table) {
    auto* def = static_cast<LightsLevel*>(g_006a0fc8.get());
    for (ObjLink* link = server->active.get(); link; link = link->next.get()) {
        auto* l = reinterpret_cast<Light*>(obj_from_active_link(link));
        if (u32(l->flags) & kLightAlways) {
            const u32 n = def->always_count;
            def->always_count = n + 1;
            def->always[n] = l;
        } else {
            const Vec4 s{f32(l->pos[0]), f32(l->pos[1]), f32(l->pos[2]), f32(l->_c4[2])};
            sphere_table_add(table, s, addr_of(l), 0);
        }
    }
}

// @gow1 0018895c @gow2 0027dc50  the table and the always-on list made again from every active lights server
void lights_rebuild(LightsLevel* l) {
    l->always_count = 0;
    auto* table = ptr<SphereTable>(u32(l->_3c));
    sphere_table_clear(table);
    ObjLink* link = l->active.get();
    l->dirty = 0;
    for (; link; link = link->next.get()) {
        ObjHdr* h = obj_from_active_link(link);
        // the server's header is 4 bytes in (a null-checked base cast)
        auto* server = h ? reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(h) - 4) : nullptr;
        lights_add_server(server, ptr<SphereTable>(u32(l->_3c)));
    }
}

#if GOWC_GAME == 1   // GOW2 has its own lights_on_sphere (0x27e664: a second flag, more state; GOW2's Light has no +0xd0)
// @gow1 0018938c  the lights on a sphere (radius at most 1000), summed into the block the model's meshes
// read. A light's strength falls from its alpha at its centre to its edge strength at its near radius,
// then to 0 at its range (distances from the sphere's centre less a third of its radius). Ambient lights
// (type 0 / 8) are averaged; the others add their direction to slot 0 or 1 (by +0xd0) and keep the
// brightest colour of the slot. With `desaturate`, a light's colour first moves towards its largest
// component by its +0xe4.
LightsBlock* lights_on_sphere(LightsLevel* L, Vec4* dominant, Vec4 sphere, u32 desaturate) {
    const f32 sx = sphere.x, sy = sphere.y, sz = sphere.z;
    f32 r = sphere.w;
    if (r > kMaxRadius) r = kMaxRadius;
    if (u32(L->dirty)) lights_rebuild(L);
    // The table gives at most 32; the always-on lights in reach are appended without a bound. On the PS3
    // more than 32 in all run into its own locals (zeroed right after: a null light read); here the list
    // has room for the 12 always-on ones.
    be<u32> list[32 + 12];
    s32 n = sphere_table_query(ptr<SphereTable>(u32(L->_3c)), Vec4{sx, sy, sz, r}, list, 0x20);
    for (u32 i = 0; i < u32(L->always_count); ++i) {
        Light* l = L->always[i];
        const f32 dy = f32(l->pos[1]) - sy;
        const f32 dx = f32(l->pos[0]) - sx;
        const f32 reach = r + f32(l->_c4[2]);
        const f32 dz = f32(l->pos[2]) - sz;
        if (fmadd(dz, dz, fmadd(dx, dx, dy * dy)) <= reach * reach) list[n++] = addr_of(l);
    }
    const f32 third = r / 3.0f;
    f32 amb_r = 0.0f, amb_g = 0.0f, amb_b = 0.0f, amb_a = 0.0f;
    s32 amb_count = 0;
    Slot slots[2];
    f32 dom_x = 0.0f, dom_y = 0.0f, dom_z = 0.0f, dom_w = 0.0f;
    if (n > 0) {
        for (u32 i = 0; i < u32(n); ++i) {
            Light* l = ptr<Light>(list[i]);
            const f32 dy = f32(l->pos[1]) - sy;
            const f32 dx = f32(l->pos[0]) - sx;
            const f32 dz = f32(l->pos[2]) - sz;
            const f32 d = std::sqrt(fmadd(dz, dz, fmadd(dx, dx, dy * dy))) - third;
            const f32 range = l->_c4[2];
            f32 k = 0.0f;
            if (!(d > range)) {
                const f32 near_r = l->_c4[0];
                if (d <= near_r) {
                    const f32 t = d / near_r;
                    k = fmadd(1.0f - t, l->color[3], t * f32(l->_c4[1]));
                } else {
                    const f32 t = (d - near_r) / (range - near_r);
                    k = (1.0f - t) * f32(l->_c4[1]);
                }
            }
            const f32 s = k * f32(l->_e0);
            f32 ca = l->color[3], cb = l->color[2], cg = l->color[1], cr = l->color[0];
            if (desaturate) {
                const f32 grey = l->_e4;
                if (grey > 0.0f) {
                    f32 m = cg > cr ? cg : cr;
                    if (!(m >= cb)) m = cb;
                    const f32 db = m - cb, dr = m - cr, da = ca - ca, dg = m - cg;   // (sic: alpha - alpha)
                    cb = fmadd(db, grey, cb);
                    cr = fmadd(dr, grey, cr);
                    ca = fmadd(da, grey, ca);
                    cg = fmadd(dg, grey, cg);
                }
            }
            const u32 type = l->flags;
            if (type == 0 || type == 8) {
                amb_a = fmadd(ca, s, amb_a);
                ++amb_count;
                amb_r = fmadd(cr, s, amb_r);
                amb_g = fmadd(cg, s, amb_g);
                amb_b = fmadd(cb, s, amb_b);
                continue;
            }
            if (!(std::fabs(s) > kMinStrength)) continue;
            f32 vx, vy, vz, w;
            if (!(type & 1)) {
                w = l->dir[3];
                vz = l->dir[2];
                vy = l->dir[1];
                vx = l->dir[0];
            } else {
                // a point light: the direction to it (normalized), w its +0x1c less the radius
                f32 py = f32(l->pos[1]) - sy;
                f32 px = f32(l->pos[0]) - sx;
                f32 pz = f32(l->pos[2]) - sz;
                w = l->pos[3];
                const f32 len = std::sqrt(fmadd(pz, pz, fmadd(px, px, py * py)));
                if (len != 0.0f) {
                    const f32 inv = 1.0f / len;
                    pz = pz * inv;
                    px = px * inv;
                    py = py * inv;
                }
                w = w - r;
                vx = px;
                vy = py;
                vz = pz;
            }
            const f32 wx = vx * s, wy = vy * s, wz = vz * s;
            Slot& slot = slots[u16(l->_d0) == 0 ? 0 : 1];
            slot.r = keep_max(slot.r, cr * s);
            slot.g = keep_max(slot.g, cg * s);
            slot.b = keep_max(slot.b, cb * s);
            slot.a = keep_max(slot.a, ca * s);
            slot.x = slot.x + wx;
            ++slot.count;
            slot.y = slot.y + wy;
            slot.z = slot.z + wz;
            if (type & 4) {
                dom_x = dom_x + wx;
                dom_w = fmadd(w, s, dom_w);
                dom_y = dom_y + wy;
                dom_z = dom_z + wz;
            }
        }
        if (amb_count > 0) {
            const f32 c = f32(f64(s64(amb_count)));
            amb_a = 0.0f;
            amb_g = amb_g / c;
            amb_r = amb_r / c;
            amb_b = amb_b / c;
        }
    }
    auto* arena = render::g_video.arena.get();
    auto* out = reinterpret_cast<LightsBlock*>(arena->hi.get() - sizeof(LightsBlock));
    arena->hi = reinterpret_cast<u8*>(out);
    out->_60 = 8;
    out->ambient[0] = amb_r;
    out->ambient[3] = amb_a;
    out->ambient[1] = amb_g;
    out->ambient[2] = amb_b;
    const Mat4& V = *camera_view(view_camera(g_006a0fe0.get()));
    if (dominant) {
        f32 x = dom_x, y = dom_y, z = dom_z;
        const f32 len = std::sqrt(fmadd(z, z, fmadd(x, x, y * y)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            z = z * inv;
            x = x * inv;
            y = y * inv;
        }
        dominant->w = dom_w;
        dominant->x = x;
        dominant->y = y;
        dominant->z = z;
    }
    if (slots[0].count) slot_store(out, 0, slots[0], V);
    else slot_clear(out, 0);
    if (slots[1].count) slot_store(out, 1, slots[1], V);
    else slot_clear(out, 1);
    return out;
}
#endif  // GOWC_GAME == 1

}  // namespace gowc::engine
