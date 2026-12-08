// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the emitter shapes whose matrix and
// emit code is the same in both games (moved from src/gow1/particle/emitter.cpp). GOW2's
// copies differ only in the layouts: the Emitter is 8 bytes shorter from +0x78 (gow1/particle/emitter.h), the
// particle scratch has two more vectors at +0xc0 (gow1/particle/emitter_motion.h), the sibling's shape pointer is
// at +0x80 (GOW1 +0x88), and GOW2's TOC holds pi/2 and 2 pi rounded (GOW1: 1.5707960 / 6.2831841).
#include <bit>
#include <cmath>

#include "gow1/core/trig.h"
#include "gow1/particle/emitter.h"
#include "gow1/particle/particle_writer.h"
#include "gow1/render/view.h"
#include "sdk/libc.h"

#if GOWC_GAME == 2
namespace gowc::engine {
bool part_update_world2(C13Part* p, u64 stamp);   // 0x28d048 (src/gow2/engine/c13_frame2.cpp)
}
#endif

namespace gowc::particle {

using engine::C13Part;
using engine::Mat4;
using engine::Vec4;

namespace {
// the sibling's shape (mesh surface / curve) pointer
constexpr u32 kSiblingShape = GOWC_PICK(0x88, 0x80);
// the cone angles' constants (TOC): GOW1 0x3fc90fd8 / 0x40c90fd8, GOW2 the float-rounded pi/2 and 2 pi
const f32 kHalfPi = GOWC_PICK(1.5707960f, 1.5707963705062866f);
const f32 kTwoPi = GOWC_PICK(6.2831841f, 6.2831854820251465f);
}  // namespace

namespace {
// the particle system's world matrix brought up to date (GOW2: its own part_update_world2 0x28d048)
void update_world(C13Part* sys) {
#if GOWC_GAME == 2
    engine::part_update_world2(sys, engine::g_xform_stamp);
#else
    part_update_world(sys, engine::g_xform_stamp);
#endif
}

// the particle system's inverse world matrix (made again when its world moved since)
const Mat4* system_inverse(C13Part* sys) {
    u64 stamp = sys->stamp;
    if (stamp != u64(engine::g_xform_stamp)) {
        update_world(sys);
        stamp = sys->stamp;
    }
    if (u64(sys->_140) < stamp) {
        sys->_140 = stamp;
        Mat4 inv;
        render::mat4_inverse_affine(&inv, &sys->world);
        sys->mtx = inv;
    }
    return &sys->mtx;
}

// scratch.cur = node's world matrix in the emitter's particle system's space
void system_matrix_of(Emitter* o, engine::Node* node) {
    ParticleScratch& s = g_particle_scratch;
    engine::node_get_world(node, &s.cur);
    C13Part* sys = o->system.get();
    u64 stamp = sys->stamp;
    if (stamp != u64(engine::g_xform_stamp)) {
        update_world(sys);
        stamp = sys->stamp;
    }
    if (u64(sys->_140) < stamp) {
        sys->_140 = stamp;
        Mat4 inv;
        render::mat4_inverse_affine(&inv, &sys->world);
        sys->mtx = inv;
    }
    Mat4 t;
    render::mat4_mul(&t, &s.cur, &sys->mtx);
    s.cur = t;
}
}  // namespace

// @gow1 001ee05c @gow2 002cf138  scratch.cur = the emitter's world matrix in the particle system's space
void emitter_system_matrix(Emitter* o) { system_matrix_of(o, &o->node); }

// @gow1 001e9328 @gow2 002e8008  scratch.cur = the mesh's (the sibling's) world matrix in the particle system's space
void emitter_mesh_matrix(Emitter* o) { system_matrix_of(o, reinterpret_cast<engine::Node*>(o->sibling.get() + 8)); }

// The cone's frame: row 0 = dir x (1, 0, 0) (dir x (0, 1, 0) when that is too short), row 1 = dir,
// row 2 = dir x row 0, all normalised; then scratch.cur = that * the emitter's matrix.
// @gow1 001e9548 @gow2 002e8444
void emitter_cone_matrix(Emitter* o) {
    const EmitterParams* p = o->params.get();
    const f32 zero = 0.0f;
    const f32 x = p->dir[0], y = p->dir[1], z = p->dir[2];
    const f32 x0 = x * zero, z0 = z * zero, y0 = y * zero;
    f32 ux = y0 - z0, uy = z - x0, uz = x0 - y;
    f32 l2 = std::fmaf(uz, uz, std::fmaf(ux, ux, uy * uy));
    if (!(std::sqrt(l2) >= 0.01f)) {
        ux = y0 - z;
        uy = z0 - x0;
        uz = x - y0;
        l2 = std::fmaf(uz, uz, std::fmaf(uy, uy, ux * ux));
    }
    const f32 yu = y * uz, zu = z * ux, xu = x * uy;
    const f32 len = std::sqrt(l2);
    const f32 vx = std::fmaf(z, uy, -yu);
    const f32 vy = std::fmaf(x, uz, -zu);
    const f32 vz = std::fmaf(y, ux, -xu);
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        uz = uz * k;
        ux = ux * k;
        uy = uy * k;
    }
    f32 dx = x, dy = y, dz = z;
    if (const f32 l = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); l != 0.0f) {
        const f32 k = 1.0f / l;
        dz = z * k;
        dx = x * k;
        dy = y * k;
    }
    f32 wx = vx, wy = vy, wz = vz;
    if (const f32 l = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy))); l != 0.0f) {
        const f32 k = 1.0f / l;
        wz = vz * k;
        wx = vx * k;
        wy = vy * k;
    }
    Mat4 b;
    const f32 rows[16] = {ux, uy, uz, 0.0f, dx, dy, dz, 0.0f, wx, wy, wz, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    for (int i = 0; i < 16; ++i) b.m[i] = rows[i];
    emitter_system_matrix(o);
    ParticleScratch& s = g_particle_scratch;
    Mat4 t;
    render::mat4_mul(&t, &b, &s.cur);
    s.cur = t;
}

// One particle out of the cone: a random direction within `cone` of the axis (row 1 of scratch.cur), a
// random start distance along it and a random speed; the emitter's offsets added.
// @gow1 001eadf0 @gow2 002ea744
void emitter_cone_emit(Emitter* o, be<f32>* pos, be<f32>* vel) {
    const f32 k = 1.0f / 1073741824.0f;   // 2^-30
    const f32 tilt = ((f32(sdk::rand()) * k) * f32(o->params->cone)) * kHalfPi;
    const f32 turn = (f32(sdk::rand()) * k) * kTwoPi;
    const EmitterParams* p = o->params.get();
    const f32 rmin = p->radius_min;
    const f32 radius = std::fmaf(f32(sdk::rand()) * k, (f32(p->radius_max) - rmin) * 16.0f, rmin * 16.0f);
    p = o->params.get();
    const f32 spread = p->speed_var;
    const f32 mean = std::fmaf(spread, -0.5f, f32(p->speed));
    const f32 speed = std::fmaf(f32(sdk::rand()) * k, spread * 16.0f, mean * 16.0f);
    const f32 ct = math::sin_cos(tilt, 1);
    const f32 st = math::sin_cos(tilt, 0);
    const f32 cr = math::sin_cos(turn, 1);
    const f32 sr = math::sin_cos(turn, 0);

    const f32 a1 = radius * ct;   // along row 1
    const f32 sxy = st * sr, sxz = st * cr;
    const f32 a0 = radius * sxy;  // along row 0
    const f32 a2 = radius * sxz;  // along row 2
    const f32 v1 = speed * ct;
    const f32 v0 = speed * sxy;
    const f32 v2 = speed * sxz;
    const f32 v3 = speed * 0.0f;  // (times row 3: a direction)
    const be<f32>* m = g_particle_scratch.cur.m;
    f32 out[4];
    for (int j = 0; j < 4; ++j) {
        const f32 r = std::fmaf(a2, f32(m[8 + j]), std::fmaf(a0, f32(m[j]), a1 * f32(m[4 + j])));
        out[j] = (r + f32(m[12 + j])) + f32((&o->offset.x)[j]);
    }
    pos[1] = out[1];
    pos[2] = out[2];
    pos[0] = out[0];
    pos[3] = out[3];
    for (int j = 0; j < 4; ++j) {
        const f32 r = std::fmaf(v3, f32(m[12 + j]),
                                std::fmaf(v2, f32(m[8 + j]), std::fmaf(v0, f32(m[j]), v1 * f32(m[4 + j]))));
        out[j] = r + f32((&o->vel_offset.x)[j]);
    }
    vel[0] = out[0];
    vel[1] = out[1];
    vel[2] = out[2];
    vel[3] = out[3];
}

// One particle out of a sphere: a random start distance and speed (as the cone's) along a random direction
// (three values in [-0.5, 0.5) normalised) from the emitting matrix's position; the emitter's offsets added.
// @gow1 001e9e50 @gow2 002e8228
void emitter_sphere_emit(Emitter* o, be<f32>* pos, be<f32>* vel) {
    const f32 k = 1.0f / 1073741824.0f;   // 2^-30
    const EmitterParams* p = o->params.get();
    const f32 rmin = p->radius_min;
    const f32 radius = std::fmaf(f32(sdk::rand()) * k, (f32(p->radius_max) - rmin) * 16.0f, rmin * 16.0f);
    p = o->params.get();
    const f32 spread = p->speed_var;
    const f32 mean = std::fmaf(spread, -0.5f, f32(p->speed));
    const f32 speed = std::fmaf(f32(sdk::rand()) * k, spread * 16.0f, mean * 16.0f);
    f32 x = std::fmaf(f32(sdk::rand()), k, -0.5f);
    f32 y = std::fmaf(f32(sdk::rand()), k, -0.5f);
    f32 z = std::fmaf(f32(sdk::rand()), k, -0.5f);
    const f32 zero = 0.0f;
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    if (len != zero) {
        const f32 inv = 1.0f / len;
        z = z * inv;
        x = x * inv;
        y = y * inv;
    }
    const be<f32>* m = g_particle_scratch.cur.m;
    pos[0] = std::fmaf(radius, x, f32(m[12])) + f32(o->offset.x);
    pos[1] = std::fmaf(radius, y, f32(m[13])) + f32(o->offset.y);
    pos[2] = std::fmaf(radius, z, f32(m[14])) + f32(o->offset.z);
    pos[3] = std::fmaf(radius, zero, f32(m[15])) + f32(o->offset.w);
    vel[0] = std::fmaf(speed, x, f32(o->vel_offset.x));
    vel[1] = std::fmaf(speed, y, f32(o->vel_offset.y));
    vel[2] = std::fmaf(speed, z, f32(o->vel_offset.z));
    vel[3] = std::fmaf(speed, zero, f32(o->vel_offset.w));
}

namespace {

// The surface a mesh emitter emits from (its sibling's +0x88, GOW2 +0x80): vertices (0x18 bytes: position, normal) and
// triangles ({a, b, c, the running area share up to 65535}).
struct EmitMesh {
    u8 _00[8];
    be<u32> verts;   // 0x08
    be<u32> tris;    // 0x0c
};
struct EmitMeshTri {
    be<s16> v[3];    // 0x00
    be<u16> share;   // 0x06 the running share of the area (the last 65535)
};

}  // namespace

// One particle off the mesh's surface: a triangle by area, a random point in it, the interpolated normal
// N; the direction is params+0x28 x N plus params+0x24 x a random unit vector perpendicular to N (with
// neither: no start offset and no speed), the point pushed out along it by a random radius and the speed a
// random one (the direction not normalised for the speed); the point and velocity in the system's space,
// the emitter's offsets added; orient gets N in that space (xyz normalised, w as transformed).
// @gow1 001eb13c @gow2 002eb5b8
void emitter_mesh_emit(Emitter* o, be<f32>* pos, be<f32>* vel, be<f32>* orient) {
    const f32 k = 1.0f / 1073741824.0f;   // 2^-30
    const u32 mesh_at = u32(*reinterpret_cast<const be<u32>*>(o->sibling.get() + kSiblingShape));
    const auto* mesh = ptr<const EmitMesh>(mesh_at);
    const s32 pick = s32((f32(sdk::rand()) * k) * 65535.0f);
    const EmitMeshTri* t = ptr<const EmitMeshTri>(u32(mesh->tris));
    while (s32(u16(t->share)) < pick) ++t;
    const auto vert = [&](int i) { return ptr<const be<f32>>(u32(mesh->verts) + u32(s32(s16(t->v[i]))) * 0x18); };
    const be<f32>* A = vert(0);
    const be<f32>* B = vert(1);
    const be<f32>* C = vert(2);
    f32 u = f32(sdk::rand()) * k;
    f32 v = f32(sdk::rand()) * k;
    f32 sum = u + v;
    if (sum > 1.0f) {
        u = 1.0f - u;
        v = 1.0f - v;
        sum = u + v;
    }
    const f32 w = 1.0f - sum;
    // the point and the normal (its w 0)
    f32 px = std::fmaf(f32(C[0]), w, std::fmaf(u, f32(A[0]), v * f32(B[0])));
    f32 py = std::fmaf(f32(C[1]), w, std::fmaf(u, f32(A[1]), v * f32(B[1])));
    f32 pz = std::fmaf(f32(C[2]), w, std::fmaf(u, f32(A[2]), v * f32(B[2])));
    const f32 nw = std::fmaf(w, 0.0f, std::fmaf(u, 0.0f, v * 0.0f));
    const f32 n0 = std::fmaf(w, f32(C[3]), std::fmaf(u, f32(A[3]), v * f32(B[3])));
    const f32 n1 = std::fmaf(w, f32(C[4]), std::fmaf(u, f32(A[4]), v * f32(B[4])));
    const f32 n2 = std::fmaf(w, f32(C[5]), std::fmaf(u, f32(A[5]), v * f32(B[5])));
    f32 nx = n0, ny = n1, nz = n2;
    if (const f32 l = std::sqrt(std::fmaf(n2, n2, std::fmaf(n0, n0, n1 * n1))); l != 0.0f) {
        const f32 r = 1.0f / l;
        nz = n2 * r;
        nx = n0 * r;
        ny = n1 * r;
    }
    const EmitterParams* p = o->params.get();
    const f32 along = *reinterpret_cast<const be<f32>*>(reinterpret_cast<const u8*>(p) + 0x28);
    const f32 side = *reinterpret_cast<const be<f32>*>(reinterpret_cast<const u8*>(p) + 0x24);
    f32 pw = 1.0f;
    f32 vx = 0.0f, vy = 0.0f, vz = 0.0f, vw = 0.0f;
    if (side != 0.0f || along != 0.0f) {
        f32 dx = 0.0f, dy = 0.0f, dz = 0.0f, dw = 0.0f;
        if (along != 0.0f) {
            dw = std::fmaf(along, nw, 0.0f);
            dx = std::fmaf(along, nx, 0.0f);
            dy = std::fmaf(along, ny, 0.0f);
            dz = std::fmaf(along, nz, 0.0f);
        }
        if (side != 0.0f) {
            const f32 a = std::fmaf(f32(sdk::rand()), k, -0.5f);
            const f32 b = std::fmaf(f32(sdk::rand()), k, -0.5f);
            const f32 c = std::fmaf(f32(sdk::rand()), k, -0.5f);
            f32 cz = std::fmaf(nx, b, -(ny * a));   // N x (a, b, c)
            f32 cx = std::fmaf(ny, c, -(nz * b));
            f32 cy = std::fmaf(nz, a, -(nx * c));
            if (const f32 l = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy))); l != 0.0f) {
                const f32 r = 1.0f / l;
                cz = cz * r;
                cx = cx * r;
                cy = cy * r;
            }
            dw = std::fmaf(side, 0.0f, dw);
            dx = std::fmaf(side, cx, dx);
            dy = std::fmaf(side, cy, dy);
            dz = std::fmaf(side, cz, dz);
        }
        p = o->params.get();
        const f32 rmin = p->radius_min;
        const f32 radius = std::fmaf(f32(sdk::rand()) * k, (f32(p->radius_max) - rmin) * 16.0f, rmin * 16.0f);
        f32 ux = dx, uy = dy, uz = dz;
        if (const f32 l = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))); l != 0.0f) {
            const f32 r = 1.0f / l;
            uz = dz * r;
            ux = dx * r;
            uy = dy * r;
        }
        px = std::fmaf(ux, radius, px);
        py = std::fmaf(uy, radius, py);
        pz = std::fmaf(uz, radius, pz);
        pw = std::fmaf(dw, radius, 1.0f);
        p = o->params.get();
        const f32 spread = p->speed_var;
        const f32 mean = std::fmaf(spread, -0.5f, f32(p->speed));
        const f32 speed = std::fmaf(f32(sdk::rand()) * k, spread * 16.0f, mean * 16.0f);
        vx = dx * speed;
        vw = dw * speed;
        vz = dz * speed;
        vy = dy * speed;
    }
    const be<f32>* m = g_particle_scratch.cur.m;
    // (y row 1 first, then x row 0, z row 2, w row 3: the PS3's order)
    const auto xf = [m](f32 x, f32 y, f32 z, f32 w4, int j) {
        return std::fmaf(w4, f32(m[12 + j]), std::fmaf(z, f32(m[8 + j]), std::fmaf(x, f32(m[j]), y * f32(m[4 + j]))));
    };
    pos[1] = xf(px, py, pz, pw, 1) + f32(o->offset.y);
    pos[2] = xf(px, py, pz, pw, 2) + f32(o->offset.z);
    pos[3] = xf(px, py, pz, pw, 3) + f32(o->offset.w);
    pos[0] = xf(px, py, pz, pw, 0) + f32(o->offset.x);
    vel[0] = f32(o->vel_offset.x) + xf(vx, vy, vz, vw, 0);
    vel[1] = xf(vx, vy, vz, vw, 1) + f32(o->vel_offset.y);
    vel[3] = xf(vx, vy, vz, vw, 3) + f32(o->vel_offset.w);
    vel[2] = xf(vx, vy, vz, vw, 2) + f32(o->vel_offset.z);
    const f32 ox = xf(nx, ny, nz, nw, 0), oy = xf(nx, ny, nz, nw, 1), oz = xf(nx, ny, nz, nw, 2);
    f32 rx = ox, ry = oy, rz = oz;
    if (const f32 l = std::sqrt(std::fmaf(oz, oz, std::fmaf(ox, ox, oy * oy))); l != 0.0f) {
        const f32 r = 1.0f / l;
        rz = oz * r;
        rx = ox * r;
        ry = oy * r;
    }
    orient[0] = rx;
    orient[1] = ry;
    orient[2] = rz;
    orient[3] = xf(nx, ny, nz, nw, 3);
}

// The curve emitters (factory 0x7408, 0x120 bytes): the Emitter, then the parameters' direction in world
// space (+0xcc, over Emitter::_cc; GOW2 +0xc4) and a copy of the particle system's inverse world matrix (+0xdc;
// GOW2 +0xd4). Particles start on the sibling's curve (sibling +0x88, GOW2 +0x80) at a random time.
struct EmitterCurve {
    be<u32> count;       // 0x00 segments
    be<u32> _04;
    bep<be<f32>> segs;   // 0x08 count x 16 floats (rows for t^3, t^2, t, 1)
    bep<be<f32>> knots;  // 0x0c each segment's end time
};

namespace {
be<f32>* curve_dir(Emitter* o) { return reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(o) + GOWC_PICK(0xcc, 0xc4)); }
Mat4* curve_inv(Emitter* o) { return reinterpret_cast<Mat4*>(reinterpret_cast<u8*>(o) + GOWC_PICK(0xdc, 0xd4)); }
// the segment of time t: the first whose end time is >= t (the last when none)
const be<f32>* curve_seg(const EmitterCurve* c, f32 t) {
    const s32 n1 = s32(u32(c->count)) - 1;
    s32 i = 0;
    if (n1 > 0) {
        const be<f32>* k = c->knots.get();
        while (i < n1 && !(f32(k[i]) >= t)) ++i;
    }
    return c->segs.get() + 16 * i;
}
// v through m (y row 1 first, then x row 0, z row 2, w row 3: the PS3's order)
f32 xf4(const Mat4& m, f32 x, f32 y, f32 z, f32 w, int j) {
    return std::fmaf(w, f32(m.m[12 + j]),
                     std::fmaf(z, f32(m.m[8 + j]), std::fmaf(x, f32(m.m[j]), y * f32(m.m[4 + j]))));
}
}  // namespace

// The curve emitters' matrix: dir = the parameters' direction through the emitter's world matrix (xyz
// normalised; 0 when shorter than 1e-6); scratch.cur = the sibling's world matrix; the particle system's
// inverse world matrix copied into the emitter.
// @gow1 001ec3a4 @gow2 002e8d28
void emitter_curve_matrix(Emitter* o) {
    const EmitterParams* p = o->params.get();
    const f32 x = p->dir[0], y = p->dir[1], z = p->dir[2];
    be<f32>* d = curve_dir(o);
    if (std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))) > 1e-6f) {
        Mat4 w;
        engine::node_get_world(&o->node, &w);
        f32 dx = xf4(w, x, y, z, 0.0f, 0), dy = xf4(w, x, y, z, 0.0f, 1), dz = xf4(w, x, y, z, 0.0f, 2);
        const f32 dw = xf4(w, x, y, z, 0.0f, 3);
        if (const f32 l = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))); l != 0.0f) {
            const f32 k = 1.0f / l;
            dz = dz * k;
            dx = dx * k;
            dy = dy * k;
        }
        d[0] = dx;
        d[1] = dy;
        d[2] = dz;
        d[3] = dw;
    } else {
        d[0] = d[3] = d[1] = d[2] = 0.0f;
    }
    engine::node_get_world(reinterpret_cast<engine::Node*>(o->sibling.get() + 8), &g_particle_scratch.cur);
    *curve_inv(o) = *system_inverse(o->system.get());
}

// One particle off the curve: a random time on the sibling's curve gives the point (through scratch.cur);
// the start direction is the curve's tangent there (weight params +0x24) mixed with a random perpendicular
// (weight params +0x28), plus the emitter's dir; start distance and speed as the cone's, the speed spread
// in a cone around the direction when the cone angle is set; both through the system's inverse matrix.
// @gow1 001eb87c @gow2 002eaa90
void emitter_curve_emit(Emitter* o, be<f32>* pos, be<f32>* vel) {
    const f32 k = 1.0f / 1073741824.0f;   // 2^-30
    const EmitterCurve* cv = *reinterpret_cast<const bep<const EmitterCurve>*>(o->sibling.get() + kSiblingShape);
    const Mat4& cur = g_particle_scratch.cur;
    const f32 t = ((f32(sdk::rand()) * k) * 0.99999f) * f32(cv->knots.get()[u32(cv->count) - 1]);
    const f32 t2 = t * t, t3 = t * t2;
    f32 c[4];
    {
        const be<f32>* s = curve_seg(cv, t);
        for (int j = 0; j < 4; ++j)
            c[j] = std::fmaf(t, f32(s[8 + j]), std::fmaf(t3, f32(s[j]), t2 * f32(s[4 + j]))) + f32(s[12 + j]);
        const f32 inv = 1.0f / c[3];
        for (f32& v : c) v = v * inv;
    }
    f32 P[4];
    for (int j = 0; j < 4; ++j) P[j] = xf4(cur, c[0], c[1], c[2], c[3], j);

    const EmitterParams* p = o->params.get();
    const f32 a = *reinterpret_cast<const be<f32>*>(p->_24 + 0x00);   // +0x24 tangent weight
    const f32 b = *reinterpret_cast<const be<f32>*>(p->_24 + 0x04);   // +0x28 random weight
    f32 mx = 0.0f, my = 0.0f, mz = 0.0f, mw = 0.0f;
    if (!(a <= 0.0f) || b > 0.0f) {
        const f32 t2x = t + t, t3x = t * (t * 3.0f);
        const be<f32>* s = curve_seg(cv, t);
        f32 dd[4];
        for (int j = 0; j < 4; ++j)
            dd[j] = std::fmaf(f32(s[12 + j]), 0.0f,
                              std::fmaf(t3x, f32(s[j]), t2x * f32(s[4 + j])) + f32(s[8 + j]));
        const f32 Dx = xf4(cur, dd[0], dd[1], dd[2], dd[3], 0), Dy = xf4(cur, dd[0], dd[1], dd[2], dd[3], 1);
        const f32 Dz = xf4(cur, dd[0], dd[1], dd[2], dd[3], 2), Dw = xf4(cur, dd[0], dd[1], dd[2], dd[3], 3);
        if (!(b > 0.0f)) {
            mx = Dx, my = Dy, mz = Dz, mw = Dw;
            if (const f32 l = std::sqrt(std::fmaf(Dz, Dz, std::fmaf(Dx, Dx, Dy * Dy))); l != 0.0f) {
                const f32 r = 1.0f / l;
                mz = Dz * r;
                my = Dy * r;
                mx = Dx * r;
            }
        } else {
            const f32 ra = std::fmaf(f32(sdk::rand()), k, -0.5f);
            const f32 rb = std::fmaf(f32(sdk::rand()), k, -0.5f);
            const f32 rc = std::fmaf(f32(sdk::rand()), k, -0.5f);
            // a random perpendicular: D x (ra, rb, rc)
            f32 cz = std::fmaf(Dx, rb, -(Dy * ra));
            f32 cx = std::fmaf(Dy, rc, -(Dz * rb));
            f32 cy = std::fmaf(Dz, ra, -(Dx * rc));
            if (const f32 l = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy))); l != 0.0f) {
                const f32 r = 1.0f / l;
                cz = cz * r;
                cx = cx * r;
                cy = cy * r;
            }
            f32 tx = Dx, ty = Dy, tz = Dz;
            if (const f32 l = std::sqrt(std::fmaf(Dz, Dz, std::fmaf(Dx, Dx, Dy * Dy))); l != 0.0f) {
                const f32 r = 1.0f / l;
                tz = Dz * r;
                tx = Dx * r;
                ty = Dy * r;
            }
            my = std::fmaf(b, cy, a * ty);
            mx = std::fmaf(b, cx, a * tx);
            mz = std::fmaf(b, cz, a * tz);
            if (const f32 l = std::sqrt(std::fmaf(mz, mz, std::fmaf(mx, mx, my * my))); l != 0.0f) {
                const f32 r = 1.0f / l;
                mz = mz * r;
                mx = mx * r;
                my = my * r;
            }
            mw = std::fmaf(b, 0.0f, a * Dw);
        }
    }
    const be<f32>* od = curve_dir(o);
    const f32 dy = my + f32(od[1]), dx = mx + f32(od[0]), dz = mz + f32(od[2]), dw = mw + f32(od[3]);
    const f32 l2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    const f32 len = std::sqrt(l2);
    if (len > 0.0f) {
        p = o->params.get();
        const f32 rmin = p->radius_min;
        const f32 r = std::fmaf(f32(sdk::rand()) * k, (f32(p->radius_max) - rmin) * 16.0f, rmin * 16.0f) / len;
        P[3] = std::fmaf(dw, r, P[3]);
        P[0] = std::fmaf(dx, r, P[0]);
        P[1] = std::fmaf(dy, r, P[1]);
        P[2] = std::fmaf(dz, r, P[2]);
    }
    const f32 cone = o->params->cone;
    const f32 rs = f32(sdk::rand());
    p = o->params.get();
    const f32 spread = p->speed_var;
    const f32 speed = std::fmaf(rs * k, spread * 16.0f, std::fmaf(spread, -0.5f, f32(p->speed)) * 16.0f);
    f32 vx, vy, vz, vw;
    if (!(cone > 0.0f)) {
        vw = dw * speed;
        vx = dx * speed;
        vy = dy * speed;
        vz = dz * speed;
    } else {
        // the cone emitter's frame around the direction (see emitter_cone_matrix)
        const f32 x0 = dx * 0.0f, y0 = dy * 0.0f, z0 = dz * 0.0f;
        f32 uy = dz - x0, uz = x0 - dy, ux = y0 - z0;
        f32 ul2 = std::fmaf(uz, uz, std::fmaf(ux, ux, uy * uy));
        if (!(std::sqrt(ul2) >= 0.01f)) {
            ux = y0 - dz;
            uy = z0 - x0;
            uz = dx - y0;
            ul2 = std::fmaf(uz, uz, std::fmaf(uy, uy, ux * ux));
        }
        const f32 wx0 = std::fmaf(dz, uy, -(dy * uz));
        const f32 wy0 = std::fmaf(dx, uz, -(dz * ux));
        const f32 wz0 = std::fmaf(dy, ux, -(dx * uy));
        if (const f32 l = std::sqrt(ul2); l != 0.0f) {
            const f32 r = 1.0f / l;
            uz = uz * r;
            ux = ux * r;
            uy = uy * r;
        }
        f32 nx = dx, ny = dy, nz = dz;
        if (const f32 l = std::sqrt(l2); l != 0.0f) {
            const f32 r = 1.0f / l;
            nz = dz * r;
            nx = dx * r;
            ny = dy * r;
        }
        f32 wx = wx0, wy = wy0, wz = wz0;
        if (const f32 l = std::sqrt(std::fmaf(wz0, wz0, std::fmaf(wx0, wx0, wy0 * wy0))); l != 0.0f) {
            const f32 r = 1.0f / l;
            wz = wz0 * r;
            wx = wx0 * r;
            wy = wy0 * r;
        }
        const f32 tilt = ((f32(sdk::rand()) * k) * f32(o->params->cone)) * kHalfPi;
        const f32 turn = (f32(sdk::rand()) * k) * kTwoPi;
        const f32 scos = speed * math::sin_cos(tilt, 1);
        const f32 st = math::sin_cos(tilt, 0);
        const f32 cr = math::sin_cos(turn, 1);
        const f32 sr = math::sin_cos(turn, 0);
        const f32 z4 = speed * 0.0f;
        const f32 a1 = speed * (st * sr);
        const f32 a2 = speed * (st * cr);
        const f32 zz = z4 * 0.0f;
        vw = z4 + std::fmaf(a2, 0.0f, std::fmaf(a1, 0.0f, dw * scos));
        vx = std::fmaf(wx, a2, std::fmaf(ux, a1, nx * scos)) + zz;
        vy = zz + std::fmaf(wy, a2, std::fmaf(uy, a1, ny * scos));
        vz = zz + std::fmaf(wz, a2, std::fmaf(uz, a1, nz * scos));
    }
    const Mat4& inv = *curve_inv(o);
    pos[1] = xf4(inv, P[0], P[1], P[2], P[3], 1) + f32(o->offset.y);
    pos[2] = xf4(inv, P[0], P[1], P[2], P[3], 2) + f32(o->offset.z);
    pos[3] = xf4(inv, P[0], P[1], P[2], P[3], 3) + f32(o->offset.w);
    pos[0] = xf4(inv, P[0], P[1], P[2], P[3], 0) + f32(o->offset.x);
    vel[0] = xf4(inv, vx, vy, vz, vw, 0) + f32(o->vel_offset.x);
    vel[1] = xf4(inv, vx, vy, vz, vw, 1) + f32(o->vel_offset.y);
    vel[2] = xf4(inv, vx, vy, vz, vw, 2) + f32(o->vel_offset.z);
    vel[3] = xf4(inv, vx, vy, vz, vw, 3) + f32(o->vel_offset.w);
}


// ---- the scaled shapes (from src/gow1/particle/emitter.cpp): GOW2 0x2e86c8 and its emits
// 0x2ea308 / 0x2e99d8 / 0x2e9568 / 0x2e9e44 / 0x2e9084. GOW2's changes: the matrix leaves the velocity offset itself
// in the velocity matrix's translation row (0x2e7c98, GOW1: added to it), and the emits add that row to the
// velocity (GOW1: times 0, kept as the PS3 does); the torus's pi is GOW2's rounded one.

#if GOWC_GAME == 2
void emitter_vel_offset_row2(Emitter* o);   // 0x2e7c98 (src/gow2/particle/emitter_list2.cpp)
#endif

namespace {
// the velocity's last term: GOW1 the matrix's row 3 times 0 (fmadds), GOW2 the row added
inline f32 kVelRow3(f32 a, f32 row) { return GOWC_PICK(std::fmaf(row, 0.0f, a), a + row); }
const f32 kTorusPi = GOWC_PICK(std::bit_cast<f32>(0x40490fd8u), std::bit_cast<f32>(0x40490fdbu));
}  // namespace

// @gow1 001e97cc @gow2 002e86c8  the scaled shapes' matrices (x16, the parameters' +0x2c..+0x34 a local offset first):
// scratch.cur = offset * scale * the emitter's world matrix in the system's space, plus the emitter's offset;
// scratch.vel = scale * the world matrix's rotation (rows normalised) in the system's space, plus the
// velocity offset (GOW2: the velocity offset as the translation row, 0x2e7c98)
void emitter_scaled_matrix(Emitter* o) {
    ParticleScratch& s = g_particle_scratch;
    Mat4 world;
    engine::node_get_world(&o->node, &world);
    Mat4 scale{};
    scale.m[0] = 16.0f;
    scale.m[5] = 16.0f;
    scale.m[10] = 16.0f;
    scale.m[15] = 1.0f;
    const EmitterParams* p = o->params.get();
    Mat4 shift{};
    shift.m[0] = 1.0f;
    shift.m[5] = 1.0f;
    shift.m[10] = 1.0f;
    shift.m[15] = 1.0f;
    const auto* pf = reinterpret_cast<const be<f32>*>(p);
    shift.m[12] = pf[0x2c / 4];
    shift.m[13] = pf[0x30 / 4];
    shift.m[14] = pf[0x34 / 4];
    Mat4 m1, m2, c;
    render::mat4_mul(&m1, &shift, &scale);
    render::mat4_mul(&m2, &m1, &world);
    render::mat4_mul(&c, &m2, system_inverse(o->system.get()));
    s.cur = c;
    s.cur.m[12] = f32(o->offset.x) + f32(c.m[12]);
    s.cur.m[13] = f32(o->offset.y) + f32(c.m[13]);
    s.cur.m[14] = f32(o->offset.z) + f32(c.m[14]);
    s.cur.m[15] = f32(o->offset.w) + f32(c.m[15]);
    for (int r = 0; r < 3; ++r) {
        const f32 x = world.m[r * 4], y = world.m[r * 4 + 1], z = world.m[r * 4 + 2];
        const f32 l = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        if (l != 0.0f) {
            const f32 k = 1.0f / l;
            world.m[r * 4] = x * k;
            world.m[r * 4 + 1] = y * k;
            world.m[r * 4 + 2] = z * k;
        }
    }
    Mat4 b, d;
    render::mat4_mul(&b, &scale, &world);
    render::mat4_mul(&d, &b, system_inverse(o->system.get()));
    s.vel = d;
#if GOWC_GAME == 2
    emitter_vel_offset_row2(o);   // GOW2: the row is the velocity offset itself (0x2e7c98)
#else
    s.vel.m[12] = f32(o->vel_offset.x) + f32(d.m[12]);
    s.vel.m[13] = f32(o->vel_offset.y) + f32(d.m[13]);
    s.vel.m[14] = f32(o->vel_offset.z) + f32(d.m[14]);
    s.vel.m[15] = f32(o->vel_offset.w) + f32(d.m[15]);
#endif
}

// One particle out of the box: a random point r in [-1, 1]^3 through scratch.cur (the scaled matrix); the
// velocity from the parameters (+0x40 along r normalised, +0x48 on y, +0x54 along the axis, +0x4c along
// r x up (with the PS3's zero products kept), +0x50 random parts) through scratch.vel.
// @gow1 001ea9ac @gow2 002ea308
void emitter_box_emit(Emitter* o, be<f32>* pos, be<f32>* vel) {
    const f32 k = 1.0f / 1073741824.0f;   // 2^-30
    const auto unit = [k] {
        const f32 r = f32(sdk::rand()) * k;
        return (r + r) - 1.0f;
    };
    const f32 rx = unit();
    const f32 ry = unit();
    const f32 rz = unit();
    f32 nx = rx, ny = ry, nz = rz;
    if (const f32 l = std::sqrt(std::fmaf(rz, rz, std::fmaf(rx, rx, ry * ry))); l != 0.0f) {
        const f32 r = 1.0f / l;
        nz = rz * r;
        nx = rx * r;
        ny = ry * r;
    }
    const auto* pf = reinterpret_cast<const be<f32>*>(o->params.get());
    f32 dx = pf[0], dy = pf[1], dz = pf[2];
    const f32 up = pf[0x48 / 4], along = pf[0x40 / 4];
    const f32 up0 = up * 0.0f;
    if (const f32 l = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))); l != 0.0f) {
        const f32 r = 1.0f / l;
        dz = dz * r;
        dx = dx * r;
        dy = dy * r;
    }
    const f32 axis = pf[0x54 / 4];
    const f32 ry0 = ry * 0.0f;
    f32 ux = std::fmaf(rx, 0.0f, -(rz * 0.0f));
    f32 uy = rz - ry0;
    f32 uz = ry0 - rx;
    if (const f32 l = std::sqrt(std::fmaf(uz, uz, std::fmaf(uy, uy, ux * ux))); l != 0.0f) {
        const f32 r = 1.0f / l;
        uz = uz * r;
        uy = uy * r;
        ux = ux * r;
    }
    const f32 side = pf[0x4c / 4];
    const f32 jx = (f32(sdk::rand()) * k) * f32(pf[0x50 / 4]);
    const f32 jy = (f32(sdk::rand()) * k) * f32(pf[0x50 / 4]);
    const s32 r6 = sdk::rand();
    const f32 vz0 = std::fmaf(side, uz, std::fmaf(axis, dz, std::fmaf(along, nz, up0)));
    const f32 vy = std::fmaf(side, ux, std::fmaf(axis, dy, std::fmaf(along, ny, up))) + jy;
    const f32 vx = std::fmaf(side, uy, std::fmaf(axis, dx, std::fmaf(along, nx, up0))) + jx;
    const f32 vz = std::fmaf(f32(r6) * k, f32(pf[0x50 / 4]), vz0);
    const be<f32>* c = g_particle_scratch.cur.m;
    for (int j = 0; j < 4; ++j)
        pos[j] = std::fmaf(rz, f32(c[8 + j]), std::fmaf(rx, f32(c[j]), ry * f32(c[4 + j]))) + f32(c[12 + j]);
    const be<f32>* v = g_particle_scratch.vel.m;
    for (int j = 0; j < 4; ++j) {
        const f32 a = std::fmaf(vz, f32(v[8 + j]), std::fmaf(vx, f32(v[j]), vy * f32(v[4 + j])));
        vel[j] = kVelRow3(a, f32(v[12 + j]));
    }
}

namespace {

// The shaped emitters' common end: a local point (x, y, z) and its outward direction n (unit), a side
// direction s (unit; its parts feed vx, vy, vz): the velocity is params+0x48 along t (y; the torus: its
// ring's tangent), `along` x n, +0x54 along
// the axis (+0x00, normalised), +0x4c x s and +0x50 random parts (three rand() calls: x, y, then z),
// then the point through scratch.cur and the velocity through scratch.vel (w x 0 kept).
void shape_emit_finish(Emitter* o, f32 x, f32 y, f32 z, f32 nx, f32 ny, f32 nz, f32 sx, f32 sy, f32 sz, f32 along,
                       be<f32>* pos, be<f32>* vel, f32 tx = 0.0f, f32 ty = 1.0f, f32 tz = 0.0f) {
    const f32 k = 1.0f / 1073741824.0f;   // 2^-30
    const auto* pf = reinterpret_cast<const be<f32>*>(o->params.get());
    f32 dx = pf[0], dy = pf[1], dz = pf[2];
    const f32 up = pf[0x48 / 4];
    const f32 upx = up * tx, upy = up * ty, upz = up * tz;   // (0, 1, 0): up x 0 kept, as the PS3 does
    if (const f32 l = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))); l != 0.0f) {
        const f32 r = 1.0f / l;
        dz = dz * r;
        dx = dx * r;
        dy = dy * r;
    }
    const f32 axis = pf[0x54 / 4], side = pf[0x4c / 4];
    const f32 jx = (f32(sdk::rand()) * k) * f32(pf[0x50 / 4]);
    const f32 jy = (f32(sdk::rand()) * k) * f32(pf[0x50 / 4]);
    const s32 r6 = sdk::rand();
    const f32 vy = std::fmaf(side, sy, std::fmaf(axis, dy, std::fmaf(along, ny, upy))) + jy;
    const f32 vx = std::fmaf(side, sx, std::fmaf(axis, dx, std::fmaf(along, nx, upx))) + jx;
    const f32 vz =
        std::fmaf(f32(r6) * k, f32(pf[0x50 / 4]), std::fmaf(side, sz, std::fmaf(axis, dz, std::fmaf(along, nz, upz))));
    const be<f32>* c = g_particle_scratch.cur.m;
    for (int j = 0; j < 4; ++j)
        pos[j] = std::fmaf(z, f32(c[8 + j]), std::fmaf(x, f32(c[j]), y * f32(c[4 + j]))) + f32(c[12 + j]);
    const be<f32>* v = g_particle_scratch.vel.m;
    for (int j = 0; j < 4; ++j) {
        const f32 a = std::fmaf(vz, f32(v[8 + j]), std::fmaf(vx, f32(v[j]), vy * f32(v[4 + j])));
        vel[j] = kVelRow3(a, f32(v[12 + j]));
    }
}

// x/|x| unless |x| is 0 (the length summed y first)
void unit3(f32& x, f32& y, f32& z) {
    if (const f32 l = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); l != 0.0f) {
        const f32 r = 1.0f / l;
        x *= r;
        y *= r;
        z *= r;
    }
}

}  // namespace

// One particle out of a cylinder: a random angle up to params+0x38 around y, a radius sqrt(rand) (even
// over the disc) and a height -1..1; outward is the point's direction off the axis, the side direction
// its turn about y (from the unnormalised parts, as the box's); speed along the outward direction +0x44.
// @gow1 001ea06c @gow2 002e99d8
void emitter_cylinder_emit(Emitter* o, be<f32>* pos, be<f32>* vel) {
    const f32 k = 1.0f / 1073741824.0f;   // 2^-30
    const f32 angle = (f32(sdk::rand()) * k) * f32(reinterpret_cast<const be<f32>*>(o->params.get())[0x38 / 4]);
    const f32 rr = f32(sdk::rand());
    const f32 c = math::sin_cos(angle, 1);
    const f32 radius = std::sqrt(rr * k);
    const f32 x = radius * c;
    const f32 s = math::sin_cos(angle, 0);
    const f32 h = f32(sdk::rand()) * k;
    const f32 z = radius * s;
    const f32 y = (h + h) - 1.0f;
    const f32 y0 = y * 0.0f;
    f32 nx = x, ny = y0, nz = z;
    unit3(nx, ny, nz);
    f32 sy = std::fmaf(x, 0.0f, -(z * 0.0f));
    f32 sx = z - y0;
    f32 sz = y0 - x;
    unit3(sx, sy, sz);
    const f32 along = reinterpret_cast<const be<f32>*>(o->params.get())[0x44 / 4];
    shape_emit_finish(o, x, y, z, nx, ny, nz, sx, sy, sz, along, pos, vel);
}

// One particle out of a solid cone along y: a random angle up to params+0x38, a height a = sqrt(rand) and
// a radius a x sqrt(rand) (even over the volume); outward is the point's direction off the axis, the side
// direction as the cylinder's; speed along the outward direction +0x44.
// @gow1 001ecbec @gow2 002e9568
void emitter_cone_solid_emit(Emitter* o, be<f32>* pos, be<f32>* vel) {
    const f32 k = 1.0f / 1073741824.0f;   // 2^-30
    const f32 angle = (f32(sdk::rand()) * k) * f32(reinterpret_cast<const be<f32>*>(o->params.get())[0x38 / 4]);
    const f32 a = std::sqrt(f32(sdk::rand()) * k);
    const f32 rb = f32(sdk::rand());
    const f32 c = math::sin_cos(angle, 1);
    const f32 radius = a * std::sqrt(rb * k);
    const f32 x = radius * c;
    const f32 z = radius * math::sin_cos(angle, 0);
    const f32 y0 = a * 0.0f;
    f32 nx = x, ny = y0, nz = z;
    unit3(nx, ny, nz);
    f32 sy = std::fmaf(x, 0.0f, -(z * 0.0f));
    f32 sx = z - y0;
    f32 sz = y0 - x;
    unit3(sx, sy, sz);
    const f32 along = reinterpret_cast<const be<f32>*>(o->params.get())[0x44 / 4];
    shape_emit_finish(o, x, a, z, nx, ny, nz, sx, sy, sz, along, pos, vel);
}

// One particle out of a ball: a random azimuth up to params+0x38, a polar angle acos(-1..1) and a radius
// cbrt(rand) (even over the volume); outward is the point's direction, the side direction its turn about
// y (as the cylinder's, here with the point's y); speed along the outward direction +0x40.
// @gow1 001ea4e0 @gow2 002e9e44
void emitter_ball_emit(Emitter* o, be<f32>* pos, be<f32>* vel) {
    const f32 k = 1.0f / 1073741824.0f;   // 2^-30
    const f32 az = (f32(sdk::rand()) * k) * f32(reinterpret_cast<const be<f32>*>(o->params.get())[0x38 / 4]);
    const f32 h = f32(sdk::rand()) * k;
    const f32 pol = math::acos_poly((h + h) - 1.0f);
    const f32 r = render::cube_root(f32(sdk::rand()) * k);
    const f32 y = r * math::sin_cos(pol, 1);
    const f32 sp = math::sin_cos(pol, 0);
    const f32 rc = r * math::sin_cos(az, 1);
    const f32 rs = r * math::sin_cos(az, 0);
    const f32 x = sp * rc;
    const f32 z = sp * rs;
    f32 nx = x, ny = y, nz = z;
    unit3(nx, ny, nz);
    const f32 y0 = y * 0.0f;
    f32 sy = std::fmaf(x, 0.0f, -(z * 0.0f));
    f32 sx = z - y0;
    f32 sz = y0 - x;
    unit3(sx, sy, sz);
    const f32 along = reinterpret_cast<const be<f32>*>(o->params.get())[0x40 / 4];
    shape_emit_finish(o, x, y, z, nx, ny, nz, sx, sy, sz, along, pos, vel);
}

// One particle out of a torus around y (ring radius 1): a random angle up to params+0x38 around the ring, a
// tube radius sqrt(rand) x +0x3c and an angle around the tube (-pi..pi); outward is the point's direction
// from the ring, the side direction outward x the ring's tangent, and +0x48 pushes along that tangent.
// @gow1 001ec700 @gow2 002e9084
void emitter_torus_emit(Emitter* o, be<f32>* pos, be<f32>* vel) {
    const f32 k = 1.0f / 1073741824.0f;   // 2^-30
    const auto pf = [o] { return reinterpret_cast<const be<f32>*>(o->params.get()); };
    const f32 az = (f32(sdk::rand()) * k) * f32(pf()[0x38 / 4]);
    const f32 tube = std::sqrt(f32(sdk::rand()) * k) * f32(pf()[0x3c / 4]);
    const f32 h = f32(sdk::rand()) * k;
    const f32 phi = (h + h) * kTorusPi;   // GOW1 3.1415920 (TOC 0x5011b8), GOW2 pi rounded (0x54063c)
    const f32 ca = math::sin_cos(az, 1);
    const f32 sa = math::sin_cos(az, 0);
    const f32 y = tube * math::sin_cos(phi, 1);
    const f32 ring = std::fmaf(tube, math::sin_cos(phi, 0), 1.0f);
    const f32 nca = 0.0f - ca;
    const f32 x = ca * ring;
    const f32 z = sa * ring;
    const f32 t_y = std::fmaf(ca, 0.0f, -(sa * 0.0f));   // the tangent (sa, 0, -ca), its zero products kept
    const f32 rx = x - ca, rz = z - sa;
    f32 nx = rx, ny = y, nz = rz;
    unit3(nx, ny, nz);
    f32 sy = std::fmaf(rx, nca, -(sa * rz));
    f32 sx = std::fmaf(rz, t_y, -(y * nca));
    f32 sz = std::fmaf(sa, y, -(rx * t_y));
    unit3(sx, sy, sz);
    const f32 along = pf()[0x44 / 4];
    shape_emit_finish(o, x, y, z, nx, ny, nz, sx, sy, sz, along, pos, vel, sa, t_y, nca);
}

}  // namespace gowc::particle
