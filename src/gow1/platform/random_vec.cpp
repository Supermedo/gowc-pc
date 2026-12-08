// SuperMedo God of War Collection PC - decompiled GOW1 (P23): a random 4-vector made at start-up
// (0x6d0a2c): four rand() values in (0, 1], each stirred once more by a multiplicative step mod 65537.
#include "gowc/types.h"
#include "sdk/libc.h"

extern "C" gowc::u8 g_006d0a2c[];

namespace gowc::media {

// @gow1 001cbae4 @gow2 002b7994  (rand() % 65537 + 1) / 65537
static f32 random_unit() {
    s32 r = sdk::rand();
    return f32(r % 65537 + 1) / 65537.0f;
}

// @gow1 001cbcc0 @gow2 002b7b70  @gow1 001cbb58 @gow2 002b7a08 (a byte-identical copy)
void random_vec4(be<f32>* out) {
    f32 v[4];
    v[0] = random_unit();
    v[1] = random_unit();
    v[2] = random_unit();
    v[3] = random_unit();
    for (f32& x : v) {
        s32 n = s32(x * 65536.0f + 0.5f) * 75;   // fmadds then fctiwz
        n %= 65537;
        x = f32(n) * (1.0f / 65536.0f);
    }
    out[3] = v[3];
    out[0] = v[0];
    out[1] = v[1];
    out[2] = v[2];
}

// a 4-vector copy
// @gow1 001cbc78 @gow2 002b7b28 @gow1 001cbc9c @gow2 002b7b4c
void vec4_copy(be<f32>* out, const be<f32>* in) {
    const f32 x = in[0], w = in[3], z = in[2], y = in[1];
    out[1] = y;
    out[3] = w;
    out[0] = x;
    out[2] = z;
}

// @gow1 001cbde0 @gow2 002b7c90
static void random_vec_init_and_destruction(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff) random_vec4(reinterpret_cast<be<f32>*>(g_006d0a2c));
}
// @gow1 001cbe00 @gow2 002b7cb0
void random_vec_static_init() { random_vec_init_and_destruction(1, 0xffff); }

}  // namespace gowc::media
