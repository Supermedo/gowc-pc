// SuperMedo God of War Collection PC - Renderer_SPU job type 3: the particle vertex builder ("@spu renderer"
// addresses are the SPU program's local-store addresses, ELF 0x495500). Decompiled from the SPU code with
// tools/spudis.py and tools/spulift.py, verified against tools/spuemu.py.
//
// The PPU (gs_packet_build 0x1e6024) sends one job per particle system: its record (the channel maps and
// the slot defaults), the first of a chain of 0x800-byte particle chunks, the vertex buffer to fill and a
// scratch command buffer whose first word jumps to itself. Per chunk the SPU culls the chunk's sphere, then
// per particle copies the particle's quads into the record's slots, evaluates the record's channels (age
// curves, gravity, drag, the texture atlas frame) into the type's inputs and builds the particle's
// vertices (camera-facing quads, rotated quads, oriented quads, lines, discs, rings) into three 16 KB
// windows that stream to the vertex buffer. It ends with the scratch commands: a jump past the hole, the
// draw of the vertices written, a return.
//
// The local store is the task's buffer (renderer_spu.cpp); the data stays big-endian there, as in the
// SPU's. DMA is memcpy (PS3 addresses are host addresses); the SPU's halt checks on a transfer are fatal.
//
// GOW2's Renderer_SPU (ELF 0x4d7d00) has the same code (tools: work/b69_spudiff.py, b69_spuregion.py; checked
// in tools/spuemu.py by work/b69_spucmp.py) except: no ring scale (the chunk does not store the job's +0xdc, the
// disc's radius is L2.w), and the glow's centre uv (type_glow). Its functions sit elsewhere ("GOW2 xxxxx" below)
// and its .bss starts 0x100 later (the state at LS 0x2fb00); neither changes this code.
#include "gow1/spu/renderer_particles.h"

#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>

#include "gowc/arena.h"
#include "gowc/game.h"
#include "gow1/spu/spu_math.h"

namespace gowc::spu {

namespace {

// ---------------------------------------------------------------- local store

struct Quad {
    be<f32> f[4];
};
static_assert(sizeof(Quad) == 16);

f32 rf(const u8* p, u32 off) {
    be<f32> v;
    std::memcpy(&v, p + off, 4);
    return v;
}
u32 rw(const u8* p, u32 off) {
    be<u32> v;
    std::memcpy(&v, p + off, 4);
    return v;
}
s16 rh(const u8* p, u32 off) {
    be<s16> v;
    std::memcpy(&v, p + off, 2);
    return v;
}
void wf(u8* p, u32 off, f32 v) {
    const be<f32> b = v;
    std::memcpy(p + off, &b, 4);
}
void ww(u8* p, u32 off, u32 v) {
    const be<u32> b = v;
    std::memcpy(p + off, &b, 4);
}

void dma_check(const void* ls, u32 ea, u32 size) {
    if ((reinterpret_cast<uintptr_t>(ls) & 15) || (ea & 15) || size > 0x4000 || (size & 15))
        fatal("Renderer_SPU: bad particle DMA (ls %p, ea %08x, size %x)", ls, ea, size);
}
void dma_get(void* ls, u32 ea, u32 size) {
    dma_check(ls, ea, size);
    std::memcpy(ls, ptr<u8>(ea), size);
}
void dma_put(u32 ea, const void* ls, u32 size) {
    dma_check(ls, ea, size);
    std::memcpy(ptr<u8>(ea), ls, size);
}

// ---------------------------------------------------------------- the job

// the type-3 job as 0x3828 sees it (the SPU passes job + 4; offsets here are from the job's start)
struct ParticleJob {
    be<u32> type;               // 0x00 3
    be<u32> cmd_ea;             // 0x04 the scratch command buffer (its first word jumps to itself)
    be<u32> cmd_offset;         // 0x08 its RSX offset
    be<u32> cmd_size;           // 0x0c
    be<u32> primitive;          // 0x10
    be<u32> chunk;              // 0x14 the first particle chunk (0x800 bytes, the next one's EA at +0x20)
    be<u32> rec;                // 0x18 the record
    be<u32> rec_size;           // 0x1c
    be<u32> vb_ea;              // 0x20 the vertex buffer
    be<u32> vb_bytes;           // 0x24
    u8 xform[0x68];             // 0x28 the object-to-clip matrix (+0x00..0x3c), the clip record (+0x44..0x64)
    u8 view_proj_screen[0x40];  // 0x90
    be<f32> step;               // 0xd0
    be<u16> stride;             // 0xd4 the particle's quads
    be<u16> group;              // 0xd6
    be<u16> tex_w;              // 0xd8 (the atlas cell size: the word at 0xd8 is read whole)
    be<u16> tex_h;              // 0xda
    be<f32> ring_scale;         // 0xdc
};
static_assert(sizeof(ParticleJob) == 0xe0);

// ---------------------------------------------------------------- the state (LS 0x2fa00 and .data)

// the output list (LS 0x2fa00, 0x3608) and the per-chunk scalars, plus the stack the SPU code keeps
// between calls (0x50b0's inputs and channel outputs, the ring of 0x82d8 / 0x8e58)
struct ParticleState {
    u32 count;          // 0x2fa00 vertices written
    u8* window[3];      // 0x2fa04 buffer, +0x4000, +0x8000: 0x1000 words each
    u32 idx;            // 0x2fa10 the window being filled (0 / 1; 2 is the overflow of 1)
    u32 committed;      // 0x2fa14 words in the window
    u32 pending;        // 0x2fa18 words of the vertex being built
    u32 dest;           // 0x2fa20 the vertex buffer (a u64 EA)
    u32 written;        // 0x2fa28 bytes put
    u32 total;          // 0x2fa2c the vertex buffer's bytes, 16-aligned
    u32 tag;            // 0x2fa30
    const u8* view_proj;  // 0x2fa40 the job's view_proj_screen
    f32 v1;             // 0x2fa50 the quad's texture rectangle
    f32 u0;             // 0x2fa60
    f32 v0;             // 0xf930 (.data)
    f32 u1;             // 0xf940
    u32 tex_w;          // 0xf950 the job's word at 0xd8 (tex_w in the high half)
    u32 tex_h;          // 0xf960 the word at 0xda
    f32 ring_scale;     // 0xf970 (GOW1 only)
    Quad L[32];         // 0x50b0's sp+0x50: the type's inputs (kept between particles, as the stack is)
    Quad O[47];         // 0x50b0's sp+0x250: the channel outputs
    Quad ring[65];      // the ring of 0x82d8 / 0x8e58 (ring[0] is the slot below the first point)
};
static_assert(sizeof(ParticleState) <= 0x1000);

ParticleState* state_of(u8* buffer) { return reinterpret_cast<ParticleState*>(buffer + (0x2fa00 - 0xfa00)); }

// @spu renderer 03608  the output list over the three windows at buffer; returns buffer + 0xc000
u8* list_init(ParticleState* s, u8* buffer, u32 dest, u32 total, u32 tag) {
    s->count = 0;
    s->window[0] = buffer;
    s->window[1] = buffer + 0x4000;
    s->window[2] = buffer + 0x8000;
    s->idx = 0;
    s->committed = 0;
    s->pending = 0;
    s->dest = dest;
    s->written = 0;
    s->total = (total + 15) & ~15u;
    s->tag = tag;
    return buffer + 0xc000;
}

// @spu renderer 036f0  puts up to 16 KB of the current window to the vertex buffer's next bytes
void list_flush(ParticleState* s) {
    u32 n = s->total - s->written;
    if (!n) return;
    if (n > 0x3fff) n = 0x4000;
    if (s->tag > 31) fatal("Renderer_SPU: bad DMA tag %u", s->tag);
    dma_put(s->dest + s->written, s->window[s->idx], n);
    s->written += n;
}

// the end of every vertex builder: the vertex's words join the window; a full window (0x1000 words) goes
// out, the words past it (in the next window, or in window 2 behind window 1: moved to window 0) start the
// next one
void list_commit(ParticleState* s, u32 vertices) {
    u32 c = s->committed + s->pending;
    s->committed = c;
    if (c > 0xfff) {
        c -= 0x1000;
        s->committed = c;
        if (c != 0 && s->idx != 0) std::memmove(s->window[0], s->window[2], c * 4);
        list_flush(s);
        s->idx = 1 - s->idx;
    }
    s->pending = 0;
    s->count += vertices;
}

// where the next words go
u8* list_cursor(ParticleState* s) { return s->window[s->idx] + (s->committed + s->pending) * 4; }

// ---------------------------------------------------------------- clipping

// @spu renderer 0d100  1 when xyzw is outside the clip record (at X + 0x44..0x64), else 0
u32 clip_cull(const u8* X, f32 x, f32 y, f32 z, f32 w) {
    if (!(rf(X, 0x60) > z - w)) return 1;
    if (!(z + w > rf(X, 0x64))) return 1;
    const f32 a = x * rf(X, 0x50);
    const f32 b = z * rf(X, 0x58);
    if (!(b > a - w)) return 1;
    if (!(b > -a - w)) return 1;
    const f32 c = y * rf(X, 0x44);
    const f32 e = z * rf(X, 0x48);
    if (!(e > c - w)) return 1;
    return (e > -c - w) ? 0 : 1;
}

// @spu renderer 0d1f0  the sphere {x, y, z, r} through the matrix, its radius times w
u32 sphere_cull(const u8* X, f32 x, f32 y, f32 z, f32 r) {
    auto row = [&](u32 k) {
        return fma(rf(X, 4 * (12 + k)), 1.0f,
                   fma(z, rf(X, 4 * (8 + k)), fma(x, rf(X, 4 * k), y * rf(X, 4 * (4 + k)))));
    };
    const f32 ox = row(0), oy = row(1), oz = row(2), ow = row(3);
    return clip_cull(X, ox, oy, oz, ow * r) & 0xff;
}

// @spu renderer 0d380  the outcode of xyz (no w): a bit per clip plane it is outside of
u32 outcode(const u8* X, f32 x, f32 y, f32 z) {
    u32 c = (rf(X, 0x60) > z) ? 0 : 1;
    if (!(z > rf(X, 0x64))) c |= 2;
    const f32 a = x * rf(X, 0x50);
    const f32 b = z * rf(X, 0x58);
    if (!(b > a)) c |= 4;
    if (!(b > -a)) c |= 8;
    const f32 cy = y * rf(X, 0x44);
    const f32 e = z * rf(X, 0x48);
    if (!(e > cy)) c |= 16;
    if (!(e > -cy)) c |= 32;
    return c;
}

// the point L through the matrix (x, y, z; the translation added as fma(t, 1, ...))
struct V4 {
    f32 x, y, z, w;
};
V4 transform(const u8* X, const Quad& l) {
    const f32 lx = l.f[0], ly = l.f[1], lz = l.f[2];
    auto row = [&](u32 k) {
        return fma(rf(X, 4 * (12 + k)), 1.0f,
                   fma(lz, rf(X, 4 * (8 + k)), fma(lx, rf(X, 4 * k), ly * rf(X, 4 * (4 + k)))));
    };
    return {row(0), row(1), row(2), row(3)};
}

// ---------------------------------------------------------------- the six-vertex quad

// @spu renderer 03e40  six 0x24-byte vertices (position written by the caller, the colour xyzw, the uv of
// the quad's corner) at the window's cursor; returns them
u8* emit_quad(ParticleState* s, const Quad& colour) {
    // (window 0 nearly full waits for window 1's DMA: nothing to wait for here)
    u8* v = list_cursor(s);
    s->pending += 54;
    const f32 uv[6][2] = {{s->u0, s->v0}, {s->u1, s->v0}, {s->u0, s->v1},
                          {s->u1, s->v0}, {s->u0, s->v1}, {s->u1, s->v1}};
    for (u32 k = 0; k < 6; ++k) {
        u8* p = v + 0x24 * k;
        for (u32 i = 0; i < 4; ++i) wf(p, 0xc + 4 * i, colour.f[i]);
        wf(p, 0x1c, uv[k][0]);
        wf(p, 0x20, uv[k][1]);
    }
    return v;
}

void put_xyz(u8* v, u32 k, f32 x, f32 y, f32 z) {
    wf(v, 0x24 * k + 0, x);
    wf(v, 0x24 * k + 4, y);
    wf(v, 0x24 * k + 8, z);
}

// the four corners of a quad into its six vertices (0 1 2, 1 2 3)
void put_quad(u8* v, f32 z, f32 x0, f32 y0, f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3) {
    put_xyz(v, 0, x0, y0, z);
    put_xyz(v, 1, x1, y1, z);
    put_xyz(v, 2, x2, y2, z);
    put_xyz(v, 3, x1, y1, z);
    put_xyz(v, 4, x2, y2, z);
    put_xyz(v, 5, x3, y3, z);
}

// ---------------------------------------------------------------- the vertex builders (table 0xf8f0)
// X: the job's matrix and clip record; E: the record's slots + (rec+8 & ~3); L: the inputs (L0 colour,
// L1 position and size, L2 / L3 per type)

using TypeFn = u32 (*)(ParticleState*, const u8* X, const u8* E, const Quad* L);

// @spu renderer 03e38  types 0, 6, 10..13: nothing
u32 type_none(ParticleState*, const u8*, const u8*, const Quad*) { return 0; }

// @spu renderer 07518  type 1: a camera-facing square of half-size L1.w (times w)
u32 type_sprite(ParticleState* s, const u8* X, const u8*, const Quad* L) {
    const V4 P = transform(X, L[1]);
    const f32 size = L[1].f[3];
    if (clip_cull(X, P.x, P.y, P.z, size)) return 0;
    u8* v = emit_quad(s, L[0]);
    const f32 d = P.w * size;
    put_quad(v, P.z, P.x - d, P.y - d, P.x + d, P.y - d, P.x - d, P.y + d, P.x + d, P.y + d);
    list_commit(s, 6);
    return 1;
}

// the screen's aspect terms of types 2 and 3 from the matrix's second row: 0 when it has no x/y part
bool aspect_terms(const u8* X, f32* ka, f32* kb) {
    const f32 x4 = rf(X, 0x10), x5 = rf(X, 0x14), x6 = rf(X, 0x18);
    const f32 t = fnms(x6, x6, 1.0f);
    if (t == 0.0f) return false;
    const f32 sq = sqrt(t);
    *ka = div(x5 - x4, sq);
    *kb = div(x5 + x4, sq);
    return true;
}

// @spu renderer 06db8  type 2: a camera-facing square, corrected for the matrix's aspect
u32 type_sprite_aspect(ParticleState* s, const u8* X, const u8*, const Quad* L) {
    f32 ka, kb;
    if (!aspect_terms(X, &ka, &kb)) return 0;
    const V4 P = transform(X, L[1]);
    const f32 size = L[1].f[3];
    const f32 aa = (0.0f > ka) ? -ka : ka;
    const f32 ab = (0.0f > kb) ? -kb : kb;
    const f32 big = (aa > ab) ? aa : ab;
    if (clip_cull(X, P.x, P.y, P.z, size * big)) return 0;
    u8* v = emit_quad(s, L[0]);
    const f32 rw = size * P.w;
    const f32 d1 = kb * rw, d2 = ka * rw;
    put_quad(v, P.z, P.x - d1, P.y - d2, P.x + d2, P.y - d1, P.x - d2, P.y + d1, P.x + d1, P.y + d2);
    list_commit(s, 6);
    return 1;
}

// sin and cos the SPU way: quadrant q = round(a * 2/pi), x = a - q pi/2 (two parts), the polynomials,
// the quadrant's swap and signs
void sincos(f32 a, f32* sn, f32* cs) {
    const f32 t = a * fbits(0x3f22f983);
    const f32 half = std::bit_cast<f32>((std::bit_cast<u32>(t) & 0x80000000u) | 0x3f000000u);
    const s32 q = s32(t + half);   // cflts: truncates
    const f32 qf = f32(q);
    const f32 x = fnms(qf, fbits(0x33a22168), fnms(qf, fbits(0x3fc90fd9), a));
    const f32 x2 = x * x;
    const f32 c = fma(fma(fma(x2, fbits(0xbab24992), fbits(0x3d2aa035)), x2, fbits(0xbeffffdf)), x2, 1.0f);
    const f32 sp = fma(fma(fma(x2, fbits(0xb94c8c6d), fbits(0x3c088342)), x2, fbits(0xbe2aaaa1)), x2 * x, x);
    const u32 qs = u32(q) & 3, qc = qs + 1;
    f32 r = (qs & 1) ? c : sp;
    *sn = (qs & 2) ? -r : r;
    r = (qc & 1) ? c : sp;
    *cs = (qc & 2) ? -r : r;
}

// @spu renderer 06528  type 3: a camera-facing square turned by L2.w (radians), corrected for the aspect
u32 type_sprite_rotated(ParticleState* s, const u8* X, const u8*, const Quad* L) {
    f32 ka, kb;
    if (!aspect_terms(X, &ka, &kb)) return 0;
    const V4 P = transform(X, L[1]);
    const f32 size = L[1].f[3];
    if (clip_cull(X, P.x, P.y, P.z, size * fbits(0x3fb504f3))) return 0;
    f32 sn, cs;
    sincos(L[2].f[3], &sn, &cs);
    u8* v = emit_quad(s, L[0]);
    const f32 rw = size * P.w;
    const f32 d1 = rw * fms(kb, cs, ka * sn);
    const f32 d2 = rw * fma(kb, sn, ka * cs);
    put_quad(v, P.z, P.x - d1, P.y - d2, P.x + d2, P.y - d1, P.x - d2, P.y + d1, P.x + d1, P.y + d2);
    list_commit(s, 6);
    return 1;
}

// the direction (dx, dy, dz, dw) through the matrix's 3x4 part (w as fma(dw, m, ...), plain adds)
V4 rotate(const u8* X, f32 dx, f32 dy, f32 dz, f32 dw) {
    auto row = [&](u32 k) {
        return fma(dw, rf(X, 4 * (12 + k)), fma(dz, rf(X, 4 * (8 + k)), fma(dx, rf(X, 4 * k), dy * rf(X, 4 * (4 + k)))));
    };
    return {row(0), row(1), row(2), 0.0f};
}

// @spu renderer 05c98  type 8: a quad along the direction L2 (a streak), its width across the view
u32 type_streak(ParticleState* s, const u8* X, const u8* E, const Quad* L) {
    const V4 P = transform(X, L[1]);
    const f32 rad = L[1].f[3];
    if (clip_cull(X, P.x, P.y, P.z, rad * fbits(0x3fb504f3))) return 0;
    u8* v = emit_quad(s, L[0]);
    const V4 D = rotate(X, L[2].f[0] * rad, L[2].f[1] * rad, L[2].f[2] * rad, 0.0f * rad);
    f32 cx = fms(P.z, D.y, P.y * D.z);
    f32 cy = fms(P.x, D.z, P.z * D.x);
    f32 cz = fms(P.y, D.x, P.x * D.y);
    const f32 len = sqrt(fma(cz, cz, fma(cx, cx, cy * cy)));
    if (len != 0.0f) {
        const f32 k = div(1.0f, len);
        cx = cx * k;
        cy = cy * k;
        cz = cz * k;
    }
    cx = cx * rad;
    cy = cy * rad;
    cz = cz * rad;
    const f32 e30 = rf(E, 0x30), e34 = rf(E, 0x34), e40 = rf(E, 0x40), e44 = rf(E, 0x44);
    const f32 ax = fnms(e34, D.x, P.x), ay = fnms(e34, D.y, P.y), az = fnms(e34, D.z, P.z);
    const f32 bx = fnms(e44, D.x, P.x), by = fnms(e44, D.y, P.y), bz = fnms(e44, D.z, P.z);
    const f32 sx0 = e30 * cx, sy0 = e30 * cy, sz0 = e30 * cz;   // (multiplied, then added: not fused)
    const f32 sx1 = e40 * cx, sy1 = e40 * cy, sz1 = e40 * cz;
    put_xyz(v, 0, ax + sx0, ay + sy0, az + sz0);
    put_xyz(v, 1, ax + sx1, ay + sy1, az + sz1);
    put_xyz(v, 2, sx0 + bx, sy0 + by, sz0 + bz);
    put_xyz(v, 3, ax + sx1, ay + sy1, az + sz1);
    put_xyz(v, 4, sx0 + bx, sy0 + by, sz0 + bz);
    put_xyz(v, 5, sx1 + bx, sy1 + by, sz1 + bz);
    list_commit(s, 6);
    return 1;
}

// @spu renderer 09898  type 9: a quad spanned by the directions L2 and L3 (an oriented card)
u32 type_card(ParticleState* s, const u8* X, const u8* E, const Quad* L) {
    const V4 P = transform(X, L[1]);
    const f32 r = L[1].f[3];
    if (clip_cull(X, P.x, P.y, P.z, r * fbits(0x3fb504f3))) return 0;
    u8* v = emit_quad(s, L[0]);
    const f32 w = r * 0.0f;
    // (the 0 w's translation term is a separate add here)
    auto dir = [&](f32 dx, f32 dy, f32 dz) {
        V4 d;
        d.x = fma(dz, rf(X, 0x20), fma(dx, rf(X, 0x00), dy * rf(X, 0x10))) + w * rf(X, 0x30);
        d.y = fma(dz, rf(X, 0x24), fma(dx, rf(X, 0x04), dy * rf(X, 0x14))) + w * rf(X, 0x34);
        d.z = fma(dz, rf(X, 0x28), fma(dx, rf(X, 0x08), dy * rf(X, 0x18))) + w * rf(X, 0x38);
        d.w = 0;
        return d;
    };
    const V4 A = dir(r * L[2].f[0], r * L[2].f[1], r * L[2].f[2]);
    const V4 B = dir(L[3].f[0] * r, L[3].f[1] * r, L[3].f[2] * r);
    const f32 e30 = rf(E, 0x30), e34 = rf(E, 0x34), e40 = rf(E, 0x40), e44 = rf(E, 0x44);
    const f32 px0 = fma(e34, A.x, P.x), py0 = fma(e34, A.y, P.y), pz0 = fma(e34, A.z, P.z);
    const f32 px1 = fma(e44, A.x, P.x), py1 = fma(e44, A.y, P.y), pz1 = fma(e44, A.z, P.z);
    const f32 bx0 = e30 * B.x, by0 = e30 * B.y, bz0 = e30 * B.z;
    const f32 bx1 = e40 * B.x, by1 = e40 * B.y, bz1 = e40 * B.z;
    put_xyz(v, 0, px0 + bx0, py0 + by0, pz0 + bz0);
    put_xyz(v, 1, px0 + bx1, py0 + by1, pz0 + bz1);
    put_xyz(v, 2, bx0 + px1, by0 + py1, bz0 + pz1);
    put_xyz(v, 3, px0 + bx1, py0 + by1, pz0 + bz1);
    put_xyz(v, 4, bx0 + px1, by0 + py1, bz0 + pz1);
    put_xyz(v, 5, bx1 + px1, by1 + py1, bz1 + pz1);
    list_commit(s, 6);
    return 1;
}

// @spu renderer 07b80  type 7: a line between L2 and L3, its ends pulled together by L2.w; 7 words a
// vertex (xyz, colour)
u32 type_line(ParticleState* s, const u8* X, const u8*, const Quad* L) {
    auto full = [&](const Quad& q) {
        const f32 qx = q.f[0], qy = q.f[1], qz = q.f[2];
        V4 r;
        r.x = fma(qz, rf(X, 0x20), fma(qx, rf(X, 0x00), qy * rf(X, 0x10))) + rf(X, 0x30) * 1.0f;
        r.y = fma(qz, rf(X, 0x24), fma(qx, rf(X, 0x04), qy * rf(X, 0x14))) + rf(X, 0x34) * 1.0f;
        r.z = fma(qz, rf(X, 0x28), fma(qx, rf(X, 0x08), qy * rf(X, 0x18))) + rf(X, 0x38) * 1.0f;
        r.w = fma(qz, rf(X, 0x2c), fma(qx, rf(X, 0x0c), qy * rf(X, 0x1c))) + rf(X, 0x3c) * 1.0f;
        return r;
    };
    const V4 P = full(L[2]);
    const V4 Q = full(L[3]);
    const f32 t = L[2].f[3];
    const f32 om = 1.0f - t;
    const V4 A = {fma(P.x, t, Q.x * om), fma(P.y, t, Q.y * om), fma(P.z, t, Q.z * om), fma(P.w, t, Q.w * om)};
    const V4 B = {fma(P.x, om, Q.x * t), fma(P.y, om, Q.y * t), fma(P.z, om, Q.z * t), fma(P.w, om, Q.w * t)};
    if (outcode(X, A.x, A.y, A.z) & outcode(X, B.x, B.y, B.z)) return 0;
    u8* v = list_cursor(s);
    s->pending += 14;
    wf(v, 0x00, A.x);
    wf(v, 0x04, A.y);
    wf(v, 0x08, A.z);
    for (u32 i = 0; i < 4; ++i) wf(v, 0x0c + 4 * i, L[1].f[i]);
    wf(v, 0x1c, B.x);
    wf(v, 0x20, B.y);
    wf(v, 0x24, B.z);
    for (u32 i = 0; i < 4; ++i) wf(v, 0x28 + 4 * i, L[0].f[i]);
    list_commit(s, 2);
    return 1;
}

// the ring of types 4 and 5: n points from (c, 0) turned by the slot's (cos, sin) at E+0x20 / +0x24, and
// their mirror images; ring[1 + i]
void build_ring(ParticleState* s, const V4& P, const u8* E, s32 n, f32 c) {
    const f32 ce = rf(E, 0x20), se = rf(E, 0x24);
    f32 sn = 0.0f;
    if (n > 64 / 2) fatal("Renderer_SPU: particle ring of %d", n);
    for (s32 i = 0; i < n; ++i) {
        Quad& a = s->ring[1 + i];
        Quad& b = s->ring[1 + n + i];
        a.f[0] = P.x + c;
        a.f[1] = sn + P.y;
        a.f[2] = P.z;
        b.f[0] = P.x - c;
        b.f[1] = P.y - sn;
        b.f[2] = P.z;
        const f32 s2 = fma(se, c, ce * sn);
        c = fms(ce, c, se * sn);
        sn = s2;
    }
}

// @spu renderer 08e58  type 4: a flat disc of 2n triangles around L2 (radius ring_scale * L2.w; GOW2 086d0:
// L2.w); 7 words a
// vertex (xyz, colour: L0 at the centre, L1 on the rim)
u32 type_disc(ParticleState* s, const u8* X, const u8* E, const Quad* L) {
    const V4 P = transform(X, L[2]);
#if GOWC_GAME == 1
    const f32 rad = s->ring_scale * L[2].f[3];
#else
    const f32 rad = L[2].f[3];
#endif
    if (clip_cull(X, P.x, P.y, P.z, rad)) return 0;
    const s32 n = s32(rw(E, 0x28));
    if (n > 0) build_ring(s, P, E, n, -rad);
    const s32 m = n + n;
    u8* v = list_cursor(s);
    s->pending += u32(m) * 21;
    auto vert = [&](u8* p, f32 x, f32 y, f32 z, const Quad& col) {
        wf(p, 0, x);
        wf(p, 4, y);
        wf(p, 8, z);
        for (u32 i = 0; i < 4; ++i) wf(p, 0xc + 4 * i, col.f[i]);
    };
    auto tri = [&](const Quad& a, const Quad& b) {
        vert(v, P.x, P.y, P.z, L[0]);
        vert(v + 0x1c, a.f[0], a.f[1], a.f[2], L[1]);
        vert(v + 0x38, b.f[0], b.f[1], b.f[2], L[1]);
        v += 0x54;
    };
    for (s32 i = 1; i < m; ++i) tri(s->ring[i], s->ring[1 + i]);
    tri(s->ring[m], s->ring[1]);
    list_commit(s, u32(n) * 6);
    return u32(m);
}

// @spu renderer 082d8  (GOW2 07a20) type 5: a disc of 2n triangles around L2 sized on screen (L2.w over the view w,
// at most 0.0523); 9 words a vertex, the centre's u the disc's size times L3.w and L0.w
u32 type_glow(ParticleState* s, const u8* X, const u8* E, const Quad* L) {
    const V4 P = transform(X, L[2]);
    const f32 size = L[2].f[3];
    if (clip_cull(X, P.x, P.y, P.z, size)) return 0;
    const u8* R = s->view_proj;
    const f32 wr = fma(rf(R, 0x3c), 1.0f,
                       fma(rf(R, 0x2c), L[2].f[2], fma(rf(R, 0x0c), L[2].f[0], rf(R, 0x1c) * L[2].f[1])));
    const f32 q = div(size, wr);
    const f32 m = (q > fbits(0x3d566666)) ? fbits(0x3d566666) : q;
    const s32 n = s32(rw(E, 0x28));
    if (n > 0) build_ring(s, P, E, n, wr * -m);
    const s32 cnt = n + n;
#if GOWC_GAME == 1
    const f32 u = ((m * L[3].f[3]) * L[0].f[3]) * 0.5f;
    const f32 cv = 0.0f;
#else
    // GOW2 (07a20): the centre's uv turns with the disc's size: b = m L3.w 128, (b cos 3b, sin 3b)
    const f32 b = (m * L[3].f[3]) * 128.0f;
    f32 sn, cs;
    sincos(b * 3.0f, &sn, &cs);
    const f32 u = b * cs;
    const f32 cv = sn;
#endif
    u8* v = list_cursor(s);
    s->pending += u32(cnt) * 27;
    auto vert = [&](u8* p, f32 x, f32 y, f32 z, const Quad& col, f32 uu, f32 vv) {
        wf(p, 0, x);
        wf(p, 4, y);
        wf(p, 8, z);
        for (u32 i = 0; i < 4; ++i) wf(p, 0xc + 4 * i, col.f[i]);
        wf(p, 0x1c, uu);
        wf(p, 0x20, vv);
    };
    auto tri = [&](const Quad& qa, const Quad& qb) {
        vert(v, P.x, P.y, P.z, L[0], u, cv);
        vert(v + 0x24, qa.f[0], qa.f[1], qa.f[2], L[1], 0.0f, 0.0f);
        vert(v + 0x48, qb.f[0], qb.f[1], qb.f[2], L[1], 0.0f, 0.0f);
        v += 0x6c;
    };
    for (s32 i = 1; i < cnt; ++i) tri(s->ring[i], s->ring[1 + i]);
    tri(s->ring[cnt], s->ring[1]);
    list_commit(s, u32(n) * 6);
    return u32(cnt);
}

const TypeFn kTypes[14] = {type_none, type_sprite, type_sprite_aspect, type_sprite_rotated, type_disc,
                           type_glow, type_none,   type_line,          type_streak,         type_card,
                           type_none, type_none,   type_none,          type_none};

// ---------------------------------------------------------------- the channels (table 0xf8a0)
// T = {t (the particle's age), t * t / 2, u = t - step, u * u / 2}; P = {slot 0 xyz, step}; S: the
// channel's slots; out: the next output quad. Each returns the output after its own.

using ChannelFn = Quad* (*)(const f32* T, const f32* P, const Quad* S, Quad* out);

f32 sf(const Quad* S, u32 i) { return S[i >> 2].f[i & 3]; }

// @spu renderer 03e20  nothing
Quad* ch_none(const f32*, const f32*, const Quad*, Quad* out) { return out; }
// @spu renderer 04278  the slot
Quad* ch_const(const f32*, const f32*, const Quad* S, Quad* out) {
    *out = S[0];
    return out + 1;
}
// @spu renderer 04560  linear: S0 + t S1
Quad* ch_linear(const f32* T, const f32*, const Quad* S, Quad* out) {
    for (u32 i = 0; i < 4; ++i) out->f[i] = fma(T[0], sf(S, 4 + i), sf(S, i));
    return out + 1;
}
// @spu renderer 04438  quadratic: S0 + t S1 + t^2/2 S2
Quad* ch_quadratic(const f32* T, const f32*, const Quad* S, Quad* out) {
    for (u32 i = 0; i < 4; ++i) out->f[i] = fma(T[1], sf(S, 8 + i), fma(T[0], sf(S, 4 + i), sf(S, i)));
    return out + 1;
}
// @spu renderer 04d20  the step's difference (S0 - S1) u, then S0
Quad* ch_delta(const f32* T, const f32*, const Quad* S, Quad* out) {
    for (u32 i = 0; i < 4; ++i) out[0].f[i] = (sf(S, i) - sf(S, 4 + i)) * T[2];
    out[1] = S[0];
    return out + 2;
}
// @spu renderer 04830  linear at u and at t
Quad* ch_linear2(const f32* T, const f32*, const Quad* S, Quad* out) {
    for (u32 i = 0; i < 4; ++i) {
        out[0].f[i] = fma(T[2], sf(S, 4 + i), sf(S, i));
        out[1].f[i] = fma(T[0], sf(S, 4 + i), sf(S, i));
    }
    return out + 2;
}
// @spu renderer 04638  quadratic at u and at t
Quad* ch_quadratic2(const f32* T, const f32*, const Quad* S, Quad* out) {
    for (u32 i = 0; i < 4; ++i) {
        out[0].f[i] = fma(T[3], sf(S, 8 + i), fma(T[2], sf(S, 4 + i), sf(S, i)));
        out[1].f[i] = fma(T[1], sf(S, 8 + i), fma(T[0], sf(S, 4 + i), sf(S, i)));
    }
    return out + 2;
}
// @spu renderer 049a0  S0 - step S1, then S0
Quad* ch_back(const f32*, const f32* P, const Quad* S, Quad* out) {
    for (u32 i = 0; i < 4; ++i) out[0].f[i] = fnms(P[3], sf(S, 4 + i), sf(S, i));
    out[1] = S[0];
    return out + 2;
}
// @spu renderer 04e70  S0 S1
Quad* ch_scale(const f32*, const f32*, const Quad* S, Quad* out) {
    for (u32 i = 0; i < 4; ++i) out->f[i] = sf(S, i) * sf(S, 4 + i);
    return out + 1;
}
// @spu renderer 04310  S0 (S1 + t S2)
Quad* ch_scale_linear(const f32* T, const f32*, const Quad* S, Quad* out) {
    for (u32 i = 0; i < 4; ++i) out->f[i] = fma(T[0], sf(S, 8 + i), sf(S, 4 + i)) * sf(S, i);
    return out + 1;
}
// @spu renderer 04f48  S0 (S1 + t S2 + t^2/2 S3)
Quad* ch_scale_quadratic(const f32* T, const f32*, const Quad* S, Quad* out) {
    for (u32 i = 0; i < 4; ++i)
        out->f[i] = fma(T[1], sf(S, 12 + i), fma(T[0], sf(S, 8 + i), sf(S, 4 + i))) * sf(S, i);
    return out + 1;
}

// e^x the SPU way: 2^n e^r, e^r as the Pade (1 + a + b) / (1 + a - b), n added to the exponent
f32 exp_spu(f32 x) {
    const f32 half = (0.0f > x) ? -0.5f : 0.5f;
    const s32 n = s32(fma(x, fbits(0x3fb8aa3b), half));
    const f32 nf = f32(n);
    const f32 r = fma(nf, fbits(0xb3fbe8e7), fma(nf, fbits(0xbf317216), x));
    const f32 r2 = r * r;
    const f32 a = r2 * fbits(0x3dccbf9e);
    const f32 b = r * fma(r2, fbits(0x3c085412), fbits(0x3effffff));
    const f32 den = (a - b) + 1.0f;
    const f32 num = (a + b) + 1.0f;
    const f32 y = recip(den);
    const f32 q = num * y;
    const f32 e = fma(fnms(den, y, fbits(0x3f800001)), q, q);
    const u32 eb = std::bit_cast<u32>(e);
    const s32 ex = s32((eb & 0x7f800000u) >> 23) + n;
    u32 o = (eb & ~0x7f800000u) | ((u32(ex) << 23) & 0x7f800000u);
    if (-255 > n || e == 0.0f || 0 > ex) o = 0;
    if (n > 255 || ex > 255) o |= 0x7fffffffu;
    return std::bit_cast<f32>(o);
}

// @spu renderer 04ac0  drag: S0 + k S2 t + k (S1 - k S2)(1 - e^(-t P.z)), k = P.x
Quad* ch_drag(const f32* T, const f32* P, const Quad* S, Quad* out) {
    const f32 k = P[0];
    const f32 e = exp_spu(-T[0] * P[2]);
    const f32 om = 1.0f - e;
    for (u32 i = 0; i < 4; ++i) {
        const f32 g = k * sf(S, 8 + i);
        out->f[i] = fma(k, (sf(S, 4 + i) - g) * om, fma(g, T[0], sf(S, i)));
    }
    return out + 1;
}

// floor the SPU way (|x| < 2^23: truncate, minus 1 when that rounded up)
f32 floor_spu(f32 x) {
    if (!(std::fabs(x) < 8388608.0f)) return x;
    const f32 t = f32(s32(x));
    return (t > x) ? t - 1.0f : t;
}

// @spu renderer 04138  the texture atlas: frame S1.x * frac(S3? .w t) of the frames after the slot, its
// cell (four u32) over the atlas size into the quad's uv rectangle
Quad* ch_atlas(ParticleState* s, const f32* T, const Quad* S, Quad* out) {
    const f32 a = sf(S, 3) * T[0];
    const f32 f = a - floor_spu(a);
    const s32 frame = s32(sf(S, 1) * f);
    const u8* e = reinterpret_cast<const u8*>(S + 1 + frame);
    const f32 c0 = f32(rw(e, 0)), c1 = f32(rw(e, 4)), c2 = f32(rw(e, 8)), c3 = f32(rw(e, 12));
    const f32 w = f32(s->tex_w >> 16) * 16.0f;
    const f32 h = f32(s->tex_h >> 16) * 16.0f;
    s->u1 = c0 * inv(w);
    s->v0 = c3 * inv(h);
    s->u0 = c2 * inv(w);
    s->v1 = c1 * inv(h);
    return out;
}

// ---------------------------------------------------------------- one particle

// the LCG of the record's random channels: 75 x mod 65537 on the lane's 16-bit fraction
f32 lcg_next(f32 a) {
    const s32 q = s32(fma(a, 65536.0f, 0.5f));
    const s32 r = (q * 75) % 65537;
    return f32(r) * fbits(0x37800000);
}

// @spu renderer 050b0  the particle at p: its quads into the slots (map 1, map 2: .w only), the random
// channels (maps 3 and 4, from the chunk's seed A), the age; the channels (maps 5 / 0x80) into the outputs,
// the outputs into the type's inputs (map 6, map 7: .w only); then the type
void particle(ParticleState* s, const u8* job, const u8* p, const u8* rec, Quad* slots, f32* A, f32 age0) {
    for (u32 i = 0; i < 8; ++i) {
        const s16 m = rh(rec, 0x10 + 2 * i);
        if (m >= 0) std::memcpy(&slots[m], p + 16 * i, 16);
    }
    for (u32 i = 0; i < 8; ++i) {
        const s16 m = rh(rec, 0x20 + 2 * i);
        if (m >= 0) std::memcpy(&slots[m].f[3], p + 16 * i + 12, 4);
    }
    const Quad* C = slots + 1;
    for (u32 i = 0; i < 8; ++i) {
        const s16 m = rh(rec, 0x30 + 2 * i);
        if (m < 0) continue;
        Quad o;
        for (u32 k = 0; k < 4; ++k) o.f[k] = fma(A[k], C[1].f[k], C[0].f[k]);
        for (u32 k = 0; k < 4; ++k) A[k] = lcg_next(A[k]);
        slots[m] = o;
        C += 2;
    }
    for (u32 i = 0; i < 8; ++i) {
        const s16 m = rh(rec, 0x40 + 2 * i);
        if (m < 0) continue;
        const f32 o = fma(A[3], C[1].f[3], C[0].f[3]);
        for (u32 k = 0; k < 4; ++k) A[k] = lcg_next(A[k]);
        slots[m].f[3] = o;
        C += 2;
    }
    const f32 born = slots[0].f[3];
    if (0.0f > born) return;
    const f32 step = reinterpret_cast<const ParticleJob*>(job)->step;
    const f32 t = age0 - born;
    const f32 u = t - step;
    const f32 T[4] = {t, t * (t * 0.5f), u, u * (u * 0.5f)};
    const f32 P[4] = {slots[0].f[0], slots[0].f[1], slots[0].f[2], step};
    Quad* out = s->O;
    for (u32 i = 0; i < 8; ++i) {
        const s16 m = rh(rec, 0x70 + 2 * i);
        if (m < 0) continue;
        const Quad* S = slots + rh(rec, 0x80 + 2 * i);
        switch (m) {
        case 0: out = ch_const(T, P, S, out); break;
        case 1: out = ch_delta(T, P, S, out); break;
        case 2: case 3: out = ch_linear(T, P, S, out); break;
        case 4: case 5: out = ch_quadratic(T, P, S, out); break;
        case 6: case 7: case 9: case 10: case 13: case 14: out = ch_none(T, P, S, out); break;
        case 8: out = ch_drag(T, P, S, out); break;
        case 11: out = ch_linear2(T, P, S, out); break;
        case 12: out = ch_quadratic2(T, P, S, out); break;
        case 15: out = ch_atlas(s, T, S, out); break;
        case 16: out = ch_scale(T, P, S, out); break;
        case 17: out = ch_scale_linear(T, P, S, out); break;
        case 18: out = ch_scale_quadratic(T, P, S, out); break;
        case 19: out = ch_back(T, P, S, out); break;
        default: fatal("Renderer_SPU: particle channel %d", m);
        }
    }
    const Quad* o = s->O;
    for (u32 i = 0; i < 8; ++i) {
        const s16 m = rh(rec, 0x50 + 2 * i);
        if (m >= 0) s->L[m] = *o++;
    }
    for (u32 i = 0; i < 8; ++i) {
        const s16 m = rh(rec, 0x60 + 2 * i);
        if (m >= 0) s->L[m].f[3] = (o++)->f[3];
    }
    const u32 type = rw(rec, 4);
    if (type >= 14) fatal("Renderer_SPU: particle type %u", type);
    const u8* E = reinterpret_cast<const u8*>(slots) + (rw(rec, 8) & ~3u);
    kTypes[type](s, job + 0x28, E, s->L);
}

// @spu renderer 0d528  (memcpy)
// @spu renderer 05a18  one chunk: its sphere culled, the per-chunk scalars, then its particles from
// [first (+0x28), last (+0x2c)) of its group (+0x2e)
void chunk(ParticleState* s, const u8* c, const u8* job, const u8* rec, Quad* slots) {
    auto* j = reinterpret_cast<const ParticleJob*>(job);
    if (!(0.0f > rf(c, 0x1c))) {
        if (sphere_cull(job + 0x28, rf(c, 0x10), rf(c, 0x14), rf(c, 0x18), rf(c, 0x1c))) return;
    }
    s->tex_w = rw(job, 0xd8);
    s->tex_h = rw(job, 0xda);
#if GOWC_GAME == 1
    s->ring_scale = j->ring_scale;
#endif
    s->u0 = 0.0f;
    s->v1 = 0.0f;
    s->v0 = 1.0f;
    s->u1 = 1.0f;
    s->view_proj = j->view_proj_screen;
    f32 A[4];
    for (u32 k = 0; k < 4; ++k) A[k] = rf(c, 4 * k);
    const s32 stride = s32(u32(j->stride)) * 16;
    const u8* base = c + 0x30 + 16 * (s32(rh(c, 0x2e)) * s32(u32(j->group)));
    const u8* p = base + s32(rh(c, 0x28)) * stride;
    const u8* end = base + s32(rh(c, 0x2c)) * stride;
    if (p == end) return;
    const f32 age0 = rf(c, 0x24);
    do {
        particle(s, job, p, rec, slots, A, age0);
        p += stride;
    } while (p != end);
}

// ---------------------------------------------------------------- the scratch commands

struct Commands {
    be<u32>* begin;
    be<u32>* end;
    be<u32>* current;
};

void reserve(Commands* c, u32 words) {
    if (c->current + words > c->end) fatal("Renderer_SPU: particle commands overflow");
}

// @spu renderer 0d820  cellGcmSetJumpCommand
void set_jump(Commands* c, u32 offset) {
    reserve(c, 1);
    *c->current++ = 0x20000000u | offset;
}
// @spu renderer 0d8e0  cellGcmSetReturnCommand
void set_return(Commands* c) {
    reserve(c, 1);
    *c->current++ = 0x00020000u;
}
// @spu renderer 0d990  cellGcmSetDrawArrays
void set_draw_arrays(Commands* c, u8 mode, u32 first, u32 count) {
    const u32 n1 = count - 1;
    reserve(c, 8);
    be<u32>* p = c->current;
    p[0] = 0x400c1714u;   // INVALIDATE_VERTEX_FILE (3, no increment)
    p[1] = 0u;
    p[2] = 0u;
    p[3] = 0u;
    p[4] = 0x00041808u;   // SET_BEGIN_END
    p[5] = u32(mode);
    p[6] = 0x00041814u;   // DRAW_ARRAYS
    p[7] = ((n1 & 0xff) << 24) | first;
    c->current = p + 8;
    u32 next = first + (n1 & 0xff) + 1;
    const u32 n = n1 >> 8;
    for (u32 k = n / 0x7ff; k; k--) {
        reserve(c, 0x800);
        p = c->current;
        p[0] = 0x40000000u | (0x7ffu << 18) | 0x1814u;
        for (u32 i = 0; i < 0x7ff; i++, next += 0x100) p[1 + i] = next | 0xff000000u;
        c->current = p + 0x800;
    }
    if (const u32 r = n % 0x7ff) {
        reserve(c, r + 1);
        p = c->current;
        p[0] = 0x40000000u | (r << 18) | 0x1814u;
        for (u32 i = 0; i < r; i++, next += 0x100) p[1 + i] = next | 0xff000000u;
        c->current = p + 1 + r;
    }
    reserve(c, 2);
    p = c->current;
    p[0] = 0x00041808u;
    p[1] = 0u;
    c->current = p + 2;
}

}  // namespace

// @spu renderer 03828  the job: the list over the buffer, the record, the chunk chain (double-buffered:
// the next chunk's DMA starts before this one's walk), the last window, then the scratch commands put over
// the hole (all but the first 128 bytes first, then those, fenced)
void particle_job(const u8* job, u8* buffer) {
    auto* j = reinterpret_cast<const ParticleJob*>(job);
    ParticleState* s = state_of(buffer);
    u8* rec = list_init(s, buffer, j->vb_ea, j->vb_bytes, 0xd);
    const u32 rec_size = (u32(j->rec_size) + 15) & ~15u;
    if (rec_size > 0x4000) fatal("Renderer_SPU: particle record of %x bytes", rec_size);
    dma_get(rec, j->rec, rec_size);
    u8* chunks[2] = {rec + rec_size, rec + rec_size + 0x800};
    u32 ea = j->chunk;
    if (ea) {
        dma_get(chunks[0], ea, 0x800);
        u32 b = 0;
        for (;;) {
            u8* c = chunks[b];
            const u32 next = rw(c, 0x20);
            if (next) dma_get(chunks[1 - b], next, 0x800);
            chunk(s, c, job, rec, reinterpret_cast<Quad*>(rec + 0x90));
            if (!next) break;
            b = 1 - b;
        }
    }
    list_flush(s);
    // (a 4-byte get from the vertex buffer: the fence behind its puts)
    u8* cmd = reinterpret_cast<u8*>((reinterpret_cast<uintptr_t>(chunks[1] + 0x800) + 0x87f) & ~uintptr_t(127));
    const u32 size = j->cmd_size;
    Commands c{reinterpret_cast<be<u32>*>(cmd), reinterpret_cast<be<u32>*>(cmd + size),
               reinterpret_cast<be<u32>*>(cmd)};
    std::memset(cmd, 0, size);
    set_jump(&c, u32(j->cmd_offset) + 4);
    if (s->count) set_draw_arrays(&c, u8(u32(j->primitive)), 0, s->count);
    set_return(&c);
    const u32 dst = j->cmd_ea;
    // port diagnostic: the scratch block must still start with the PPU's jump to itself; anything
    // else means the block was freed and reused before this job ran
    if (const u32 w = std::atomic_ref<u32>(*ptr<u32>(dst)).load(std::memory_order_acquire);
        w != gowc::bswap(0x20000000u | u32(j->cmd_offset)))
        gowc::log("[spu] particle job: scratch %08x is no longer a hole (%08x)\n", dst, gowc::bswap(w));
    // (the RSX polls the hole's first word: it is stored last, with release order)
    const u32 head = size > 128 ? 128 : size;
    if (size > 128) dma_put(dst + 128, cmd + 128, size - 128);
    dma_check(cmd, dst, head);
    std::memcpy(ptr<u8>(dst + 4), cmd + 4, head - 4);
    u32 first;
    std::memcpy(&first, cmd, 4);
    std::atomic_ref<u32>(*ptr<u32>(dst)).store(first, std::memory_order_release);
}

}  // namespace gowc::spu
