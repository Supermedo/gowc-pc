// SuperMedo God of War Collection PC - decompiled GOW2: the level file loader (level_file.h). The logic is GOW1's
// (src/gow1/engine/level_file.cpp) over GOW2's single loader block, with GOW2's record numbers: type 0 has no
// payload, types 0xf / 0x10 that do not fit the ring are skipped, and "SBP_" payloads go to the BP heap.
#include "gow2/engine/level_file.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "engine/engine/sound_bank_load.h"
#include "gow1/core/ps2clock.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::u8 g_008226f0[0x300];   // the loader block (LevelLoader2); the level stack follows at 0x822910
}

namespace gowc::engine {

void sound_banks_service2();   // 0x2a90dc (src/gow2/sound/sound_banks.cpp)
be<u32>& level_stack_top_word();   // 0x8223dc: the level stack's top index (src/engine/engine/record_loaders.cpp)
be<u32>& level_begin_word();       // 0x8223e0: set, the next object made starts a level (record_loaders.cpp)

LevelLoader2& level_loader2() { return *reinterpret_cast<LevelLoader2*>(g_008226f0); }

be<u32>& record_loader_stop() { return level_loader2().stop; }

namespace {

LevelLoader2& L() { return level_loader2(); }

u32 swap32(u32 v) { return (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24); }
u16 swap16(u16 v) { return u16((v >> 8) | (v << 8)); }

// the world's current level (its slot 0x48), 0 if none
ObjClass* world_level2() {
    ObjClass* w = world_class();
    return w ? ptr<ObjClass>(w->vt->slot_48(w)) : nullptr;
}

// the level becomes the world's current one again (its manager's slot 0x40)
void level_push2(ObjClass* level) {
    ObjClass* m = obj_class_of(&level->hdr);
    m->vt->slot_40(m, &level->hdr);
}

}  // namespace

LevelStack2& level_stack2() { return *reinterpret_cast<LevelStack2*>(g_008226f0 + 0x220); }

// @gow2 00233110 @gow2 00232e24  an empty list (a self-linked 8-byte head) put in *holder
void list_head_make(be<u32>* holder) {
    auto* h = static_cast<be<u32>*>(mem::alloc(8));
    h[1] = addr_of(h);
    h[0] = addr_of(h);
    *holder = addr_of(h);
}

namespace {
// (PC, issue #89) the heap levels go in when the heap the game picked has no free piece of their size: 32 MB from
// the C heap, made the first time (the current heap is left as it was). Null when even it has no room.
mem::Heap* level_reserve_heap2(u32 bytes) {
    static mem::Heap* reserve = nullptr;
    if (!reserve) {
        constexpr u32 kSize = 32u << 20;
        void* m = sdk::malloc(kSize);
        if (!m) return nullptr;
        mem::Heap* cur = mem::heap_current();
        reserve = mem::heap_create(m, kSize, "Levels (PC)", 0, 0);
        mem::heap_set_current(cur);
    }
    return mem::heap_largest_free(reserve, 8) >= bytes ? reserve : nullptr;
}
}  // namespace

// @gow2 002bb520  GOW1 level_heap_create 0x1cf368: a level's heap (size -1: the current heap), with 5% more room
// than asked (a size set in next_size wins once), its sound context, and an empty registry list; the world gets a
// fresh node pool
LevelHeap* level_heap_create2(s32 size, u32, const char* name) {
    LevelLoader2& l = L();
    if (u32(l.next_size)) {
        size = s32(u32(l.next_size));
        l.next_size = 0;
        l._21c = 0;
    }
    mem::Heap* prev = mem::heap_current();
    World* w = reinterpret_cast<World*>(world_class());
    LevelHeap* lh;
    if (size == -1) {
        lh = static_cast<LevelHeap*>(mem::pool_alloc(w->pool));
        lh->memory = nullptr;
        lh->heap = mem::heap_current();
    } else {
        mem::Heap* from = l.heap;
        mem::heap_push(from);
        u32 bytes = (u32(size) / 0x14 + u32(size) + 3) & ~3u;
        lh = static_cast<LevelHeap*>(mem::pool_alloc(w->pool));
        const u32 asked = bytes;
        u32 largest = mem::heap_largest_free(nullptr, 8);
        // (PC test aid, issue #89) GOWC_FORCE_CUT=<level>:<bytes>: that level's heap finds <bytes> less room than it
        // asks for; GOWC_NO_RESERVE=1 cuts it the PS3 way
        static const char* force_cut = std::getenv("GOWC_FORCE_CUT");
        if (force_cut && name) {
            const char* colon = std::strchr(force_cut, ':');
            const size_t n = colon ? size_t(colon - force_cut) : std::strlen(force_cut);
            const char* lv = std::strncmp(name, "WAD_", 4) == 0 ? name + 4 : name;
            if (std::strlen(lv) == n && strncasecmp(lv, force_cut, n) == 0) {
                const u32 less = colon ? u32(std::strtoul(colon + 1, nullptr, 0)) : bytes / 4;
                if (largest > bytes - less) largest = bytes - less;
            }
        }
        static const bool no_reserve = std::getenv("GOWC_NO_RESERVE") != nullptr;
        mem::Heap* reserve = nullptr;
        if (largest < bytes) {
            // PC: the PS3 cut the level's heap to the largest free piece here. A level cut short loads only the
            // records that fit and then runs out of memory while its objects are made, which crashed GOW2 at random
            // in the Ice Cavern and elsewhere (issue #89). The level gets its whole size from a PC reserve instead;
            // levels that fit are placed as before. The reserve is made the first time one is needed.
            reserve = no_reserve ? nullptr : level_reserve_heap2(bytes);
            if (!reserve) bytes = largest;
        }
        if (reserve)
            lh->memory = static_cast<u8*>(mem::heap_alloc(reserve, bytes, 8));
        else
            lh->memory = static_cast<u8*>(u32(l.ready) ? mem::heap_alloc_top(from, bytes, 8) : mem::heap_alloc(from, bytes, 8));
        mem::heap_pop();
        lh->heap = mem::heap_create(lh->memory, bytes, name, 0, 0);
        // (PC log) a level that did not fit where the PS3 put it; GOWC_HEAPLOG=1 prints every level heap made
        static const bool hlog = std::getenv("GOWC_HEAPLOG") != nullptr;
        if (largest < asked || hlog)
            std::fprintf(stderr, "[heap] level heap '%s' at %08x: %u of %u bytes (%s %s: %u free, %u in one piece)\n",
                         name ? name : "", addr_of(lh->heap.get()), bytes, asked, reserve ? "PC reserve; did not fit in" : bytes < asked ? "CUT," : "from", from->name,
                         mem::heap_free_bytes(from, nullptr), mem::heap_largest_free(from, 8));
    }
    auto* snd = static_cast<u8*>(mem::alloc(8));
    *reinterpret_cast<be<u32>*>(snd + 4) = 0;
    lh->sounds = snd;
    auto* reg = static_cast<be<u32>*>(mem::alloc(4));
    list_head_make(reg);
    lh->registry = reinterpret_cast<u8*>(reg);
    w->_dc = addr_of(mem::node_pool_create(0x80, 0x80));
    mem::heap_set_current(prev);
    return lh;
}

// @gow2 002bb340  the level heap on top comes off the stack; its heap and sound context are left
void level_heap_leave2() {
    LevelStack2& st = level_stack2();
    const s32 top = st.top;
    st.top = s8(top - 1);
    LevelHeap* lh = st.heaps[top];
    mem::heap_pop();
    sound_context_pop();
    mem::pool_free(reinterpret_cast<World*>(world_class())->pool, lh);
}

// @gow2 002b9eac  record 0x15 (GOW1 0x378 level_start_record): a level starts: its heap (payload: the size and a
// word, little-endian) and sound context are entered; the pump ignores its time slice until the level ends
void level_start_record2(void* rec, void* payload) {
    L().hold = 1;
    const u8* b = static_cast<const u8*>(payload);
    const u32 size = u32(b[0]) | u32(b[1]) << 8 | u32(b[2]) << 16 | u32(b[3]) << 24;
    const u32 word = u32(b[4]) | u32(b[5]) << 8 | u32(b[6]) << 16 | u32(b[7]) << 24;
    LevelHeap* lh = level_heap_create2(s32(size), word, static_cast<const char*>(rec) + 8);
    LevelStack2& st = level_stack2();
    st.top = s8(st.top + 1);
    st.heaps[st.top] = lh;
    mem::heap_push(lh->heap);
    sound_context_push(addr_of(lh->sounds.get()));
}

// @gow2 002b9b3c  record 0x16 (GOW1 999): the level is loaded; the pump keeps its time slice again
void level_done_record2(void*, void*) {
    L().hold = 0;
    level_heap_leave2();
}

// @gow2 002e0b5c  n bytes dropped from the ring unread
void ring_skip(RingBuffer* b, s32 n) {
    const s32 at = n + s32(b->read);
    b->count = s32(b->count) - n;
    b->read = at % s32(b->size);
}

// @gow2 002b96b8  the payloads of types 1, 6 and 0x14 start with a little-endian word
void record_swap_payload2(const RecordHeader* rec, void* payload) {
    const s16 type = s16(u16(rec->type));
    if (type != 1 && type != 6 && type != 0x14) return;
    auto* w = static_cast<be<u32>*>(payload);
    *w = swap32(*w);
}

// @gow2 002b973c  the record's loader, if its type has one; the record's size in the file
s32 record_dispatch2(RecordHeader* rec, void* payload) {
    if (RecordLoader* load = record_type_get(u16(rec->type))) load(rec, payload);
    return s32((u32(rec->size) + 0xf) & ~0xfu) + 0x20;
}

// @gow2 002b97c4  a record without a payload (its "payload" pointer is what follows the header)
s32 record_dispatch_bare2(RecordHeader* rec) { return record_dispatch2(rec, reinterpret_cast<u8*>(rec) + 0x20); }

// @gow2 002b99bc  the finished read is added to the ring, then the next one is started: at most 0x20000 bytes, a
// multiple of 0x4000 unless the file's tail is shorter, and the tail only once more than 0x3fff bytes of
// contiguous room are free
void level_file_feed2() {
    LevelLoader2& l = L();
    const bool idle = media::file_poll_read(&l.file);
    if (s32(l.pending) != 0) {
        if (!idle) return;
        ring_commit(l.scratch, l.pending);
        l.file_left = s32(l.file_left) - s32(l.pending);
        l.pending = 0;
    }
    RingBuffer* sb = l.scratch;
    const s32 left = l.file_left;
    s32 room = s32(sb->size) - s32(sb->count);
    const s32 to_end = s32(sb->size) - s32(sb->write);
    if (room > to_end) room = to_end;
    s32 n = left < room ? left : room;
    if (left > 0x3fff) {
        n = n / 0x4000 * 0x4000;
    } else if (room <= 0x3fff) {
        return;
    }
    if (n > 0x20000) n = 0x20000;
    if (n <= 0) return;
    l.pending = n;
    // (the PS3 also passes the contiguous room, which the read ignores)
    media::file_read(&l.file, sb->data.get() + s32(sb->write), u32(n));
}

// @gow2 002ba228  loads records until the time slice is used up or the ring runs dry; false once the whole file
// is loaded (it is then closed)
bool level_file_pump2() {
    LevelLoader2& l = L();
    if (u32(l.stop)) return true;
    if (l.level) {
        ObjClass* w = world_class();
        w->vt->slot_44(w);   // the level is popped while records load
    }
    ObjClass* cur = world_level2();
    const u64 deadline = ps2clock::cycles() + 0x781ec;
    RecordHeader* rec = &l.rec;
    bool done = false;
    bool starved = false;   // sticky: the ring ran dry once
    for (;;) {
        const u32 state = l.state;
        bool step = false;   // something was read: check whether the file is done
        if (state == 1 || state == 2) {
            bool reading = state == 2;
            if (state == 1 && media::file_poll_open(&l.file)) {
                const s32 size = l.file.size;
                l.file_left = size;
                l.state = 2;
                l.file_size = size;
                reading = true;
            }
            if (reading) {
                step = true;
                level_file_feed2();
                if (l.big) {
                    mem::free(l.big);
                    l.big = nullptr;
                }
                RingBuffer* sb = l.scratch;
                if (s32(sb->count) <= 0x1f) {
                    starved = true;
                } else {
                    // the header is little-endian in the file and swapped in place
                    ring_read(sb, 0x20, rec);
                    rec->type = swap16(u16(rec->type));
                    rec->flags = swap16(u16(rec->flags));
                    rec->size = swap32(u32(rec->size));
                    const u32 type = u16(rec->type);
                    const s32 padded = s32((u32(rec->size) + 0xf) & ~0xfu);
                    if (type == 0 || padded == 0) {
                        record_dispatch_bare2(rec);
                    } else if (s32(sb->count) >= padded && s32(sb->read) + padded <= s32(sb->size)) {
                        u8* p = ring_take(sb, padded);   // used in place
                        record_swap_payload2(rec, p);
                        record_dispatch2(rec, p);
                    } else {
                        l.big_left = padded;
                        if (type == 0xf || type == 0x10) {
                            l.big = nullptr;   // not kept: skipped in the ring
                            l.big_cursor = nullptr;
                        } else {
                            // gathered into a buffer of its own ("SBP_" or '~' names: from the BP heap)
                            const char first = rec->name[0];
                            u8* b;
                            if (std::strncmp(rec->name, "SBP_", 4) == 0 || first == '~')
                                b = static_cast<u8*>(mem::heap_alloc(mem::g_heaps.bp.get(), u32(padded) & ~0xfu, 0x80));
                            else
                                b = static_cast<u8*>(mem::heap_alloc_top(mem::heap_current(), u32(padded) & ~0xfu, 0x40));
                            l.big = b;
                            l.big_cursor = b;
                            rec->flags = u16(u16(rec->flags) | kRecordOwnBuffer);
                        }
                        l.state = 3;
                    }
                    ObjClass* now = world_level2();
                    if (cur != now) {
                        cur = now;
                        l.last_level = now;
                    }
                }
            }
        } else if (state == 3) {
            step = true;
            level_file_feed2();
            RingBuffer* sb = l.scratch;
            s32 n = sb->count;
            if (n == 0) {
                starved = true;
            } else {
                if (n > s32(l.big_left)) n = l.big_left;
                if (l.big_cursor) {
                    ring_read(sb, n, l.big_cursor.get());
                    l.big_cursor = l.big_cursor.get() + n;
                } else {
                    ring_skip(sb, n);
                }
                l.big_left = s32(l.big_left) - n;
                if (s32(l.big_left) == 0) {
                    if (l.big_cursor) {
                        record_swap_payload2(rec, l.big.get());
                        record_dispatch2(rec, l.big.get());
                        const u32 rf = rec->flags;
                        if ((rf & kRecordOwnBuffer) && !(rf & kRecordKeep)) {
                            if (!u32(l.stop)) {
                                mem::free(l.big);
                                l.big = nullptr;
                            }
                        } else {
                            l.big = nullptr;   // the loader took the buffer
                        }
                    }
                    l.state = 2;
                }
            }
        }
        if (step) {
            done = s32(l.file_left) <= 0 && s32(l.scratch->count) == 0 && u32(l.state) != 3 && !u32(l.stop);
        }
        if (u32(l.hold)) continue;
        if (deadline > ps2clock::cycles() && !starved && !u32(l.stop)) continue;
        break;
    }
    if (done) {
        if (l.big) {
            mem::free(l.big);
            l.big = nullptr;
        }
        media::file_close(&l.file);
        l.state = 0;
        return false;
    }
    if (l.level) level_push2(l.level);
    return true;
}

// @gow2 002ba7cc  opens the level file; the world's current level stays current while loading. With
// media::kFileSync the whole file is loaded here (false: missing or empty).
bool level_file_start2(const char* name, u32 flags) {
    LevelLoader2& l = L();
    std::strcpy(l.level_name, name);
    l.material_loaded = 0;
    l.big_cursor = nullptr;
    l.big = nullptr;
    l.level = nullptr;
    l.last_level = nullptr;
    l.pending = 0;
    l.hold = 0;
    if (ObjClass* w = world_class()) {
        l.level = ptr<ObjClass>(w->vt->slot_48(w));
        if (l.level) level_push2(l.level);
    }
    RingBuffer* sb = l.scratch;
    sb->write = 0;
    sb->count = 0;
    sb->read = 0;
    l.state = 1;
    const bool opened = media::file_open_asset(&l.file, name, flags);
    if (!(flags & media::kFileSync)) return true;
    if (!opened) {
        l.file_size = 0;
    } else {
        l.file_size = s32(l.file.size);
        if (s32(l.file_size) != 0) {
            l.file_left = s32(l.file_size);
            while (level_file_pump2()) sound_banks_service2();
            return true;
        }
    }
    media::file_close(&l.file);
    return false;
}

// @gow2 002ba148  the level file load dropped: the level stack emptied (top 16), the file closed; the world's level
// left once for the loading level (+0x1bc) and once for the last level made current (+0); the loader's state
// (material, big payload, levels, in-flight read, hold) cleared
void level_file_abort2() {
    LevelLoader2& l = L();
    level_stack_top_word() = 0x10u;
    level_begin_word() = 0u;
    media::file_close(&l.file);
    if (l.level) {
        ObjClass* w = world_class();
        w->vt->slot_44(w);
    }
    if (l.last_level) {
        ObjClass* w = world_class();
        w->vt->slot_44(w);
    }
    l.material_loaded = 0;
    l.big_cursor = nullptr;
    l.big = nullptr;
    l.level = nullptr;
    l.last_level = nullptr;
    l.pending = 0;
    l.hold = 0;
}

// @gow2 002ba9f8  GOW1 world_level_note_current 0x1ce98c with sixteen words: the first free one takes cur (all
// taken: dropped)
void level_note_current2(u8* level, u32 cur) {
    auto* w = reinterpret_cast<be<u32>*>(level + 0x50);
    for (s32 i = 0; i < 16; ++i) {
        if (u32(w[i]) == 0) {
            w[i] = cur;
            return;
        }
    }
}

// @gow2 002baab4  the level's "current" words cleared, up to the first that is already 0
void level_current_clear2(u8* level) {
    auto* w = reinterpret_cast<be<u32>*>(level + 0x50);
    for (s32 i = 0; i < 16; ++i) {
        if (u32(w[i]) == 0) return;
        w[i] = 0;
    }
}

}  // namespace gowc::engine
