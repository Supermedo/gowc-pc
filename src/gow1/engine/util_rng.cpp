// SuperMedo God of War Collection PC - decompiled GOW1: the game's random number generator (see util_rng.h).
#include "gow1/engine/util_rng.h"
#include "gow1/render/video.h"

// not decompiled yet

namespace gowc::engine {

Rng g_rng;   // @gow1 0069df70 @gow2 007f0544

// @gow1 0016e3d4 @gow2 00263d98
void rng_init(Rng* r, u32 ij, u32 kl) {
    s32 i = s32((ij / 177) % 177 + 2);
    s32 j = s32(ij % 177 + 2);
    s32 k = s32((kl / 169) % 178 + 1);
    s32 l = s32(kl % 169);
    for (int n = 1; n <= 97; ++n) {
        f32 s = 0.0f;
        f32 t = 0.5f;
        for (int bit = 24;;) {
            const s32 m = ((i * j) % 179) * k % 179;
            i = j;
            j = k;
            k = m;
            l = (53 * l + 1) % 169;
            if ((l * m) % 64 >= 32) s = s + t;
            if (--bit == 0) break;
            t = t * 0.5f;
        }
        r->u[n] = s;
    }
    r->j97 = 33;
    r->c = 362436.0f / 16777216.0f;
    r->cd = 7654321.0f / 16777216.0f;
    r->cm = 16777213.0f / 16777216.0f;
    r->i97 = 97;
}

// @gow1 0016e578 @gow2 00263f3c
void rng_seed(Rng* r, u32 seed) { rng_init(r, seed % 31329, (seed / 31329) % 30082); }

// @gow1 0016e5c4 @gow2 00263f88
s32 rng_seed_from_frame(Rng* r) {
    s32 seed = s32(::gowc::render::g_video.frame) + 0x2c0b4dc;
    rng_seed(r, u32(seed));
    return seed;
}

// @gow1 0016e608 @gow2 00263fcc
f32 rng_next(Rng* r) {
    s32 i = r->i97;
    s32 j = r->j97;
    f32 c = r->c;
    f32 uni = f32(r->u[i]) - f32(r->u[j]);
    if (uni < 0.0f) uni = uni + 1.0f;
    r->u[i] = uni;
    if (--i == 0) i = 97;
    if (--j == 0) j = 97;
    c = c - f32(r->cd);
    if (c < 0.0f) c = c + f32(r->cm);
    uni = uni - c;
    if (uni < 0.0f) uni = uni + 1.0f;
    r->j97 = j;
    r->c = c;
    r->i97 = i;
    return uni;
}

// @gow1 0016e6bc @gow2 00264080
s32 rng_below(Rng* r, u32 n) { return s32(rng_next(r) * f32(n)); }

// @gow1 0016e710 @gow2 002640d4
bool rng_self_test(Rng* r) {
    static const f32 kExpect[6] = {6533892.0f, 14220222.0f, 7275067.0f, 6172232.0f, 8354498.0f, 10633180.0f};
    rng_init(r, 1802, 9373);
    for (int n = 0; n < 20000; ++n) rng_next(r);
    for (f32 e : kExpect)
        if (rng_next(r) * 4096.0f * 4096.0f != e) return false;
    return true;
}

// @gow1 0016e854 @gow2 00264218
// @gow1-inline 0016e834 @gow2-inline 002641f8
void rng_static_init() { rng_seed_from_frame(&g_rng); }

}  // namespace gowc::engine
