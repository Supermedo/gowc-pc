// SuperMedo God of War Collection PC - decompiled GOW2: the texture servers' VRAM drop and rebuild (class 12's set
// slot 0x3c; GOW1 src/gow1/render/texture_vram.cpp and render_misc_b.cpp). GOW2 keeps every slot pool's slots in one
// static array (vrBlocksUsed 0x823d44 counts the slots handed out, the array follows at 0x823d48) instead of a heap
// block per pool, budgets the pools' VRAM differently (a spare of 0x4000 bytes that pools of one slot may borrow,
// a pool may get one slot more when the spare allows) and can skip the pools altogether (GsVram::no_slot_pools).
#include "gow1/render/video.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gs_layout.h"
#include "gow1/render/gs_texture.h"

extern "C" {
extern gowc::be<gowc::s32> g_00823d44;     // vrBlocksUsed: slots of the static array handed to pools
extern gowc::u8 g_00823d48[];              // the slot pools' 12-byte slots
extern gowc::be<gowc::u16> g_0056b9ac;     // the VRAM slot mask (GOW1 0x52b4d4)
// not decompiled yet (GOW2)
}

namespace gowc::ps3std {
s32 printf_f(const char* fmt, ...);   // 0x373428 (libc_printf_var.cpp)
}

namespace gowc::render {

void gs_texture_upload_immediate2(GsTexture* t);   // 0x2d8e80 (gs_texture2.cpp)

void gs_texture_release2(GsTexture* t, s32 force, s32 all);   // 0x2d8728 (gs_texture2.cpp)
void gs_texture_unmake_psmt8h2(GsTexture* t);                 // 0x2d9644 (gs_texture2.cpp)

namespace {

GsBlockTable* tables() { return reinterpret_cast<GsBlockTable*>(g_gs_vram.tables); }
be<u32>* map0() { return reinterpret_cast<be<u32>*>(g_gs_vram.maps); }
be<u32>& pool_u32(u8* pool, u32 off) { return *reinterpret_cast<be<u32>*>(pool + off); }
be<s16>& pool_s16(u8* pool, u32 off) { return *reinterpret_cast<be<s16>*>(pool + off); }

void map_clear(u8* pool, u32 map) {
    for (u32 i = 0; i < 8; ++i) pool_u32(pool, map + i * 4) = 0u;
}
void map_copy(u8* pool, u32 to, u32 from) {
    for (u32 i = 0; i < 8; ++i) pool_u32(pool, to + i * 4) = u32(pool_u32(pool, from + i * 4));
}

// the base level of the texture class set: the level in its current bank's base slot
engine::ObjClass* base_level(engine::LevelSet* set) {
    engine::ObjHdr* h = set->banks.get()[u32(set->bank)].items.get()[u32(set->base_slot)];
    return h ? engine::sub_of_hdr(h) : nullptr;
}

void report_blocks_used() {
    if (s32(g_00823d44) != 0) ps3std::printf_f("**** ERROR: vrBlocksUsed == %d\n", s32(g_00823d44));
}

}  // namespace

// every texture of a server gives up its VRAM slot (GOW1 0x18462c with GOW2's release)
// @gow2 00279dcc
void texture_server_release_all2(engine::ObjClass* srv, s32 force, s32 all) {
    for (engine::ObjLink* n = srv->active.get(); n;) {
        gs_texture_release2(reinterpret_cast<GsTexture*>(engine::obj_from_active_link(n)), force, all);
        n = n->next.get();
    }
}

// every texture server of a level gives up its VRAM (GOW1 0x1846e8)
// @gow2 00279e88
void texture_level_release_all2(engine::ObjClass* level, s32 force, s32 all) {
    for (engine::ObjLink* n = level->active.get(); n; n = n->next.get()) {
        engine::ObjHdr* h = engine::obj_from_active_link(n);
        texture_server_release_all2(h ? engine::sub_of_hdr(h) : nullptr, force, all);
    }
}

// class 12's levels, slot 0x60: the level's textures leave VRAM (all of them, forced; GOW1 0x1846a4)
// @gow2 00279e44
bool texture_level_can_deactivate2(engine::ObjClass*, engine::ObjHdr* o) {
    texture_server_release_all2(o ? engine::sub_of_hdr(o) : nullptr, 1, 1);
    return true;
}

// a pool of 'count' VRAM slots (room for 'capacity', taken from the static slot array), each a w x h psm buffer
// placed in GS memory now; all of them free in every map (GOW1 vram_pool_construct 0x1e0fdc mallocs the slots)
// @gow2 002d9e40
void vram_pool_construct2(u8* pool, u32 count, s16 w, s16 h, u16 psm, u32 capacity) {
    pool_u32(pool, 0x88) = addr_of(g_00823d48) + u32(s32(g_00823d44)) * 0xc;
    g_00823d44 = s32(g_00823d44) + s32(capacity);
    pool_u32(pool, 0x80) = count;
    pool_u32(pool, 0x84) = capacity;
    map_clear(pool, 0x00);
    map_clear(pool, 0x60);
    map_clear(pool, 0x20);
    pool_s16(pool, 0x8c) = w;
    pool_s16(pool, 0x8e) = h;
    *reinterpret_cast<be<u16>*>(pool + 0x90) = psm;
    for (u32 i = 0; i != count; ++i) {
        be<u32>& m = pool_u32(pool, (i >> 3) & 0x1ffffffc);
        m = u32(m) | (1u << (i & 0x1f));
        u8* slot = ptr<u8>(u32(pool_u32(pool, 0x88)) + i * 0xc);
        *reinterpret_cast<be<u16>*>(slot + 2) = u16(i);
        const s32 block = vram_place(pool_s16(pool, 0x8c), pool_s16(pool, 0x8e),
                                     *reinterpret_cast<be<u16>*>(pool + 0x90), nullptr);
        *reinterpret_cast<be<u16>*>(slot) = u16(block);
        *reinterpret_cast<be<u32>*>(slot + 8) = addr_of(pool);
        *reinterpret_cast<be<u32>*>(slot + 4) = 0u;
    }
    map_copy(pool, 0x20, 0x00);
    map_copy(pool, 0x60, 0x00);
    map_copy(pool, 0x40, 0x00);
}

// the pool's slots' buffers given back; its capacity goes back to the static array's count (GOW1 0x1e12f0 frees
// the slots instead)
// @gow2 002da14c @gow2 002da0a8
void vram_pool_destruct2(u8* pool) {
    for (u32 i = 0; i < u32(pool_u32(pool, 0x80)); ++i) {
        const u8* slot = ptr<u8>(u32(pool_u32(pool, 0x88)) + i * 0xc);
        vram_release(s16(u16(*reinterpret_cast<const be<u16>*>(slot))), pool_s16(pool, 0x8c), pool_s16(pool, 0x8e),
                     u16(*reinterpret_cast<be<u16>*>(pool + 0x90)));
    }
    g_00823d44 = s32(g_00823d44) - s32(u32(pool_u32(pool, 0x84)));
}

// a 12-byte VRAM slot {s16 block, u16, owner, 0} for t, placed by vram_place (end: the block after it; GOW1
// 0x185d64 over GOW2's GsVram)
// @gow2 0027b10c
u8* vram_slot_place2(GsTexture* t, be<s32>* end) {
    auto* slot = static_cast<u8*>(mem::pool_alloc(ptr<mem::Pool>(g_gs_vram.slot_pool)));
    *reinterpret_cast<be<u32>*>(slot + 8) = 0u;
    const s32 block = vram_place(s16(u16(t->w)), s16(u16(t->frame_h)), u16(t->upload_psm), end);
    *reinterpret_cast<be<u32>*>(slot + 4) = addr_of(t);
    *reinterpret_cast<be<u16>*>(slot) = u16(block);
    return slot;
}

// one texture server's textures of the kinds in mask (texture byte 0x31): the alpha ones get a VRAM slot again
// and are sent at once, or drop back to PSMT8 when the slot ends past the PSMT8H limit; with reclaim, ones that
// kept a slot mark it again. The others (and the dropped ones) count toward their block table's use (GOW1
// texture_server_revram 0x186158)
// @gow2 0027b198
void texture_server_revram2(engine::ObjClass* srv, u16 mask, s32 reclaim) {
    for (engine::ObjLink* n = srv->active.get(); n; n = n->next.get()) {
        auto* t = reinterpret_cast<GsTexture*>(engine::obj_from_active_link(n));
        if ((mask & 3 & t->_31) == 0) continue;
        if (t->flags & kGsTexAlpha) {
            if (!t->vram) {
                be<s32> end;
                t->vram = vram_slot_place2(t, &end);
                if (t->flags & kGsTexHeapTop) {
                    if (s32(u32(render::g_video.offsets[3])) << 5 < s32(end)) {   // (0x8226a4: the PSMT8H limit, in pages)
                        gs_texture_release2(t, 1, 1);
                        gs_texture_unmake_psmt8h2(t);
                        g_gs_vram.table_users[u16(t->block_table)] = u32(g_gs_vram.table_users[u16(t->block_table)]) + 1;
                        continue;
                    }
                    gs_texture_upload_immediate2(t);
                }
            } else if (reclaim) {
                vram_claim(u32(s32(s16(u16(*reinterpret_cast<const be<u16>*>(t->vram.get()))))), s16(u16(t->w)),
                           s16(u16(t->frame_h)), u16(t->upload_psm));
            }
            continue;
        }
        g_gs_vram.table_users[u16(t->block_table)] = u32(g_gs_vram.table_users[u16(t->block_table)]) + 1;
    }
}

// all textures out of VRAM (forced), the ring empty, every slot pool given back (GOW1 texture_vram_drop 0x184760)
// @gow2 0027bb04
void texture_vram_drop2(engine::LevelSet* set) {
    texture_level_release_all2(base_level(set), 1, 0);
    g_gs_vram.ring_start = 0;
    g_gs_vram.ring_oldest = 0;
    g_gs_vram.ring_newest = 0;
    for (s32 i = 0; i < s32(g_gs_vram.table_count); ++i) {
        if (u8* pool = ptr<u8>(g_gs_vram.table_pools[i])) {
            vram_pool_destruct2(pool);
            mem::pool_free(ptr<mem::Pool>(g_gs_vram.pool_pool), pool);
            g_gs_vram.table_pools[i] = 0u;
        }
        g_gs_vram.table_users[i] = 0u;
    }
    report_blocks_used();
}

// After the layout is dropped: each texture server of the base level puts its alpha textures back and counts the
// rest; then the slot pools are sized (unless no_pools). Tables of up to 64 KB used by more than two textures share
// a budget (their bytes, at most the free VRAM less a reserve: twice the biggest other texture, at most what the
// rest uses, at least the biggest) in proportion to their bytes. What each pool leaves of its share (in 256-byte
// steps) goes to a surplus that starts 0x4000 in debt: a pool whose share is under one slot borrows the rest from
// it or gets none, and a pool may take one slot more than its share while the surplus covers it; at most one slot
// per texture. Last, the used-page bound is found again (GOW1
// texture_vram_rebuild 0x1862e0)
// @gow2 0027b320
void texture_vram_rebuild2(engine::LevelSet* set, u16 mask, s32 reclaim, s32 no_pools) {
    report_blocks_used();
    engine::ObjClass* level = base_level(set);
    for (engine::ObjLink* n = level->active.get(); n; n = n->next.get()) {
        engine::ObjHdr* h = engine::obj_from_active_link(n);
        texture_server_revram2(h ? engine::sub_of_hdr(h) : nullptr, mask, reclaim);
    }

    mem::heap_push(ptr<mem::Heap>(g_gs_vram.heap));
    const s32 count = g_gs_vram.table_count;
    u32 small = 0;           // the bytes of the pooled tables
    u32 total = 0;           // the bytes of all used tables
    u32 largest = 0x10000;   // the biggest other texture (at least 64 KB)
    for (s32 i = 0; i < count; ++i) {
        const s32 users = s32(g_gs_vram.table_users[i]);
        if (users <= 0) continue;
        const u32 size = u32(tables()[i].size);
        total += u32(users) * size;
        if (size <= 0x10000 && users > 2)
            small += u32(users) * size;
        else if (size > largest)
            largest = size;
    }

    u32 used = 0;
    for (u32 b = 0; b < 0x4000; ++b) used += (u32(map0()[s32(b) >> 5]) >> (b & 31)) & 1;
    const u32 free_bytes = (0x4000 - used) << 8;
    u32 reserve = largest << 1;
    if (reserve > total - small) reserve = total - small;
    if (reserve < largest) reserve = largest;
    u32 budget = small;
    if (reserve + small > free_bytes) budget = free_bytes - reserve;

    s32 spare = -0x4000;   // the surplus
    for (s32 i = count - 1; i >= 0; --i) {
        if (no_pools) {
            g_gs_vram.table_pools[i] = 0u;
            continue;
        }
        const GsBlockTable& tb = tables()[i];
        const u32 size = u32(tb.size);
        if (size > 0x10000) {
            g_gs_vram.table_pools[i] = 0u;
            continue;
        }
        const u32 users = g_gs_vram.table_users[i];
        if (s32(users) <= 2) {
            g_gs_vram.table_pools[i] = 0u;
            continue;
        }
        f32 share = 0.0f;
        if (small != 0) share = f32(size * users) / f32(small);
        const u32 bytes = u32(s64(share * f32(budget + 0x3f)));   // this pool's bytes
        u32 slots = bytes / size;
        if (slots == 0) {   // under one slot: the rest from the spare, else no pool
            const s32 need = s32((size - bytes + 0xff) & ~0xffu);
            if (need > spare) {
                g_gs_vram.table_pools[i] = 0u;
                continue;
            }
            spare -= need;
            slots = 1;
        }
        u32 take = users;                   // the slots the pool gets
        u32 taken = size * users;           // their bytes
        bool extra = false;
        if (slots <= users) {
            taken = slots * size;
            if (slots != users) {
                take = slots;
                // one slot more when the spare holds what it costs beyond this pool's bytes
                if (spare > 0x100 && s32(size + taken) < s32(bytes + u32(spare))) {
                    take = slots + 1;
                    spare -= s32((size + taken - bytes + 0xff) & ~0xffu);
                    extra = true;
                }
            }
        }
        if (!extra) spare += s32((bytes - taken) & ~0xffu);
        auto* pool = static_cast<u8*>(mem::pool_alloc(ptr<mem::Pool>(g_gs_vram.pool_pool)));
        for (u32 m = 0; m < 4; ++m) map_clear(pool, m * 0x20);
        pool_u32(pool, 0x80) = 0u;
        pool_u32(pool, 0x88) = 0u;
        vram_pool_construct2(pool, take, s16(s32(tb.w)), s16(s32(tb.h)), u16(u32(tb.psm)), u32(g_gs_vram.table_users[i]));
        g_gs_vram.table_pools[i] = addr_of(pool);
    }
    mem::heap_pop();

    g_gs_vram.ring_start = 0;
    for (s32 w = 0x1ff; w >= 0; --w) {
        if (u32(map0()[w]) != 0) {
            g_gs_vram.ring_start = u32(w + 1);
            break;
        }
    }
    g_gs_vram.ring_newest = 0;
    g_gs_vram.ring_oldest = 0;
}

// class 12's set (vtable 0x516358) slot 0x3c, once a level's records are in: in class 12's heap, the textures
// leave VRAM and are laid out again (no reclaim; GOW1 c12_set_textures_relayout 0x389c78)
// @gow2 00422434
void c12_set_textures_relayout2(engine::ObjClass* c) {
    mem::heap_push(ptr<mem::Heap>(u32(g_gs_vram.heap)));
    auto* set = reinterpret_cast<engine::LevelSet*>(c);
    texture_vram_drop2(set);
    texture_vram_rebuild2(set, u16(g_0056b9ac), 0, s32(g_gs_vram.no_slot_pools));
    mem::heap_pop();
}

}  // namespace gowc::render
