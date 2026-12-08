// SuperMedo God of War Collection PC - decompiled GOW1: model_record pieces with no
// caller left in GOW1: a model object's material animations restarted, and the animated-UV record of a model
// description built (the record draw_passes_b.cpp's part_uv_animate 0x18e1a4 redoes each frame).
#include <cstring>

#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"

namespace gowc::engine {

namespace {
be<u32>& w32(u32 base, u32 off) { return *ptr<be<u32>>(base + off); }
u16 h16(u32 base, u32 off) { return *ptr<be<u16>>(base + off); }
u8 b8(u32 base, u32 off) { return *ptr<u8>(base + off); }
}  // namespace

// Every material of the model object (+0xd0, its class-8 array: count +4, items +8) with an animation player
// (+0x44): the player's clip 0 started (no output), sought to 0, its rate (+0x3c) 1, and updated
// @gow1 0018dfe4
void model_obj_restart_material_anims(u8* o) {
    const s32 n = s32(w32(w32(addr_of(o), 0xd0), 4));
    if (n <= 0) return;
    for (s32 i = 0; i != n; ++i) {
        const u32 mat = w32(w32(w32(addr_of(o), 0xd0), 8), u32(i) * 4);
        Obj* anim = ptr<Obj>(u32(w32(mat, 0x44)));
        if (!anim) continue;
        anim_play_clip(anim, 0, nullptr, 0, 1, 0);
        anim_player_seek(anim, 0.0f);
        *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(anim) + 0x3c) = 1.0f;
        anim_player_update(anim);
    }
}

// The animated-UV record of a model description: stamped with the frame number; one table block on the
// current heap (32-aligned) for the description's _78 runs: sources (+0x10), this frame's copy A (+8, zeroed)
// and B (+0xc), and the pair counts (+0x14). For each model data (+0x24 count, +0x28 items), each of its
// meshes (+8 count, offsets +0x50), each mesh's chunk tables (+2 count, offsets +4) and each chunk (+4 count,
// offsets +0xc) whose material (description +0x10 items, by the chunk's +8) has UV-animated parts (+0x54 &
// 0xe), part j gets the run [rec +0x18 + 8j, rec +0x1c + 8j): every `step` (+0x19) entry of the part's strip
// row from 1 (2 for the last model data when `skip_last` is set): its source, two copies on the heap
// (64-aligned, one block), and the chunk's entries in its rows (+0x18) of both halves (+0xc / 2) pointed at
// copy A (first half) and copy B (second half).
// @gow1 0018e9f0
void model_desc_uv_record_build(u8* rec_p, u32 skip_last, u8* desc_p) {
    const u32 rec = addr_of(rec_p), desc = addr_of(desc_p);
    w32(rec, 0) = u32(render::g_video.frame);
    const u32 runs = w32(desc, 0x78);
    const u32 t = addr_of(mem::heap_alloc(mem::heap_current(), (runs * 16) & ~0xfu, 0x20));
    w32(rec, 0x10) = t;
    w32(rec, 0xc) = t + runs * 8;
    w32(rec, 8) = t + runs * 4;
    w32(rec, 0x14) = runs * 16 - runs * 4 + t;
    const u32 n_runs = w32(desc, 0x78);
    w32(rec, 4) = n_runs;
    for (u32 i = 0; i < n_runs; ++i) w32(w32(rec, 8), i * 4) = 0u;

    const u32 n_data = w32(desc, 0x24);
    const u32 mats = w32(desc, 0x10);
    u32 items = w32(desc, 0x28);
    if (n_data == 0) return;
    u32 idx = 0;
    for (u32 di = 0; di != n_data; ++di, items += 4) {
        const u32 data = w32(items, 0);
        const u32 n_mesh = w32(data, 8);
        if (n_mesh == 0) continue;
        for (u32 mi = 0; mi != n_mesh; ++mi) {
            const u32 mesh = data + w32(data, 0x50 + mi * 4);
            const u32 n_tab = h16(mesh, 2);
            if (n_tab == 0) continue;
            for (u32 ti = 0; ti != n_tab; ++ti) {
                const u32 tab = mesh + w32(mesh, 4 + ti * 4);
                const u32 n_chunk = w32(tab, 4);
                if (n_chunk == 0) continue;
                const u32 last = (s32(di ^ (n_data - 1)) == 0) ? 1u : 0u;   // the abs / sign-bit test
                for (u32 ci = 0; ci != n_chunk; ++ci) {
                    const u32 chunk = tab + w32(tab, 0xc + ci * 4);
                    const u32 mat = w32(mats, u32(h16(chunk, 8)) * 4);
                    const s32 parts = s16(h16(mat, 0x40));
                    if (parts == 0) continue;
                    for (s32 j = 0; j != parts; ++j) {
                        const u32 part = w32(mat, 0x64 + u32(j) * 4);
                        if ((w32(part, 0x54) & 0xe) == 0) continue;
                        u32 s = 1;
                        const u32 n_ent = w32(chunk, 4);
                        if (skip_last) s = last + 1;
                        const u32 step = b8(chunk, 0x19);
                        const u32 strip = b8(tab, 0xc + w32(tab, 4) * 4 + ci * 4 + u32(j));
                        w32(rec, 0x18 + u32(j) * 8) = idx;
                        for (; s < n_ent; s += step, ++idx) {
                            const u32 at = idx * 4;
                            auto entry = [&](u32 k) { return chunk + u32(s32((k << 4) + 0x20)); };
                            const u32 e = strip * w32(chunk, 4) + s;
                            w32(w32(rec, 0x10), at) = w32(entry(e), 4);
                            w32(w32(rec, 0x14), at) = u32(b8(w32(w32(rec, 0x10), at), 5)) + 1;
                            const u32 qw = w32(entry(s + strip * w32(chunk, 4)), 0);
                            const u32 bytes = qw * 16;
                            w32(w32(rec, 8), at) = addr_of(mem::heap_alloc(mem::heap_current(), qw * 32, 0x40));
                            w32(w32(rec, 0xc), at) = w32(w32(rec, 8), at) + bytes;
                            std::memcpy(ptr<void>(u32(w32(w32(rec, 8), at))), ptr<void>(u32(w32(w32(rec, 0x10), at))), bytes);
                            std::memcpy(ptr<void>(u32(w32(w32(rec, 0xc), at))), ptr<void>(u32(w32(w32(rec, 0x10), at))), bytes);
                            const u32 n = w32(chunk, 4);
                            const u32 half = w32(chunk, 0xc) >> 1;
                            const u32 a = w32(w32(rec, 8), at), b = w32(w32(rec, 0xc), at);
                            const u32 base = s + strip * n;
                            for (u32 q = 0; q != half; ++q) {
                                for (u32 p = 0; p < b8(chunk, 0x18); ++p) {
                                    w32(entry(base + (p + b8(chunk, 0x18) * q) * w32(chunk, 4)), 4) = a;
                                    w32(entry(base + (p + (q + half) * b8(chunk, 0x18)) * w32(chunk, 4)), 4) = b;
                                }
                            }
                        }
                        w32(rec, 0x1c + u32(j) * 8) = idx;
                    }
                }
            }
        }
    }
}

}  // namespace gowc::engine
