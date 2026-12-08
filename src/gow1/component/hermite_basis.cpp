// SuperMedo God of War Collection PC - decompiled GOW1: Hermite / Catmull-Rom basis evaluators.
#include "gowc/types.h"

namespace gowc::component {

// Scalar Hermite blend: (p0, m0, p1, m1, t) - matches PS3 arg order.
// @gow1 002eeba8 @gow2 002025c8
f32 hermite_eval(f32 p0, f32 m0, f32 p1, f32 m1, f32 t) {
    f32 t2 = t * t;
    f32 t3 = t * t2;
    f32 h00 = (t2 * -3.0f + (t3 + t3)) + 1.0f;   // 2t^3 - 3t^2 + 1
    f32 h10 = t + (t2 * -2.0f + t3);              // t^3 - 2t^2 + t
    f32 h01 = t3 * -2.0f + t2 * 3.0f;             // -2t^3 + 3t^2
    f32 h11 = t3 - t2;                            // t^3 - t^2
    return m1 * h11 + (p1 * h01 + (m0 * h10 + p0 * h00));
}

// Vec3 Hermite (out = h00*p0 + h10*m0 + h01*p1 + h11*m1). Args: t, out, p0, m0, p1, m1.
// @gow1 002eebec @gow2 0020260c
f32* hermite_eval3(f32 t, f32* out, f32* p0, f32* m0, f32* p1, f32* m1) {
    f32 t2 = t * t;
    f32 t3 = t * t2;
    f32 h01 = f32(t3 * -2.0 + f64(t2 * 3.0f));
    f32 h11 = f32(t3 - t2);
    f32 h10 = f32(t + f64(t2 * -2.0f + t3));
    f32 h00 = f32(t2 * -3.0 + f64(t3 + t3)) + 1.0f;
    out[0] = h11 * m1[0] + h01 * p1[0] + h00 * p0[0] + h10 * m0[0];
    out[2] = h11 * m1[2] + h01 * p1[2] + h00 * p0[2] + h10 * m0[2];
    out[1] = h11 * m1[1] + h01 * p1[1] + h00 * p0[1] + h10 * m0[1];
    return out;
}

// Vec3 Hermite first derivative.
// @gow1 002eecd4 @gow2 002026f4
f32* hermite_deriv3(f32 t, f32* out, f32* p0, f32* m0, f32* p1, f32* m1) {
    f32 t2 = t * t;
    f32 d_h01 = t2 * 6.0f + f32(t * -6.0);          // 6t^2 - 6t
    f32 d_h11 = t2 * -6.0f + f32(t * 6.0);          // -6t^2 + 6t
    f32 d_h10 = f32(t * -2.0 + f64(t2 * 3.0));      // 3t^2 - 2t
    f32 d_h00 = f32(t * -4.0 + f64(t2 * 3.0)) + 1.0f;  // 3t^2 - 4t + 1
    out[2] = d_h10 * m1[2] + d_h11 * p1[2] + d_h01 * p0[2] + d_h00 * m0[2];
    out[0] = d_h10 * m1[0] + d_h11 * p1[0] + d_h01 * p0[0] + d_h00 * m0[0];
    out[1] = d_h10 * m1[1] + d_h11 * p1[1] + d_h01 * p0[1] + d_h00 * m0[1];
    return out;
}

// Vec3 Hermite second derivative.
// @gow1 002eedb0 @gow2 002027d0
f32* hermite_deriv2_3(f32 t, f32* out, f32* p0, f32* m0, f32* p1, f32* m1) {
    f32 d2_h01 = f32(t * 12.0 - 6.0);       // 12t - 6
    f32 d2_h11 = f32(t * -12.0 + 6.0);      // -12t + 6
    f32 d2_h10 = f32(t * 6.0) - 4.0f;       // 6t - 4   (DAT_40800000)
    f32 d2_h00 = f32(t * 6.0) - 2.0f;       // 6t - 2   (DAT_40000000)
    out[2] = d2_h00 * m1[2] + d2_h11 * p1[2] + d2_h01 * p0[2] + d2_h10 * m0[2];
    out[0] = d2_h00 * m1[0] + d2_h11 * p1[0] + d2_h01 * p0[0] + d2_h10 * m0[0];
    out[1] = d2_h00 * m1[1] + d2_h11 * p1[1] + d2_h01 * p0[1] + d2_h10 * m0[1];
    return out;
}

// Scalar Catmull-Rom (centripetal-free) blend of four samples.
// @gow1 002eee60 @gow2 00202880
f32 catmull_eval(f32 p0, f32 p1, f32 p2, f32 p3, f32 t) {
    f32 t2 = t * t;
    f32 t3 = t * t2;
    f32 a = f32(t3 * 0.5 + f64(t2 * -0.5));                         // 0.5 t^3 - 0.5 t^2
    f32 b = f32(t * 0.5 + f64(t3 * -1.5 + f64(t2 + t2)));           // -1.5 t^3 + 2 t^2 + 0.5 t
    f32 c = f32(t * -0.5 + f64(t3 * -0.5 + t2));                    // -0.5 t^3 + t^2 - 0.5 t
    f32 d_inner = f32(t3 * 1.5 + f64(t2 * -2.5));                   // 1.5 t^3 - 2.5 t^2
    return a * p3 + (b * p2 + (c * p0 + (d_inner * p1 + p1)));
}

// Outgoing Catmull tangent from (prev, cur, next): -(next*-0.5 + prev*-2.5 + 2*cur)
// @gow1 002eeeb4 @gow2 002028d4
f32* catmull_tangent_out(f32* out, f32* prev, f32* cur, f32* next) {
    out[0] = -(next[0] * -0.5f + prev[0] * -2.5f + cur[0] + cur[0]);
    out[1] = -(next[1] * -0.5f + prev[1] * -2.5f + cur[1] + cur[1]);
    out[2] = -(next[2] * -0.5f + prev[2] * -2.5f + cur[2] + cur[2]);
    return out;
}

// Incoming Catmull tangent (prev/next weights swapped vs out).
// @gow1 002eef1c @gow2 0020293c
f32* catmull_tangent_in(f32* out, f32* prev, f32* cur, f32* next) {
    out[0] = -(next[0] * -2.5f + prev[0] * -0.5f + cur[0] + cur[0]);
    out[1] = -(next[1] * -2.5f + prev[1] * -0.5f + cur[1] + cur[1]);
    out[2] = -(next[2] * -2.5f + prev[2] * -0.5f + cur[2] + cur[2]);
    return out;
}

// Catmull-Rom first derivative (vec3).
// @gow1 002f01ec @gow2 00203c0c
f32* catmull_deriv3(f32 t, f32* out, f32* p0, f32* p1, f32* p2, f32* p3) {
    f32 t2x = f32(t + t);
    f32 t3 = f32(t * f64(t * 3.0f));   // 3 t^2
    f32 w1 = t3 * 1.5f + t2x * -2.5f;  // DAT_3fc00000 / DAT_c0200000
    f32 w3 = t3 * 0.5f + t2x * -0.5f;
    f32 w0 = (t3 * -0.5f + t2x) - 0.5f;
    f32 w2 = t3 * -1.5f + t2x + t2x + 0.5f;
    out[2] = w3 * p3[2] + w2 * p2[2] + w0 * p0[2] + w1 * p1[2];
    out[0] = w3 * p3[0] + w2 * p2[0] + w0 * p0[0] + w1 * p1[0];
    out[1] = w3 * p3[1] + w2 * p2[1] + w0 * p0[1] + w1 * p1[1];
    return out;
}

// Vec3 Catmull-Rom (four control points).
// @gow1 002f02cc @gow2 00203cec
f32* catmull_eval3(f32 t, f32* out, f32* p0, f32* p1, f32* p2, f32* p3) {
    f32 t2 = t * t;
    f32 t3 = t * t2;
    f32 a = f32(t3 * 0.5 + f64(t2 * -0.5));
    f32 c = f32(t * -0.5 + f64(t3 * -0.5 + t2));
    f32 d = f32(t3 * 1.5 + f64(t2 * -2.5)) + 1.0f;
    f32 b = f32(t * 0.5 + f64(t3 * -1.5 + f64(t2 + t2)));
    out[0] = a * p3[0] + b * p2[0] + c * p0[0] + d * p1[0];
    out[1] = a * p3[1] + b * p2[1] + c * p0[1] + d * p1[1];
    out[2] = a * p3[2] + b * p2[2] + c * p0[2] + d * p1[2];
    return out;
}

// Catmull-Rom second derivative (vec3).
// @gow1 002f013c @gow2 00203b5c
f32* catmull_deriv2_3(f32 t, f32* out, f32* p0, f32* p1, f32* p2, f32* p3) {
    f32 s = t * 6.0f;
    f32 w1 = s * 1.5f - 5.0f;     // DAT_3fc00000=1.5, DAT_40a00000=5
    f32 w0 = s * -0.5f + 2.0f;    // DAT_bf000000=-0.5, DAT_40000000=2
    f32 w2 = s * -1.5f + 4.0f;    // DAT_bfc00000=-1.5, DAT_40800000=4
    f32 w3 = s * 0.5f - 1.0f;     // DAT_3f000000=0.5
    out[2] = w3 * p3[2] + w2 * p2[2] + w0 * p0[2] + w1 * p1[2];
    out[0] = w3 * p3[0] + w2 * p2[0] + w0 * p0[0] + w1 * p1[0];
    out[1] = w3 * p3[1] + w2 * p2[1] + w0 * p0[1] + w1 * p1[1];
    return out;
}

// Vec4 Catmull-Rom (four control points).
// @gow1 002eef84 @gow2 002029a4
f32* catmull_eval4(f32 t, f32* out, f32* p0, f32* p1, f32* p2, f32* p3) {
    f32 t2 = t * t;
    f32 t3 = t * t2;
    f32 a = f32(t3 * 0.5 + f64(t2 * -0.5));                                    // p3 weight
    f32 c = f32(t * -0.5 + f64(t3 * -0.5 + t2));                               // p0 weight
    f32 d = f32(t3 * 1.5 + f64(t2 * -2.5)) + 1.0f;                             // p1 weight
    f32 b = f32(t * 0.5 + f64(t3 * -1.5 + f64(t2 + t2)));                      // p2 weight
    out[0] = a * p3[0] + b * p2[0] + c * p0[0] + d * p1[0];
    out[1] = a * p3[1] + b * p2[1] + c * p0[1] + d * p1[1];
    out[2] = a * p3[2] + b * p2[2] + c * p0[2] + d * p1[2];
    out[3] = a * p3[3] + b * p2[3] + c * p0[3] + d * p1[3];
    return out;
}

}  // namespace gowc::component
