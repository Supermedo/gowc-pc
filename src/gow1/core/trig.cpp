// SuperMedo God of War Collection PC - decompiled GOW1: the libm single-precision sine/cosine core. The PS3
// routine reduces the angle to a quadrant (q + which) and evaluates a minimax polynomial in float; the
// host's float sin/cos give the same values to the last bit or two.
#include "gow1/core/trig.h"

#include <bit>
#include <cmath>
#include <cstring>

namespace gowc::math {

// @gow1 00233bb8 @gow2 002ee160
f32 sin_cos(f32 angle, u32 which) { return which & 1 ? std::cos(angle) : std::sin(angle); }

// @gow1 001cb30c @gow2 002b71ac
f32 sign_unit(f32 x) {
    u32 bits;
    std::memcpy(&bits, &x, 4);
    if ((bits << 1) == 0) return 0.0f;
    bits = (bits & 0x80000000u) | 0x3f800000u;
    f32 r;
    std::memcpy(&r, &bits, 4);
    return r;
}

namespace {
// the arctangent polynomial's coefficients (TOC 0x500b3c..0x500b4c), evaluated with fused multiply-adds
constexpr f32 kAtan0 = 0.02083509974181652f, kAtan1 = 0.08513300120830536f, kAtan2 = 0.18014100193977356f,
              kAtan3 = 0.3302994966506958f, kAtan4 = 0.9998660087585449f;
constexpr f32 kHalfPi = 1.57079637f;   // 0x3fc90fdb
constexpr f32 kPi = 3.14159274f;       // 0x40490fdb
}  // namespace

// @gow1 001cb344 @gow2 002b71e4
f32 atan_poly(f32 x) {
    const f32 a = std::fabs(x);
    f32 r;
    if (a > 1.0f) {
        const f32 inv = 1.0f / a;
        const f32 s = inv * inv;
        f32 p = std::fmaf(s, kAtan0, -kAtan1);
        p = std::fmaf(p, s, kAtan2);
        p = std::fmaf(p, s, -kAtan3);
        p = std::fmaf(p, s, kAtan4);
        r = kHalfPi - inv * p;
    } else {
        const f32 s = a * a;
        f32 p = std::fmaf(s, kAtan0, -kAtan1);
        p = std::fmaf(s, p, kAtan2);
        p = std::fmaf(s, p, -kAtan3);
        p = std::fmaf(s, p, kAtan4);
        r = a * p;
    }
    return x >= 0.0f ? r : -r;
}

// @gow1 001cb3e0 @gow2 002b7280
f32 atan2_xy(f32 x, f32 y) {
    if (y == 0.0f) return sign_unit(x) * kHalfPi;
    f32 base = 0.0f;
    if (y <= 0.0f) {
        if (x == 0.0f) return kPi;
        base = sign_unit(x) * kPi;
    }
    return base + atan_poly(x / y);
}

// @gow1 001cb56c @gow2 002b740c  the game's float arcsine: pi/2 - sqrt(1 - |x|) * a cubic (0 outside [-1, 1])
f32 asin_poly(f32 x) {
    const f32 a = std::fabs(x);
    if (a > 1.0f) return 0.0f;
    const f32 root = std::sqrt(1.0f - a);
    f32 p = std::fmaf(a, std::bit_cast<f32>(0xbc996e30u), std::bit_cast<f32>(0x3d981627u));   // TOC 0x500b5c, 0x500b60
    p = std::fmaf(a, p, -std::bit_cast<f32>(0x3e593484u));   // 0x500b64 (fmsubs)
    p = std::fmaf(a, p, std::bit_cast<f32>(0x3fc90da4u));    // 0x500b68
    const f32 r = kHalfPi - root * p;
    return x < 0.0f ? -r : r;
}

// @gow1 001cb49c @gow2 002b733c
f32 acos_poly(f32 x) {
    const f32 a = std::fabs(x);
    if (a > 1.0f) return 0.0f;
    f32 p = std::fmaf(a, std::bit_cast<f32>(0xbc996e30u), std::bit_cast<f32>(0x3d981627u));   // TOC 0x500b5c, 0x500b60
    p = std::fmaf(a, p, -std::bit_cast<f32>(0x3e593484u));   // 0x500b64 (fmsubs)
    p = std::fmaf(a, p, std::bit_cast<f32>(0x3fc90da4u));    // 0x500b68
    const f32 r = std::sqrt(1.0f - a) * p;
    return x >= 0.0f ? r : std::bit_cast<f32>(0x40490fdbu) - r;   // 0x500b58 pi
}

}  // namespace gowc::math
