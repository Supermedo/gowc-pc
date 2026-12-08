// SuperMedo God of War Collection PC - part 1's meshes read back from their PS2-era VIF packets (both games; split
// from src/gow1/engine/model_draw.cpp: GOW2 has the same code).
#include "engine/engine/mesh_vif_read.h"

#include <cstring>

namespace gowc::engine {

namespace {

be<u32>& word(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }

// ---- part 1's meshes read back from their PS2-era VIF packets: the positions (V4-32 or V4-16, 1/16 units,
// the low 16 bits of w: bit 15 "no kick" (a strip restart), 0..0x7fff a weight in 1/4096) and normals (V3-8,
// /127) of each strip unpacked into a list of 7-float vertices (x y z weight nx ny nz) in the mesh node's
// buffer (+0x48); a strip's first two vertices are written again before its third (prev, cur, new)

// @gow1 006d187c @gow2 00823420  the streams found in the packets of the batch being read and the strip state
struct VifStreams {
    u32 s64[3], s65[3], s6e[3];   // 0x00 per target: the V2-32 / V2-16 / V4-8 streams seen (0xdeadbeef)
    u32 normals;                  // 0x24 V3-8
    u32 pos32;                    // 0x28 V4-32
    u32 pos16;                    // 0x2c V4-16
    u32 count;                    // 0x30 the vertices of the GIF tags of the batch
    s32 run;                      // 0x34 the vertices kicked in the current strip
    s32 seen;                     // 0x38 the vertices read
    f32 prev[8], cur[8];          // 0x3c the strip's last two vertices
};
VifStreams g_vif;

u32 le32_at(u32 a) { return bswap(u32(*ptr<be<u32>>(a))); }
u16 le16_at(u32 a) { return bswap(u16(*ptr<be<u16>>(a))); }

// @gow1 001d8444 @gow2 002d1318
void vif_reset() {
    for (u32 i = 0; i < 3; ++i) g_vif.s64[i] = g_vif.s65[i] = g_vif.s6e[i] = 0;
    g_vif.normals = g_vif.pos32 = g_vif.pos16 = 0;
}

// @gow1 001d8514 @gow2 002d13e8  the VIF codes at `at` up to the next UNPACK: STCYCL (its cycle length to `cl`), STMOD and
// STROW skipped; 0 (or a 0 / MSCAL first) when there is none; else the UNPACK code (`at` past it), its
// command bits (& 0xff00c000), count (0: 256), size in words and address
u32 vif_next_unpack(u32& at, u32& cl, u32& cmd, u32& num, u32& words, u32& addr) {
    u32 v = le32_at(at);
    if (v == 0 || (v & 0xff000000) == 0x14000000) return 0;
    for (;;) {
        if ((v & 0xffff0000) == 0x01000000) {
            cl = v & 0xff;
            at += 4;
        } else if ((v & 0xfffffff0) == 0x05000000) {
            at += 4;
        } else if (v == 0x30000000) {
            at += 0x14;
        } else {
            break;
        }
        v = le32_at(at);
    }
    v = le32_at(at);
    at += 4;
    cmd = v & 0xff00c000;
    num = (v >> 16) & 0xff;
    if (num == 0) num = 0x100;
    u32 size;
    switch (v & 0xff000000) {
    case 0x68000000: size = (num * 16 - num * 4) >> 2; break;              // V3-32
    case 0x6c000000: size = (num << 2) & 0x3ffffffc; break;                // V4-32
    case 0x69000000: size = (num * 8 - num * 2 + 3) >> 2; break;           // V3-16
    case 0x6a000000: size = (num * 2 + num + 3) >> 2; break;               // V3-8
    case 0x60000000: case 0x65000000: case 0x6e000000: size = num & 0x3fffffff; break;
    case 0x61000000: case 0x66000000: case 0x6f000000: size = (num * 2 + 3) >> 2; break;
    case 0x64000000: case 0x6d000000: size = (num << 1) & 0x3ffffffe; break;
    case 0x62000000: size = (num + 3) >> 2; break;
    default: size = 0; break;
    }
    words = size;
    addr = v & 0x3ff;
    return v;
}

// @gow1 001d8480 @gow2 002d1354  a vertex's first 7 floats appended at *out
void vif_emit(const f32* v, u32* out) {
    for (u32 i = 0; i < 7; ++i) *ptr<be<f32>>(*out + 4 * i) = v[i];
    *out += 0x1c;
}

// @gow1 001d87e8 @gow2 002d16bc  the batch's vertices into the strip list
void vif_vertices(u32* out) {
    f32 v[8] = {};
    u32 flag = 0;
    for (u32 i = 0; i < g_vif.count; ++i) {
        if (g_vif.pos32) {
            const u32 p = g_vif.pos32 + i * 16;
            v[3] = 1.0f;
            v[0] = f32(s32(le32_at(p))) * 0.0625f;
            v[1] = f32(s32(le32_at(p + 4))) * 0.0625f;
            v[2] = f32(s32(le32_at(p + 8))) * 0.0625f;
            flag = le32_at(p + 12) & 0xffff;
        } else if (g_vif.pos16) {
            const u32 p = g_vif.pos16 + i * 8;
            v[3] = 1.0f;
            v[0] = f32(s16(le16_at(p))) * 0.0625f;
            v[1] = f32(s16(le16_at(p + 2))) * 0.0625f;
            v[2] = f32(s16(le16_at(p + 4))) * 0.0625f;
            flag = le16_at(p + 6);
        }
        v[3] = f32(flag & 0x7fff) * 0.000244140625f;
        if (g_vif.normals) {
            const u8* n = ptr<u8>(g_vif.normals + i * 3);
            v[7] = 1.0f;
            v[4] = f32(s8(n[0])) / 127.0f;
            v[5] = f32(s8(n[1])) / 127.0f;
            v[6] = f32(s8(n[2])) / 127.0f;
        } else {
            v[4] = v[5] = v[6] = v[7] = 1.0f;
        }
        if (s16(flag) < 0) {
            if (g_vif.run > 0) g_vif.run = 0;
        } else {
            if (g_vif.run == 0 && g_vif.seen > 1) {
                vif_emit(g_vif.prev, out);
                vif_emit(g_vif.cur, out);
                g_vif.run = 2;
            }
            vif_emit(v, out);
            ++g_vif.run;
        }
        std::memcpy(g_vif.prev, g_vif.cur, sizeof(g_vif.cur));
        std::memcpy(g_vif.cur, v, sizeof(v));
        ++g_vif.seen;
    }
}

// @gow1 001d8c00 @gow2 002d1ad4  the batch's vertices written when it had any stream; its count cleared
void vif_flush(u32* last, u32* out) {
    bool any = g_vif.pos16 || g_vif.pos32 || g_vif.normals;
    for (u32 i = 0; i < 3; ++i) any = any || g_vif.s64[i] || g_vif.s65[i] || g_vif.s6e[i];
    if (!any) return;
    vif_vertices(out);
    g_vif.count = 0;
    *last = 0;
}

// a stream's packet: the first one kept (every one when each batch is its own)
void vif_keep(u32& slot, u32 p, bool every) {
    if (every || slot == 0) slot = p;
}

}  // namespace

// @gow1 001d8d0c @gow2 002d1be0  a mesh entry's packets read for its targets `sel` (count of them) at frame `entry`: each
// group of e[0x19] batches from its last batch down to its first, each target's packet of that batch scanned
// for its streams; at the GIF tags of the group's first batch and last target the vertices are written
void vif_entry_vertices(u8* e, u32 entry, const u32* sel, u32 count, u32* out) {
    const u32 batches_all = u32(word(e, 4));
    const u32 last_batch = batches_all - 1;
    if (last_batch == 0) return;
    vif_reset();
    g_vif.count = 0;
    g_vif.run = 0;
    g_vif.seen = 0;
    const u32 per = e[0x19];
    const bool each = per == 1;
    u32 last = 0;
    for (u32 b = 0; b < last_batch;) {
        const u32 next = b + per;
        for (s32 j = s32(next) - 1; s32(b) <= j; --j) {
            for (u32 k = 0; k < count; ++k) {
                const u32 idx = (sel[k] + entry * e[0x18]) * u32(word(e, 4)) + u32(j);
                u8* t = e + s32(idx * 16 + 0x20);
                u32 p = word(t, 4);
                const u32 end = p + u32(word(t, 0)) * 16;
                while (end > p) {
                    u32 cl = 0, cmd = 0, num = 0, words = 0, addr = 0;
                    const u32 v = vif_next_unpack(p, cl, cmd, num, words, addr);
                    if (!(end > p)) break;
                    if (v == 0) {
                        p += 4;
                        continue;
                    }
                    if (cmd == 0x6c008000 && (addr == 0 || addr == 0x155 || addr == 0x2ab)) {
                        // the GIF tags: their loop counts (0: 256) the batch's vertices
                        g_vif.count = 0;
                        for (u32 n = 0; n < num; ++n) {
                            const u32 w0 = *ptr<be<u32>>(p), w1 = *ptr<be<u32>>(p + 4);
                            last = (w1 >> 24) & 0xf;
                            p += 16;
                            u32 loops = w0 >> 24;
                            if (loops == 0) loops = 0x100;
                            g_vif.count += loops;
                        }
                        if (s32(b) == j && count - 1 == k) {
                            vif_flush(&last, out);
                            vif_reset();
                        }
                        continue;
                    }
                    if (num == 1 && cmd == 0x6c008000) {
                        if (addr != 0xf4 && addr != 0x249 && addr != 0x39f) vif_keep(g_vif.pos32, p, each);
                    } else {
                        switch (cmd) {
                        case 0x6a008000: vif_keep(g_vif.normals, p, each); break;
                        case 0x6d008000: vif_keep(g_vif.pos16, p, each); break;
                        case 0x6e00c000: vif_keep(g_vif.s6e[k], 0xdeadbeef, each); break;
                        case 0x6c008000: vif_keep(g_vif.pos32, p, each); break;
                        case 0x64008000: vif_keep(g_vif.s64[k], 0xdeadbeef, each); break;
                        case 0x65008000: vif_keep(g_vif.s65[k], 0xdeadbeef, each); break;
                        default: break;
                        }
                    }
                    p += words * 4;
                }
            }
        }
        b = next;
    }
}

}  // namespace gowc::engine
