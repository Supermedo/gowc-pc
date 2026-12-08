// SuperMedo God of War Collection PC - decompiled GOW1/GOW2: a mirror as a game-view source (moved from
// src/gow1/game/game_view.cpp; GOW2 0x236cf0 / 0x236b68 / 0x236c44 and its vtables 0x515690 /
// 0x515680 are the same code). A source (0x30 bytes) sits on the game view's ring (+0x1c); the game view's frame asks
// its vtable for a camera: a mirror reflects the eye in its plane. SCR_Mirror (game_view.cpp / vslots_hi2.cpp) adds
// one to each game view that exists.
#include <cmath>

#include "sdk/cxxrt.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::u8 g_006a0fec[];   // the game views (two slots; game_init fills the first)
}

namespace gowc::engine { struct C13Part; }

namespace gowc::game {

struct GameView;      // game_view.cpp (GOW1) / src/gow2/game/game_view2.cpp (GOW2), 0x28 bytes
struct ViewSource;    // game_view.cpp: the layout below
struct MirrorState;   // game_view.cpp: the layout below

namespace {
struct ViewSourceVt {
    void (*camera)(engine::Mat4* out, ViewSource* self, engine::Mat4 eye, f32* near_plane);   // 0x00
};
struct Source {
    bep<const ViewSourceVt> vt;       // 0x00
    engine::Vec4 facing;              // 0x04 its node's forward axis (unit), w: its plane offset
    engine::Vec4 toward;              // 0x14
    bep<engine::C13Part> node;        // 0x24
    be<u32> fade;                     // 0x28
    be<u32> keep_bit7;                // 0x2c
};
GOWC_SIZE(Source, 0x30);
// a link of the view's source ring (from pool 12)
struct SourceLink {
    bep<SourceLink> next;   // 0x00
    bep<SourceLink> prev;   // 0x04
    bep<Source> source;     // 0x08
};
// SCR_Mirror's state (game_view.cpp MirrorState, the object's +0x4c)
struct Mirror {
    be<u32> fade;                    // 0x00
    be<u32> keep_bit7;               // 0x04
    bep<engine::C13Part> model;      // 0x08
    bep<Source> sources[2];          // 0x0c one per game view
};
GOWC_SIZE(Mirror, 0x14);

bep<GameView>* game_views() { return reinterpret_cast<bep<GameView>*>(g_006a0fec); }

// @gow1 00144a20 @gow2 00236cf0  a mirror's camera: the eye matrix reflected in the mirror's plane (facing, its w the
// plane offset). The eye's position and the three points eye - row 2, eye - row 0, eye + row 1 are reflected;
// the rows of the result are the unit directions from the reflected eye to them (rows 0 and 2 negated)
void mirror_camera(engine::Mat4* out, ViewSource* self_, engine::Mat4 eye, f32*) {
    const Source* self = reinterpret_cast<const Source*>(self_);
    const f32 nx = self->facing.x, ny = self->facing.y, nz = self->facing.z, w = self->facing.w;
    // p + (n.p - w) * -2 * n, the dot taken y, x, z
    auto reflect = [&](f32 px, f32 py, f32 pz, f32& rx, f32& ry, f32& rz) {
        const f32 t = (std::fmaf(nz, pz, std::fmaf(nx, px, ny * py)) - w) * -2.0f;
        ry = std::fmaf(ny, t, py);
        rx = std::fmaf(nx, t, px);
        rz = std::fmaf(nz, t, pz);
    };
    // the unit vector, the length taken y, x, z (a zero vector is kept)
    auto unit = [](f32& x, f32& y, f32& z) {
        const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            z = z * inv;
            y = y * inv;
            x = x * inv;
        }
    };
    const f32 ex = eye.m[12], ey = eye.m[13], ez = eye.m[14];
    f32 rx, ry, rz;
    reflect(ex, ey, ez, rx, ry, rz);
    f32 ax, ay, az;   // eye - row 2
    reflect(ex - f32(eye.m[8]), ey - f32(eye.m[9]), ez - f32(eye.m[10]), ax, ay, az);
    ax = ax - rx;
    ay = ay - ry;
    az = az - rz;
    unit(ax, ay, az);
    f32 bx, by, bz;   // eye - row 0
    reflect(ex - f32(eye.m[0]), ey - f32(eye.m[1]), ez - f32(eye.m[2]), bx, by, bz);
    bx = bx - rx;
    by = by - ry;
    bz = bz - rz;
    unit(bx, by, bz);
    f32 cx, cy, cz;   // eye + row 1
    reflect(ex + f32(eye.m[4]), ey + f32(eye.m[5]), ez + f32(eye.m[6]), cx, cy, cz);
    cx = cx - rx;
    cy = cy - ry;
    cz = cz - rz;
    unit(cx, cy, cz);
    out->m[4] = cx;
    out->m[5] = cy;
    out->m[6] = cz;
    *reinterpret_cast<be<u32>*>(&out->m[7]) = 0u;
    out->m[11] = -0.0f;
    out->m[12] = rx;
    out->m[13] = ry;
    out->m[14] = rz;
    out->m[0] = -bx;
    out->m[1] = -by;
    out->m[2] = -bz;
    out->m[8] = -ax;
    out->m[9] = -ay;
    out->m[10] = -az;
    out->m[15] = 1.0f;
    out->m[3] = -0.0f;
}

void view_source_pure(engine::Mat4*, ViewSource*, engine::Mat4, f32*) { gowc::sdk::pure_virtual_called(); }
const ViewSourceVt k_view_source_vt = {view_source_pure};   // @gow1 004d49d0 @gow2 00515690
const ViewSourceVt k_mirror_source_vt = {mirror_camera};    // @gow1 004d49c0 @gow2 00515680
}  // namespace

// @gow1 00144898 @gow2 00236b68  a mirror source (the node, its fade and bit-7 words) on the front of the view's ring
ViewSource* game_view_add_mirror(GameView* g, engine::C13Part* node, u32 fade, u32 keep_bit7) {
    auto* src = static_cast<Source*>(mem::heap_alloc(mem::heap_current(), 0x30, 0x10));
    src->vt = &k_view_source_vt;
    src->node = node;
    src->fade = fade;
    src->keep_bit7 = keep_bit7;
    src->vt = &k_mirror_source_vt;
    auto* l = static_cast<SourceLink*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    l->next = nullptr;
    l->source = src;
    auto* ring = reinterpret_cast<SourceLink*>(reinterpret_cast<u8*>(g) + 0x1c);   // GameView +0x1c: the ring head
    SourceLink* first = ring->next.get();
    l->prev = ring;
    ring->next = l;
    l->next = first;
    first->prev = l;
    return reinterpret_cast<ViewSource*>(src);
}

// @gow1 0014415c @gow2 00236484  `src` off the view's ring and freed (nothing when it is not there)
void game_view_remove_source(GameView* g, ViewSource* src_) {
    auto* src = reinterpret_cast<Source*>(src_);
    auto* ring = reinterpret_cast<SourceLink*>(reinterpret_cast<u8*>(g) + 0x1c);   // GameView +0x1c: the ring head
    SourceLink* l = ring->next.get();
    if (l == ring) return;
    while (l->source.get() != src) {
        l = l->next.get();
        if (l == ring) return;
    }
    SourceLink* prev = l->prev.get();
    prev->next = l->next.get();
    SourceLink* next = l->next.get();
    l->next = nullptr;
    next->prev = prev;
    l->prev = nullptr;
    mem::pool_free(mem::g_heaps.pool_12.get(), l);
    mem::free(src);
}

// @gow1 00144974 @gow2 00236c44  a source in each game view that has none yet
void mirror_update(MirrorState* m_) {
    auto* m = reinterpret_cast<Mirror*>(m_);
    for (u32 i = 0; i < 2; ++i) {
        GameView* g = game_views()[i].get();
        if (g && !m->sources[i])
            m->sources[i] = reinterpret_cast<Source*>(game_view_add_mirror(g, m->model.get(), u32(m->fade), u32(m->keep_bit7)));
    }
}

}  // namespace gowc::game
