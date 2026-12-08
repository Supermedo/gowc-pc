// SuperMedo God of War Collection PC - decompiled GOW1: next-synth's speaker layouts (0x3edef0..0x3ef968):
// the output formats SCREAM can pan into ("STEREO", "D5.1", ...), each with its table of speaker gains by
// angle and spread. Also the panner that samples those tables (0x3edd10 / 0x3ef180 / 0x3ef4c8) and the
// direction→(azimuth, elevation, length) helpers (0x3ee4e0 / 0x3ee838).
#include <cstring>

#include "gow1/libm/libm.h"
#include "gow1/scream/next_synth.h"

// the gain tables (next-synth's data, 0x5329ac..)
extern "C" {
extern gowc::be<gowc::f32> g_005329ac[], g_00532a7c[], g_00532aec[], g_00532bbc[], g_00532dc4[], g_00532f64[],
    g_005332a4[], g_005335e4[], g_005337ec[], g_005339f4[], g_00533bfc[], g_00533f3c[], g_0053427c[];
}

namespace gowc::snd::nsynth {

namespace {

constexpr f32 kTwoPi = 6.2831855f;
constexpr f32 kPi = 3.1415927f;
constexpr f32 kHalfPi = 1.5707964f;
constexpr f32 kThreeHalfPi = 4.7123890f;

struct LayoutSlot {
    SpeakerLayout layout;
    LayoutNode node;
};
LayoutSlot g_slots[13];             // @gow1 0092426c @gow2 0094d7ec STEREOHP, STEREO, DPL2, D5.1, D5.1PC, D7.1, D7.1PC, D5LCR25..75, D7LCR25..75
bep<LayoutNode> g_layouts;          // @gow1 00924614 @gow2 0094db94
be<s32> g_layout_count;             // @gow1 00924618 @gow2 0094db98
bep<LayoutNode> g_current_layout;   // @gow1 0092461c @gow2 0094db9c

void add(int slot, const char* name, s32 angles, s32 speakers, s32 outputs, be<f32>* gains) {
    LayoutSlot& s = g_slots[slot];
    layout_init(&s.layout, angles, 3, speakers, outputs, 1, gains, 0, 0, 0, name);
    s.node.layout = &s.layout;
    add_layout(&s.node);
}

s32 wrap_angle_index(s32 i, s32 angles) { return i - (i / angles) * angles; }

f32 clamp11(f32 x) {
    if (x < -1.0f) return -1.0f;
    if (x > 1.0f) return 1.0f;
    return x;
}

// out = (azimuth, elevation, length); z_sign +1 faces +Z, -1 faces -Z (PS3 used VSX rsqrt)
void vec_to_angles(f32* out, const f32* v, f32 z_sign) {
    const f32 x = v[0], y = v[1], z = v[2], w = v[3];
    const f32 len2 = x * x + y * y + z * z + w * w;
    out[2] = len2 > 0.0f ? libm::sqrtf(len2) : 0.0f;

    f32 nx = 0.0f, ny = 0.0f, nz = 0.0f;
    if (len2 > 0.0f) {
        const f32 inv = 1.0f / out[2];
        nx = x * inv;
        ny = y * inv;
        nz = z * inv;
    }

    f32 px = x, pz = z;
    const f32 xz2 = px * px + pz * pz;
    if (xz2 > 0.0f) {
        const f32 inv = 1.0f / libm::sqrtf(xz2);
        px *= inv;
        pz *= inv;
    } else {
        px = 0.0f;
        pz = 0.0f;
    }

    f32 az = libm::acosf(clamp11(z_sign * pz));
    if (px < 0.0f) az = kTwoPi - az;
    out[0] = az;

    const f32 elev = libm::acosf(clamp11(nx * px + nz * pz));
    out[1] = ny >= 0.0f ? elev : -elev;
}

}  // namespace

// @gow1 003edbe8 @gow2 00457eb8  3x3 transpose of the upper block + R * translation; W column/row kept
void mat4_prepare(f32* out, const f32* in) {
    out[0] = in[0];
    out[1] = in[4];
    out[2] = in[8];
    out[3] = in[3];
    out[4] = in[1];
    out[5] = in[5];
    out[6] = in[9];
    out[7] = in[7];
    out[8] = in[2];
    out[9] = in[6];
    out[10] = in[10];
    out[11] = in[11];
    const f32 tx = in[12], ty = in[13], tz = in[14];
    out[12] = in[0] * tx + in[1] * ty + in[2] * tz;
    out[13] = in[4] * tx + in[5] * ty + in[6] * tz;
    out[14] = in[8] * tx + in[9] * ty + in[10] * tz;
    out[15] = in[15];
}

// @gow1 003ee348 @gow2 00458618  rows (a×b, b, a) + pos, then mat4_prepare (PS3 used VSX splats)
void basis_mat4(f32* out, const f32* a, const f32* b, const f32* pos) {
    const f32 cx = a[1] * b[2] - a[2] * b[1];
    const f32 cy = a[2] * b[0] - a[0] * b[2];
    const f32 cz = a[0] * b[1] - a[1] * b[0];
    const f32 m[16] = {
        cx,    cy,    cz,    0.0f,
        b[0],  b[1],  b[2],  0.0f,
        a[0],  a[1],  a[2],  0.0f,
        pos[0], pos[1], pos[2], 1.0f,
    };
    mat4_prepare(out, m);
}

// @gow1 003ee4e0 @gow2 004587b0  azimuth from -Z, elevation from Y, length of the vec4
void vec_to_angles_negz(f32* out, const f32* v) { vec_to_angles(out, v, -1.0f); }

// @gow1 003ee838 @gow2 00458b08  same with +Z as the azimuth reference
void vec_to_angles_posz(f32* out, const f32* v) { vec_to_angles(out, v, 1.0f); }

// @gow1 003efc10 @gow2 00459ee0  adjugate (cofactor transpose); PS3 used VSX merges for the signed cofactors
void mat4_adjugate(f32* out, const f32* m) {
    const f32* a = m;
    out[0] = a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] + a[9] * a[7] * a[14] +
             a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
    out[4] = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] - a[8] * a[7] * a[14] -
             a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
    out[8] = a[4] * a[9] * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] + a[8] * a[7] * a[13] +
             a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
    out[12] = -a[4] * a[9] * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] - a[8] * a[6] * a[13] -
              a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
    out[1] = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] - a[9] * a[3] * a[14] -
             a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
    out[5] = a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] + a[8] * a[3] * a[14] +
             a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
    out[9] = -a[0] * a[9] * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] - a[8] * a[3] * a[13] -
             a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
    out[13] = a[0] * a[9] * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] +
              a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
    out[2] = a[1] * a[6] * a[15] - a[1] * a[7] * a[14] - a[5] * a[2] * a[15] + a[5] * a[3] * a[14] +
             a[13] * a[2] * a[7] - a[13] * a[3] * a[6];
    out[6] = -a[0] * a[6] * a[15] + a[0] * a[7] * a[14] + a[4] * a[2] * a[15] - a[4] * a[3] * a[14] -
             a[12] * a[2] * a[7] + a[12] * a[3] * a[6];
    out[10] = a[0] * a[5] * a[15] - a[0] * a[7] * a[13] - a[4] * a[1] * a[15] + a[4] * a[3] * a[13] +
              a[12] * a[1] * a[7] - a[12] * a[3] * a[5];
    out[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4] * a[1] * a[14] - a[4] * a[2] * a[13] -
              a[12] * a[1] * a[6] + a[12] * a[2] * a[5];
    out[3] = -a[1] * a[6] * a[11] + a[1] * a[7] * a[10] + a[5] * a[2] * a[11] - a[5] * a[3] * a[10] -
             a[9] * a[2] * a[7] + a[9] * a[3] * a[6];
    out[7] = a[0] * a[6] * a[11] - a[0] * a[7] * a[10] - a[4] * a[2] * a[11] + a[4] * a[3] * a[10] +
             a[8] * a[2] * a[7] - a[8] * a[3] * a[6];
    out[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9] + a[4] * a[1] * a[11] - a[4] * a[3] * a[9] -
              a[8] * a[1] * a[7] + a[8] * a[3] * a[5];
    out[15] = a[0] * a[5] * a[10] - a[0] * a[6] * a[9] - a[4] * a[1] * a[10] + a[4] * a[2] * a[9] +
              a[8] * a[1] * a[6] - a[8] * a[2] * a[5];
}

// @gow1 003ef968 @gow2 00459c38  determinant splat to all four lanes of *out (returns out)
f32* mat4_det_splat(f32* out, const f32* m) {
    f32 adj[16];
    mat4_adjugate(adj, m);
    const f32 det = m[0] * adj[0] + m[1] * adj[4] + m[2] * adj[8] + m[3] * adj[12];
    out[0] = out[1] = out[2] = out[3] = det;
    return out;
}

// @gow1 003efa28 @gow2 00459cf8  4×4 inverse (adjugate / det)
void mat4_invert(f32* out, const f32* m) {
    mat4_adjugate(out, m);
    const f32 det = m[0] * out[0] + m[1] * out[4] + m[2] * out[8] + m[3] * out[12];
    const f32 s = det != 0.0f ? 1.0f / det : 0.0f;
    for (int i = 0; i < 16; ++i) out[i] *= s;
}

static void normalize3_w0(f32* d, const f32* v) {
    const f32 len2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    if (len2 > 0.0f) {
        const f32 inv = 1.0f / libm::sqrtf(len2);
        d[0] = v[0] * inv;
        d[1] = v[1] * inv;
        d[2] = v[2] * inv;
    } else {
        d[0] = d[1] = d[2] = 0.0f;
    }
    d[3] = 0.0f;
}

// @gow1 003eeb90 @gow2 00458e60  basis (b×a, b, a, row) → invert → transform point → angles (+Z)
// (r5=a, r6=b on the PS3; rows store norm(b), norm(a))
void basis_point_to_angles(f32* out, const f32* row, const f32* a, const f32* b, const f32* point) {
    f32 na[4], nb[4];
    normalize3_w0(nb, b);
    normalize3_w0(na, a);
    const f32 cx = nb[1] * na[2] - nb[2] * na[1];
    const f32 cy = nb[2] * na[0] - nb[0] * na[2];
    const f32 cz = nb[0] * na[1] - nb[1] * na[0];
    const f32 m[16] = {
        cx, cy, cz, 0.0f, nb[0], nb[1], nb[2], 0.0f, na[0], na[1], na[2], 0.0f, row[0], row[1], row[2], row[3],
    };
    f32 inv[16];
    mat4_invert(inv, m);
    f32 r[4];
    r[0] = inv[0] * point[0] + inv[4] * point[1] + inv[8] * point[2] + inv[12] * point[3];
    r[1] = inv[1] * point[0] + inv[5] * point[1] + inv[9] * point[2] + inv[13] * point[3];
    r[2] = inv[2] * point[0] + inv[6] * point[1] + inv[10] * point[2] + inv[14] * point[3];
    r[3] = 1.0f;
    vec_to_angles_posz(out, r);
}

// @gow1 003eee30 @gow2 00459100  M*v (W forced to 1), then vec_to_angles_posz
void mat_vec_to_angles_posz(f32* out, const f32* m, const f32* v) {
    f32 r[4];
    r[0] = m[0] * v[0] + m[4] * v[1] + m[8] * v[2] + m[12] * v[3];
    r[1] = m[1] * v[0] + m[5] * v[1] + m[9] * v[2] + m[13] * v[3];
    r[2] = m[2] * v[0] + m[6] * v[1] + m[10] * v[2] + m[14] * v[3];
    r[3] = 1.0f;
    vec_to_angles_posz(out, r);
}

// @gow1 003ef180 @gow2 00459450  bilinear corner indices + weights into the current layout's gain table
void panner_corners(f32 angle, f32 spread, s32 corners[4], s32* corners2, f32 weights[4]) {
    SpeakerLayout* l = g_current_layout->layout;
    const s32 angles = l->angles;
    const s32 spreads = l->spreads;
    const s32 cell = s32(l->outputs) * s32(l->_18);          // floats per (angle,spread) cell
    const s32 row = cell * angles;                            // one spread row
    const f32 a_step = l->angle_step;
    const f32 s_step = l->spread_step;
    const f32 s_idx_f = (spread + kHalfPi) / s_step;
    const s32 s_idx = s32(s_idx_f);
    const s32 a_idx = s32(angle / a_step);
    const s32 a_next = wrap_angle_index(a_idx + 1, angles);

    if (s_idx < 1) {
        const s32 hi = row * (spreads - 2);
        corners[0] = hi;
        corners[1] = hi;
        corners[2] = a_idx * cell;
        corners[3] = a_next * cell;
    } else if (spreads - 3 < s_idx) {
        const s32 base = row * (s_idx - 1);
        corners[0] = base + a_idx * cell;
        corners[1] = base + a_next * cell;
        const s32 edge = cell + row * (spreads - 2);
        corners[2] = edge;
        corners[3] = edge;
    } else {
        const s32 lo = row * (s_idx - 1);
        const s32 hi = row * s_idx;
        corners[0] = lo + a_idx * cell;
        corners[1] = lo + a_next * cell;
        corners[2] = hi + a_idx * cell;
        corners[3] = hi + a_next * cell;
    }

    if (corners2 != nullptr) {
        if (s32(l->_18) == 1) {
            corners2[0] = corners[0];
            corners2[1] = corners[1];
            corners2[2] = corners[2];
            corners2[3] = corners[3];
        } else {
            const s32 out_row = s32(l->outputs) * angles;
            const s32 out_n = l->outputs;
            if (s_idx_f < 1.0f) {
                const s32 hi = out_row * spreads;
                corners2[0] = hi;
                corners2[1] = hi;
                corners2[2] = out_row + a_idx * out_n;
                corners2[3] = out_row + a_next * out_n;
            } else if (s_idx_f <= kPi - s_step) {
                const s32 lo = out_row * (s_idx - 1);
                corners2[0] = lo + a_idx * out_n;
                corners2[1] = lo + a_next * out_n;
                corners2[2] = s_idx * out_row + a_idx * out_n;
                corners2[3] = s_idx * out_row + a_next * out_n;
            } else {
                corners2[0] = s_idx * out_row + a_idx * out_n;
                corners2[1] = s_idx * out_row + a_next * out_n;
                const s32 edge = out_row * spreads + out_n;
                corners2[2] = edge;
                corners2[3] = edge;
            }
        }
    }

    const f32 fa = angle / a_step - f32(a_idx);
    const f32 fs = s_idx_f - f32(s_idx);
    weights[0] = (1.0f - fa) * (1.0f - fs);
    weights[1] = fa * (1.0f - fs);
    weights[2] = (1.0f - fa) * fs;
    weights[3] = fa * fs;
}

// @gow1 003ef4c8 @gow2 00459798  bilinear sample of the layout gain table (optional level lerp to _30)
void panner_sample(f32 level, const s32* corners, const s32* corners2, const f32* weights, be<f32>* out,
                   be<f32>* out2) {
    SpeakerLayout* l = g_current_layout->layout;
    const s32 outputs = l->outputs;
    const s32 inner = l->_18;
    be<f32>* gains = l->gains;
    be<f32>* alt = reinterpret_cast<be<f32>*>(uintptr_t(u32(l->_30)));
    be<f32>* side = reinterpret_cast<be<f32>*>(uintptr_t(u32(l->_20)));

    if (level >= 1.0f || alt == nullptr) {
        s32 base = 0;
        for (s32 o = 0; o < outputs; ++o) {
            for (s32 j = 0; j < inner; ++j) {
                const s32 i = base + j;
                out[j] = f32(gains[i + corners[0]]) * weights[0] + f32(gains[i + corners[1]]) * weights[1] +
                         f32(gains[i + corners[2]]) * weights[2] + f32(gains[i + corners[3]]) * weights[3];
            }
            if (side != nullptr && out2 != nullptr && corners2 != nullptr) {
                out2[o] = f32(side[o + corners2[0]]) * weights[0] + f32(side[o + corners2[1]]) * weights[1] +
                          f32(side[o + corners2[2]]) * weights[2] + f32(side[o + corners2[3]]) * weights[3];
            }
            out += inner;
            base += inner;
        }
    } else {
        s32 base = 0;
        for (s32 o = 0; o < outputs; ++o) {
            for (s32 j = 0; j < inner; ++j) {
                const s32 i = base + j;
                const f32 a = f32(gains[i + corners[0]]) * weights[0] + f32(gains[i + corners[1]]) * weights[1] +
                              f32(gains[i + corners[2]]) * weights[2] + f32(gains[i + corners[3]]) * weights[3];
                const f32 b = f32(alt[i + corners[0]]) * weights[0] + f32(alt[i + corners[1]]) * weights[1] +
                              f32(alt[i + corners[2]]) * weights[2] + f32(alt[i + corners[3]]) * weights[3];
                out[j] = f32(level * a + (1.0f - level) * b);
            }
            out += inner;
            base += inner;
        }
    }
}

// @gow1 003edd10 @gow2 00457fe0  wrap angle/spread into the table, or a fixed channel (-20000 - ch) → unit gain
void panner_gains(be<f32>* gains, f32 angle, f32 spread, f32 level) {
    const s32 as_i = s32(angle);
    if (as_i <= -20000) {
        const u32 idx = u32(-20000 - as_i);
        if (idx < 8) {
            for (s32 i = 0; i < 8; ++i) gains[i] = 0.0f;
            gains[idx] = 1.0f;
        }
        return;
    }

    while (angle > kTwoPi) angle -= kTwoPi;
    while (angle < 0.0f) angle += kTwoPi;
    while (spread > kTwoPi) spread -= kTwoPi;
    while (spread < -kTwoPi) spread += kTwoPi;
    if (spread < -kHalfPi) spread += kTwoPi;

    if (spread > kThreeHalfPi) {
        spread -= kTwoPi;
    } else if (spread > kHalfPi) {
        spread = kPi - spread;
        if (angle > kPi) angle -= kPi;
        else angle += kPi;
    }

    s32 corners[4];
    f32 weights[4];
    panner_corners(angle, spread, corners, nullptr, weights);
    panner_sample(level, corners, nullptr, weights, gains, nullptr);
}

// @gow1 003edef0 @gow2 004581c0  the built-in layouts; STEREOHP is selected
void init_layouts() {
    add(1, "STEREO", 0x18, 2, 2, g_005329ac);
    add(0, "STEREOHP", 0xc, 2, 2, g_00532a7c);
    add(2, "DPL2", 0x18, 2, 2, g_00532aec);
    add(3, "D5.1", 0x18, 5, 5, g_00532bbc);
    add(4, "D5.1PC", 0x18, 4, 4, g_00532dc4);
    add(5, "D7.1", 0x18, 7, 8, g_00532f64);
    add(6, "D7.1PC", 0x18, 6, 8, g_005332a4);
    add(7, "D5LCR25", 0x18, 5, 5, g_005335e4);
    add(8, "D5LCR50", 0x18, 5, 5, g_005337ec);
    add(9, "D5LCR75", 0x18, 5, 5, g_005339f4);
    add(10, "D7LCR25", 0x18, 7, 8, g_00533bfc);
    add(11, "D7LCR50", 0x18, 7, 8, g_00533f3c);
    add(12, "D7LCR75", 0x18, 7, 8, g_0053427c);
    select_layout(&g_slots[0].node);
}

// @gow1 003eefb0 @gow2 00459280  pushed on the list unless a node of the same layout is in it (that one is returned)
LayoutNode* add_layout(LayoutNode* n) {
    if (g_layouts == nullptr) {
        g_layouts = n;
        n->next = nullptr;
        g_layout_count = 1;
        return n;
    }
    for (LayoutNode* i = g_layouts; i != nullptr; i = i->next)
        if (i->layout == n->layout) return i;
    n->next = g_layouts;
    g_layouts = n;
    g_layout_count = s32(g_layout_count) + 1;
    return n;
}

// @gow1 003ef038 @gow2 00459308  1 if it was the head, 0 if unlinked from the middle, -1 if missing
s32 remove_layout(LayoutNode* n) {
    if (g_layouts == nullptr) return -1;
    if (g_layouts.get() == n) {
        g_layouts = n->next;
        g_layout_count = s32(g_layout_count) - 1;
        return 1;
    }
    for (LayoutNode *prev = g_layouts, *i = g_layouts->next; i != nullptr; prev = i, i = i->next) {
        if (i == n) {
            prev->next = n->next;
            g_layout_count = s32(g_layout_count) - 1;
            return 0;
        }
    }
    return -1;
}

// @gow1 003ef110 @gow2 004593e0
s32 layout_count() { return g_layout_count; }

// @gow1 003ef120 @gow2 004593f0
void get_layouts(bep<LayoutNode>* out) {
    for (LayoutNode* n = g_layouts; n != nullptr; n = n->next) *out++ = n;
}

// @gow1 003ef160 @gow2 00459430
void select_layout(LayoutNode* n) { g_current_layout = n; }

// @gow1 003ef170 @gow2 00459440
LayoutNode* current_layout() { return g_current_layout; }

// @gow1 003ef890 @gow2 00459b60
void layout_init(SpeakerLayout* l, s32 angles, s32 spreads, s32 speakers, s32 outputs, s32 _18, be<f32>* gains,
                 u32 _20, u32 _30, u32 _2c, const char* name) {
    l->gains = gains;
    l->_20 = _20;
    l->speakers = speakers;
    l->_30 = _30;
    l->outputs = outputs;
    l->_18 = _18;
    l->_2c = _2c;
    l->angles = angles;
    l->spreads = spreads;
    l->angle_step = 6.2831855f / f32(f64(s64(angles)));
    l->spread_step = 3.1415927f / f32(f64(s64(spreads - 1)));
    // the PS3 copies 12 bytes from the name whatever its length (what follows the NUL is never read)
    std::strncpy(l->name, name, 12);
}

}  // namespace gowc::snd::nsynth
