// SuperMedo God of War Collection PC - decompiled GOW1: a model-instance-unit debug
// pieces with no caller left in GOW1: the debug drawer's 3D text labels added, aged (with its two line
// lists) and drawn at their projected points.
#include <cmath>

#include "gow1/render/debug_labels.h"
#include "gow1/render/dinkum_vector.h"
#include "gow1/render/gfx.h"

namespace gowc::render {

namespace {
ps3std::vector<DebugLabel>* labels(u8* owner) { return reinterpret_cast<ps3std::vector<DebugLabel>*>(owner + 0x40); }

// a line of the drawer's two line lists (+0, +0x10): four words and its frames left
struct DebugLine {
    be<u32> w[4];   // 0x00
    be<s32> ttl;    // 0x10
};
static_assert(sizeof(DebugLine) == 0x14);
}  // namespace

// The labels of the vector at +0x40 of `owner` (first +0x44, last +0x48) drawn with font 0: each point
// through M = matrix_290 x matrix_050 (row vectors; every entry fused as fma(B[i][3], A[3][j],
// fma(B[i][2], A[2][j], fma(B[i][0], A[0][j], B[i][1] * A[1][j])))), left out when its depth z / w is 1 or
// more; at ((x / w + 1) / 2 * surface width, (1 - y / w) / 2 * surface height)
// @gow1 00221220 @gow2 00170f60
void debug_labels_draw(u8* owner) {
    Gfx* g = g_gfx.get();
    DebugLabel* first = labels(owner)->first.get();
    if (!first) return;
    const u32 bytes = addr_of(labels(owner)->last.get()) - addr_of(first);
    if (!(bytes + 0x37 > 0x6e)) return;   // (fewer than one label, by the PS3's signed size)
    const be<f32>* A = g->matrix_050;
    const be<f32>* B = g->matrix_290;
    f32 M[4][4];
    for (u32 i = 0; i < 4; ++i)
        for (u32 j = 0; j < 4; ++j)
            M[i][j] = std::fmaf(B[i * 4 + 3], A[12 + j],
                                std::fmaf(B[i * 4 + 2], A[8 + j],
                                          std::fmaf(B[i * 4 + 0], A[j], f32(B[i * 4 + 1]) * f32(A[4 + j]))));
    for (DebugLabel* e = first; e != labels(owner)->last.get(); ++e) {
        const f32 py = e->pos[1], px = e->pos[0], pz = e->pos[2];
        const f32 w = M[3][3] + std::fmaf(M[2][3], pz, std::fmaf(M[0][3], px, M[1][3] * py));
        const f32 z = M[3][2] + std::fmaf(M[2][2], pz, std::fmaf(M[0][2], px, M[1][2] * py));
        const f32 inv = 1.0f / w;
        if (z * inv >= 1.0f) continue;
        const f32 y = M[3][1] + std::fmaf(M[2][1], pz, std::fmaf(M[0][1], px, M[1][1] * py));
        const f32 x = M[3][0] + std::fmaf(M[2][0], pz, std::fmaf(M[0][0], px, M[1][0] * py));
        const f32 sx = std::fmaf(x, inv, 1.0f) * 0.5f;
        const f32 sy = (1.0f - y * inv) * 0.5f;
        gfx_draw_text(g, e->text.c_str(), f32(s32(g->surface_width)) * sx, f32(s32(g->surface_height)) * sy, 0,
                      &e->color, 0);
    }
}

namespace {
// pop_back when the vector holds anything by the PS3's signed size test (first set, |bytes| >= one element)
template <class T>
bool any(const ps3std::vector<T>* v, const T* first) {
    if (!first) return false;
    const u32 bytes = addr_of(v->last.get()) - addr_of(first);
    return bytes + (sizeof(T) - 1) > 2 * (sizeof(T) - 1);
}
}  // namespace

// The drawer's frame: the lists at +0x20 and +0x30 emptied; when `advance`, every line of the lists at +0
// and +0x10 and every label (+0x40) one frame older, the ones out of frames replaced by the list's last (which
// is aged in the same pass) and the last dropped
// @gow1 00221654 @gow2 00171394
void debug_drawer_tick(u8* owner, u32 advance) {
    for (u32 off = 0x20; off <= 0x30; off += 0x10) {
        auto* w = reinterpret_cast<be<u32>*>(owner + off);
        if (u32(w[2]) != u32(w[1])) w[2] = u32(w[1]);
    }
    if (!advance) return;
    for (u32 k = 0; k < 2; ++k) {
        auto* v = reinterpret_cast<ps3std::vector<DebugLine>*>(owner + (k != 0 ? 0x10 : 0));
        DebugLine* const first = v->first.get();
        DebugLine* it = first;
        while (it != v->last.get()) {
            it->ttl = s32(it->ttl) - 1;
            if (s32(it->ttl) > 0) {
                ++it;
                continue;
            }
            DebugLine* last = v->last.get();
            if (it + 1 != last) *it = last[-1];
            if (any(v, first)) v->last = last - 1;
        }
    }
    auto* v = labels(owner);
    DebugLabel* it = v->first.get();
    while (it != v->last.get()) {
        it->ttl = s32(it->ttl) - 1;
        if (s32(it->ttl) >= 1) {
            ++it;
            continue;
        }
        DebugLabel* last = v->last.get();
        if (it + 1 != last) *it = last[-1];
        if (any(v, v->first.get())) {
            v->last.get()[-1].~DebugLabel();
            v->last = v->last.get() - 1;
        }
    }
}

// A label added: `text` at `pos` with `size`, the colour *color, +0x30 = `a` and `ttl` frames (push_back of a
// temporary, the vector's _Insert_n 0x3c8318 when it is full)
// @gow1 00221b1c @gow2 0017185c
void debug_label_add(u8* owner, const char* text, const be<f32>* pos, f32 size, const be<u32>* color, u32 a,
                     s32 ttl) {
    DebugLabel l;   // (the PS3 makes its empty string, assigns the text, then fills the rest)
    l.text = text;
    l.pos[1] = f32(pos[1]);
    l.pos[0] = f32(pos[0]);
    l.pos[2] = f32(pos[2]);
    l.size = size;
    l.color = u32(*color);
    l._30 = a;
    l.ttl = ttl;
    dinkum::push_back(labels(owner), l, label_vec_insert_n);
}

}  // namespace gowc::render
