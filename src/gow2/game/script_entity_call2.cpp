// SuperMedo God of War Collection PC - decompiled GOW2: the Entity variable table's functions (GOW1
// src/gow1/game/script_start.cpp entity_vars_call 0x1efb8) and the script movie requests they make (GOW1 movie_request
// 0x1eda0 / movie_play 0x1ef44, script_requests.cpp script_movie_cancel 0x18c0c). GOW2 keeps the table's fade and
// argument words in the table itself (g_005751c0: +4.. the collected arguments, +0x24 their count, +0x28.. the fade's
// colour, +0x34 frame, +0x38 frames, +0x3c mode), the movie bytes in the script variables block (g_00570588 +0x170
// waiting, +0x171 kind, +0x172 name) and the request words as separate globals. It has 19 functions (GOW1 17):
// 8 collects its arguments, 17 hashes a name, 18 gives the only collected argument.
#include <cstdio>
#include <cstdlib>
#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/engine/name_hash.h"
#include "gow1/engine/script_vm.h"
#include "gow1/engine/util_rng.h"
#include "gow1/engine/world_level.h"
#include "gow1/platform/media.h"
#include "gow2/engine/pc_frames2.h"
#include "gow2/game/level_system2.h"
#include "engine/mem/heap.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::u8 g_00570588[0x364];       // the script variables block: +0x170 movie waiting, +0x171 its kind, +0x172 its name
extern gowc::be<gowc::u32> g_00575190;   // a waiting script call (GOW1 _dc)
extern gowc::be<gowc::u32> g_0057519c;   // the front end asked for (GOW1 req_new_game)
extern gowc::be<gowc::u32> g_005751a8;   // the movie is asked for (GOW1 movie_request)
extern gowc::be<gowc::u32> g_005751ac;   // the movie's stage (GOW1 movie_stage)
extern gowc::be<gowc::u32> g_005751bc;   // the heap the movie plays from (GOW1 movie_flags)
extern gowc::be<gowc::u32> g_005752c0;   // the level start flag (GOW1 _d8)
extern gowc::be<gowc::u32> g_005752c4;   // the script waits for the movie's end (GOW1 _e0)
extern gowc::u8 g_005751c0[];           // the Entity table: +0x7c.. the running object's three arguments
extern gowc::be<gowc::u32> g_00572178;   // the object whose code runs (GOW1 eval_obj)
extern gowc::u8 g_00543398[];            // +0x50 (GOW1 g_pandora_00505028)
extern gowc::be<gowc::f32> g_0056baec;   // the frame step
extern gowc::u8 g_005761f8[];            // the level system

}

namespace gowc::platform {
void trophy_unlock(s32 id);   // 0x148340
}

namespace gowc::game {

namespace {

u32 w32(u32 a) { return *ptr<be<u32>>(a); }
be<u32>& word(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }
char* movie_name() { return reinterpret_cast<char*>(g_00570588 + 0x172); }

struct Args {
    engine::ScriptStack* s;
    u32 pop() { return u32(s->v[--s->n]); }
    f32 popf() { return std::bit_cast<f32>(pop()); }
};
u32 bits_of(f32 f) { return std::bit_cast<u32>(f); }
s32 fctiwz(f32 x) {
    if (!(x == x)) return s32(0x80000000u);
    if (x >= 2147483648.0f) return 0x7fffffff;
    if (x <= -2147483648.0f) return s32(0x80000000u);
    return s32(x);
}
// the fade's length in frames; a fade already running keeps its progress in proportion
void fade_set_frames(u8* t, f32 seconds) {
    // PC: at an unlocked frame rate the length is in 60 Hz frames (the step taken back to a 60 Hz frame), as the
    // fade counts them (script_frame2.cpp); locked, the PS3 line
    const s32 n = fctiwz(seconds * engine::g_pc_frames2 / f32(g_0056baec));
    const s32 old = s32(u32(word(t, 0x38)));
    if (old == 0) {
        word(t, 0x34) = 0;
        word(t, 0x38) = u32(n);
        return;
    }
    word(t, 0x38) = u32(n);
    word(t, 0x34) = u32(s32(u32(n) * u32(old - s32(u32(word(t, 0x34))))) / old);
}

// class 1's default level's first instance level link (GOW1 instance_set_count's walk), raw words
u32 instance_levels_first(u32 c1) {
    const u32 base = w32(w32(c1 + 0x24) + w32(c1 + 0x44) * 12);
    const u32 k = w32(base + w32(c1 + 0xd4) * 4);
    return w32((k ? k - 4 : 0) + 0x24);
}
u32 instance_level_of_link(u32 link) { return link == 8 ? 0 : link - 0xc; }

}  // namespace

// @gow2-inline (0x1f438)  GOW1 instance_set_count: the instance levels' _70, added up
u32 instance_set_count2(engine::ObjClass* set) {
    u32 n = 0;
    for (u32 k = instance_levels_first(addr_of(set)); k; k = w32(k)) n += w32(instance_level_of_link(k) + 0x70);
    return n;
}

// @gow2 00255984  GOW1 instance_set_nth 0x15fb50: the i-th instance of class 1's default level's instance levels, in the
// pre-order of the level's tree (root +0x28, children rings at +0xb4, ring nodes +8 the instance; 0: none)
engine::Instance* instance_set_nth2(engine::ObjClass* set, u32 i) {
    u32 k = instance_levels_first(addr_of(set));
    if (!k) return nullptr;
    u32 l;
    for (;;) {
        l = instance_level_of_link(k);
        if (w32(l + 0x70) > i) break;
        i -= w32(l + 0x70);
        k = w32(k);
        if (!k) return nullptr;
    }
    struct Frame {
        u32 head, pos;
    };
    Frame stack[32];
    s32 top = -1;
    const u32 root = w32(w32(l + 0x28) + 0xb4);
    if (!root || w32(root) == root) return nullptr;
    stack[++top] = {root, w32(root)};
    for (u32 n = 0; top >= 0; ++n) {
        const u32 in = w32(stack[top].pos + 8);
        if (n == i) return ptr<engine::Instance>(in);
        const u32 kids = w32(in + 0xb4);
        if (kids && w32(kids) != kids && top < 31) {
            ++top;
            stack[top] = {kids, w32(kids)};
            continue;
        }
        stack[top].pos = w32(stack[top].pos);
        while (stack[top].pos == stack[top].head) {
            if (--top < 0) break;
            stack[top].pos = w32(stack[top].pos);
        }
    }
    return nullptr;
}

// @gow2 00148c2c  GOW1 trophy_movie 0xfe4a4: the movies that unlock a trophy
void trophy_movie2(const char* name) {
    if (sdk::strnicmp(name, "DeathAthena", 0xb) == 0) return platform::trophy_unlock(0x19);
    if (sdk::strnicmp(name, "SeparatePhoenix", 0xe) == 0) return platform::trophy_unlock(0x1a);
    if (sdk::strnicmp(name, "Translator2Death", 0xf) == 0) return platform::trophy_unlock(0x1b);
    if (sdk::strnicmp(name, "IsleHorsePull", 0xb) == 0) return platform::trophy_unlock(0xd);
    if (sdk::strnicmp(name, "Bog20TempleSlide", 0xe) == 0) platform::trophy_unlock(0xe);
}

// @gow2 00018030  GOW1 script_movie_cancel 0x18c0c: the movie request dropped (a playing movie stopped)
void script_movie_cancel2() {
    if (!media::movie_idle()) media::movie_stop();
    movie_name()[0] = 0;
    g_005751ac = 0;
    g_00570588[0x170] = 0;
    g_00570588[0x171] = 0;
    g_005751bc = 0;
    g_005751a8 = 0;
}

// @gow2 000403d8  GOW1 level_slot_post_activate 0x36b4c: level slot `slot` (when in use) gets an activate command
// (the PS3 reads the word before the slots for -1: the hero level)
void level_slot_post_activate2(s32 slot, s32 arg) {
    const u32 s = w32(addr_of(g_005761f8) + 0x454 + u32(slot) * 4);
    if (!(w32(s + 0x24) & kSlot2Loading)) return;
    level_post2(1, slot, arg, nullptr);
}

// @gow2 0001ee28  GOW1 movie_request 0x1eda0: a movie asked for by name (mode: its kind), not the one already named;
// with more than ~3.3 MB free in the Levels heap it is requested at once, else the level slot the running object's
// level is not in is activated away first
void movie_request2(const char* name, s32 mode) {
    if (name[0] == 0) return;
    if (sdk::stricmp(movie_name(), name) == 0) return;
    script_movie_cancel2();
    std::strncpy(movie_name(), name, 0x13);
    g_00570588[0x185] = 0;
    g_00570588[0x171] = u8(mode);
    LevelSystem2& ls = level_system2();
    mem::Heap* heap = ls.levels_heap.get();
    g_005751bc = addr_of(heap);
    if (std::getenv("GOWC_LVLLOG"))   // (n1 test aid: a movie that makes room by putting the other level slot away)
        std::fprintf(stderr, "[movie] request %s mode %d: Levels heap largest free %08x (needs > 0034b44f)%s\n", name, mode,
                     u32(mem::heap_largest_free(heap, 8)), s32(mem::heap_largest_free(heap, 8)) > 0x34b44f ? "" : ": the other slot put away");
    if (s32(mem::heap_largest_free(heap, 8)) > 0x34b44f) {
        g_005751a8 = 1;
        return;
    }
    engine::ObjClass* c1 = engine::obj_class_by_index(1);
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(w32(u32(g_00572178) + 0x5c))));
    const u32 here = word(lvl, 0x88);
    s32 other;
    if (addr_of(ls.levels[0]->level.get()) == here) other = 1;
    else if (addr_of(ls.levels[1]->level.get()) == here) other = 0;
    else other = -1;
    level_slot_post_activate2(other, 3);
    g_00575190 = 0;
    g_005752c0 = 0;
    *reinterpret_cast<be<s32>*>(g_00543398 + 0x50) = -1;
}

// @gow2 0001efcc  GOW1 movie_play 0x1ef44: a movie played now; `wait` 1: the script waits for its end
void movie_play2(const char* name, s32 mode, u32 wait) {
    if (name[0] != 0) movie_request2(name, mode);
    if (movie_name()[0] == 0) return;
    g_005752c4 = wait;
    trophy_movie2(movie_name());
    g_00570588[0x170] = 1;
}

// @gow2 000178e4  the variable table's collected arguments: a count popped, then count - keep values into the table's
// +4.. (the last on top goes last); the count kept at +0x24 and given back (`max` is not checked)
s32 entity_args_collect2(u8* t, s32 keep, s32 /*max*/, be<u32>* stack) {
    auto* s = reinterpret_cast<engine::ScriptStack*>(stack);
    const u32 n = u32(s->v[--s->n]);
    word(t, 0x24) = n;
    for (s32 i = s32(n) - keep; i > 0; --i) word(t, 4 + u32(i - 1) * 4) = u32(s->v[--s->n]);
    return s32(u32(word(t, 0x24)));
}

// @gow2 0001f040  GOW1 entity_vars_call 0x1efb8: the Entity table's functions (slot 0x0c), 19 of them, the arguments on
// the value stack (the last on top), the result in `out` (0 unless one is given)
void entity_vars_call2(engine::ScriptVarTable* table, u16 index, be<u32>* out, be<u32>* stack) {
    Args a{reinterpret_cast<engine::ScriptStack*>(stack)};
    auto* t = reinterpret_cast<u8*>(table);
    *out = 0;
    switch (index) {
    case 0: {   // the smaller (the second when they compare equal or unordered)
        const f32 y = a.popf();
        const u32 x = a.pop();
        *out = y > std::bit_cast<f32>(x) ? x : bits_of(y);
        return;
    }
    case 1: {   // the larger
        const f32 y = a.popf();
        const u32 x = a.pop();
        *out = y >= std::bit_cast<f32>(x) ? bits_of(y) : x;
        return;
    }
    case 2: {   // clamp(x, lo, hi)
        const u32 hi = a.pop();
        const f32 lo = a.popf();
        const f32 x = a.popf();
        const f32 m = lo < x ? x : lo;
        *out = m >= std::bit_cast<f32>(hi) ? hi : bits_of(m);
        return;
    }
    case 3: {   // a random value in [lo, hi)
        const f32 hi = a.popf();
        const f32 lo = a.popf();
        *out = bits_of(std::fma(engine::rng_next(&engine::g_rng), hi - lo, lo));
        return;
    }
    case 4:   // square root
        *out = bits_of(std::sqrt(a.popf()));
        return;
    case 5: {   // the screen fades in from a colour over a time (not while already fading in)
        const f32 time = a.popf();
        const f32 b = a.popf();
        const f32 g = a.popf();
        const f32 r = a.popf();
        if (u32(word(t, 0x3c)) == 1) return;
        *reinterpret_cast<be<f32>*>(t + 0x30) = b;
        *reinterpret_cast<be<f32>*>(t + 0x2c) = g;
        *reinterpret_cast<be<f32>*>(t + 0x28) = r;
        word(t, 0x3c) = 1;
        fade_set_frames(t, time);
        return;
    }
    case 6: {   // ... and out again (only after a fade in)
        const f32 time = a.popf();
        if (u32(word(t, 0x3c)) != 1) return;
        word(t, 0x3c) = 2;
        fade_set_frames(t, time);
        return;
    }
    case 7: {   // the instance of that name (a "go" prefix of its name skipped), else 0
        const char* name = ptr<const char>(a.pop());
        engine::ObjClass* c1 = engine::obj_class_by_index(1);
        const u32 n = instance_set_count2(c1);
        if (s32(n) <= 0) return;
        for (u32 i = 0; i < n; ++i) {
            engine::Instance* in = instance_set_nth2(c1, i);
            const char* nm = ptr<const char>(w32(addr_of(in) + 0x1c) + 8);
            if (nm[0] == 'g' && nm[1] == 'o') nm += 2;
            if (sdk::stricmp(name, nm) == 0) {
                *out = addr_of(in);
                return;
            }
        }
        return;
    }
    case 8:   // the arguments collected, one more dropped
        entity_args_collect2(t, 1, 8, stack);
        --a.s->n;
        return;
    case 9:
    case 10:
    case 11:
    case 12: {   // the running object's argument 0..2
        const u32 k = a.pop();
        if (k > 2) return;
        *out = u32(word(g_005751c0, 0x7c + k * 4));
        return;
    }
    case 13:   // a movie played (mode 0, no wait)
        movie_play2(ptr<const char>(a.pop()), 0, 0);
        return;
    case 14: {   // a movie asked for: flag 0 -> mode 2, else 0
        const s32 flag = s32(a.pop());
        const char* name = ptr<const char>(a.pop());
        movie_request2(name, flag == 0 ? 2 : 0);
        return;
    }
    case 15:   // back to the game's start
        g_0057519c = 1;
        return;
    case 16: {   // a movie asked for with a mode
        const s32 mode = s32(a.pop());
        const char* name = ptr<const char>(a.pop());
        movie_request2(name, mode);
        return;
    }
    case 17:   // a name's hash
        *out = engine::name_hash(ptr<const char>(a.pop()), 0);
        return;
    case 18:   // the arguments collected: the only one, else -1
        entity_args_collect2(t, 0, 8, stack);
        *out = u32(word(t, 0x24)) == 1 ? u32(word(t, 4)) : 0xffffffffu;
        return;
    default:
        return;
    }
}

}  // namespace gowc::game
