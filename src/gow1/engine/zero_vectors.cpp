// SuperMedo God of War Collection PC - decompiled GOW1 (P30): a unit whose globals are six 16-byte
// vectors set to zero at start-up. Each three are copied from a function-local static "zero" constant
// (guard byte + value), both made by the same inline zero-vector function.
#include <cstring>

#include "gowc/types.h"

namespace gowc::engine {

struct Vec4 { be<f32> v[4]; };
GOWC_SIZE(Vec4, 16);
struct alignas(8) GuardedVec4 {
    u8 guard;
    u8 _pad[7];
    Vec4 value;
};
struct ZeroVectors {
    GuardedVec4 zero_a;   // 0x8102b0
    GuardedVec4 zero_b;   // 0x8102c8
    Vec4 b[3];            // 0x8102e0, 0x8102f0, 0x810300 (from zero_b)
    Vec4 a[3];            // 0x810310, 0x810320, 0x810330 (from zero_a)
};
GOWC_SIZE(ZeroVectors, 0x90);

}  // namespace gowc::engine

extern "C" unsigned char g_008102b0[0x90];   // ZeroVectors (s74: sized, so the stub covers 0x8102e0..0x810340 and its neighbours alias it)

namespace gowc::engine {

// @gow1 00272550 @gow2 001937a0  (vxor: the zero vector)
static Vec4 zero_vec4() {
    Vec4 z;
    std::memset(&z, 0, sizeof z);
    return z;
}

// @gow1 002718a8 @gow2 00327590
static void zero_vectors_init_and_destruction(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff)
        return;
    ZeroVectors& g = *reinterpret_cast<ZeroVectors*>(g_008102b0);
    if (!g.zero_b.guard) {
        g.zero_b.value = zero_vec4();
        g.zero_b.guard = u8(initialize);
    }
    g.b[2] = g.zero_b.value;
    g.b[0] = g.zero_b.value;
    g.b[1] = g.zero_b.value;
    if (!g.zero_a.guard) {
        g.zero_a.value = zero_vec4();
        g.zero_a.guard = u8(initialize);
    }
    g.a[2] = g.zero_a.value;
    g.a[0] = g.zero_a.value;
    g.a[1] = g.zero_a.value;
}
// @gow1 002719d0 @gow2 003276b8
void zero_vectors_static_init() { zero_vectors_init_and_destruction(1, 0xffff); }

}  // namespace gowc::engine
