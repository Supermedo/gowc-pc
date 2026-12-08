// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: a light made from its definition and its direction
// set (class 6), split from src/gow1/engine/pooled_server.cpp. The code is the same in both
// games; GOW2's Light has no slot half at +0xd0 (light.h) and its definition no word at +0x48, so the fields after
// them sit 4 bytes lower.
#include <cmath>

#include "gowc/game.h"
#include "gow1/core/trig.h"
#include "gow1/engine/light.h"
#include "gow1/engine/object.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

// a light's definition (the lights record's data, its words byte-swapped by the load)
struct LightDef {
    be<u32> id;            // 0x00
    be<u32> deps;          // 0x04 ring of {next, prev, item} (or 0): the objects it lights; freed by the light
    be<u32> flags;         // 0x08 kLight*
    be<f32> pos[4];        // 0x0c
    be<f32> dir[4];        // 0x1c
    be<f32> color[4];      // 0x2c
    be<f32> _3c[3];        // 0x3c
#if GOWC_GAME == 1
    be<u32> _48;           // 0x48 (kept as a half; GOW2 has no such word)
#endif
    be<f32> spread;        // 0x4c (GOW2 0x48)
    be<f32> cone;          // 0x50 (GOW2 0x4c) the cone's half angle
    be<f32> _54;           // 0x54 (GOW2 0x50)
};
GOWC_SIZE(LightDef, GOWC_PICK(0x58, 0x54));

namespace {

constexpr f32 kLightHalfPi = 1.57079601f;   // TOC 0x4fff68 (0x3fc90fd8)

struct LightRing {
    bep<LightRing> next, prev;
    bep<ObjHdr> item;
};

}  // namespace

// @gow1 00188008 @gow2 0027d30c  a light's direction set (normalized); a spot's cone (spread, half angle) made into its
// falloff and its four side planes
void light_set_dir(Light* l, f32 x, f32 y, f32 z, f32 spread, f32 cone) {
    if (!(u32(l->flags) & kLightDirected)) return;
    l->dir[0] = x;
    l->dir[1] = y;
    l->dir[2] = z;
    l->dir[3] = 0.0f;
    const f32 len = std::sqrt(f32(l->dir[1]) * f32(l->dir[1]) + f32(l->dir[0]) * f32(l->dir[0]) +
                              f32(l->dir[2]) * f32(l->dir[2]));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        const f32 dx = l->dir[0], dy = l->dir[1], dz = l->dir[2];
        l->dir[0] = dx * inv;
        l->dir[1] = dy * inv;
        l->dir[2] = dz * inv;
    }
    if (!(u32(l->flags) & kLightSpot)) {
        l->falloff = 0.0f;
        return;
    }
    l->spread = spread;
    l->cone = cone;
    l->falloff = 1.0f / (1.0f - math::sin_cos(cone, 1));
    const f32 dx = l->dir[0], dy = l->dir[1], dz = l->dir[2];
    // u = dir x (0, 1, 0), v = u x dir: the cone's two side axes
    f32 ux = -dz, uy = 0.0f, uz = dx;
    f32 vx = uy * dz - uz * dy, vy = uz * dx - ux * dz, vz = ux * dy - uy * dx;
    const f32 ul = std::sqrt(uy * uy + ux * ux + uz * uz);
    if (ul != 0.0f) {
        const f32 inv = 1.0f / ul;
        ux *= inv;
        uy *= inv;
        uz *= inv;
    }
    const f32 vl = std::sqrt(vy * vy + vx * vx + vz * vz);
    if (vl != 0.0f) {
        const f32 inv = 1.0f / vl;
        vx *= inv;
        vy *= inv;
        vz *= inv;
    }
    const f32 s = math::sin_cos(kLightHalfPi - f32(l->cone), 0);
    const f32 c = math::sin_cos(kLightHalfPi - f32(l->cone), 1);
    const f32 bx = -dx * c, by = -dy * c, bz = -dz * c;
    auto plane = [](be<f32>* p, f32 x, f32 y, f32 z) {
        p[0] = x;
        p[1] = y;
        p[2] = z;
        p[3] = 0.0f;
    };
    plane(l->planes[0], s * ux + bx, s * uy + by, s * uz + bz);
    plane(l->planes[1], bx - s * ux, by - s * uy, bz - s * uz);
    plane(l->planes[2], s * vx + bx, s * vy + by, s * vz + bz);
    plane(l->planes[3], bx - s * vx, by - s * vy, bz - s * vz);
}

namespace {

// @gow1 001883e4 @gow2 0027d6e8 @gow1 0018862c @gow2 0027d928  a light from its definition; the definition's ring of objects freed (the first of type 3
// kept as its target)
void light_construct(Light* l, const ObjDef* d) {
    auto* def = reinterpret_cast<LightDef*>(const_cast<ObjDef*>(d));
    const u32 id = def->id;
    l->id = (id & 0x0fff0000u) | (id & 0xffffu) | 0x40000000u;
    l->state = 0x20;
    l->next = 0;
    l->prev = 0;
    for (int i = 0; i < 4; ++i) {
        l->pos[i] = f32(def->pos[i]);
        l->dir[i] = f32(def->dir[i]);
        l->color[i] = f32(def->color[i]);
    }
    l->flags = u32(def->flags);
    for (int i = 0; i < 3; ++i) l->_c4[i] = f32(def->_3c[i]);
    l->_e0 = 1.0f;
#if GOWC_GAME == 1
    l->_d0 = u16(u32(def->_48));
#endif
    l->falloff = 0.0f;
    l->_e4 = f32(def->_54);
    if (f32(def->dir[0]) != 0.0f || f32(def->dir[1]) != 0.0f || f32(def->dir[2]) != 0.0f)
        light_set_dir(l, def->dir[0], def->dir[1], def->dir[2], def->spread, def->cone);
    l->target = nullptr;
    l->_e8 = 0;
    auto* ring = ptr<LightRing>(u32(def->deps));
    if (ring) {
        for (LightRing* n = ring->next.get(); n != ring; n = n->next.get()) {
            if ((u32(n->item->id) & 0xffff) == 3) {
                l->target = n->item.get();
                break;
            }
        }
        set_link_pool(reinterpret_cast<mem::Pool*>(ring->item.get()));
        for (LightRing* n = ring->next.get(); n != ring;) {
            LightRing* next = n->next.get();
            link_free(n);
            n = next;
        }
        ring->prev = ring;
        ring->next = ring;
        mem::pool_free(link_pool(), ring);
    }
    def->deps = 0;
}

}  // namespace

// @gow1 0038a5d8 @gow2 00422b98
ObjHdr* lights_server_alloc(ObjClass* c, const ObjDef* def) {
    void* l = mem::pool_alloc(static_cast<PooledServer*>(c)->pool.get());
    light_construct(static_cast<Light*>(l), def);
    return static_cast<ObjHdr*>(l);
}

}  // namespace gowc::engine
