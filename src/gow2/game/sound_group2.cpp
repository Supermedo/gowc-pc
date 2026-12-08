// SuperMedo God of War Collection PC - decompiled GOW2: the sound group handle (new in GOW2; sound_group_init2 in
// game_systems2.cpp spawns it). Its first run makes the group (0x11c bytes): 16 bus slots {level, value} at +0, their
// targets of this fade at +0x80, the time in (+0x100), the definition being faded to (+0x104), the state (+0x108: 0
// idle, 1 fading in, 2 held, 3 fading out), the mix base (+0x110) and value (+0x114), a class-26 object (+0x10c) and
// the handle (+0x118). SCR_SoundGroupMod's run (0x13f1bc) starts the fades.
#include <cstring>
#include <initializer_list>

#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::u8 g_0058ddd8[8];   // +0 the group being faded (cleared when a fade out ends), +4 the group
extern gowc::be<gowc::f32> g_0056baec;   // the frame's step in seconds
}

namespace gowc::engine {
void c26_def_init_empty2(void* d);   // 0x2a45d0 (src/gow2/engine/c26_server2.cpp)
}

namespace gowc::snd {
void sound_buses_set(s32 mask, f32 level, s32 v);   // 0x2a336c (src/gow2/sound/sound_set.cpp)
}
namespace gowc::engine {
u32 hashed_sound_find2(u32 hash);                 // 0x2a935c (c26_server2.cpp)
void c26_obj_play2(void* emitter, u32 sound);     // 0x2a3f68 (c26_server2.cpp)
}
namespace gowc::fx {
void spring_nop();   // 0x521468's code (src/engine/fx/spring_nop.cpp)
}

namespace gowc::game {

f32 ease_hermite2(f32 t, f32 a, f32 b);   // 0x25b6d0 (camera_object2.cpp)

namespace {

be<u32>& w32(u8* p, u32 off) { return *reinterpret_cast<be<u32>*>(p + off); }
be<s32>& s32at(u8* p, u32 off) { return *reinterpret_cast<be<s32>*>(p + off); }
be<f32>& f32at(u8* p, u32 off) { return *reinterpret_cast<be<f32>*>(p + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

engine::ObjClass* class_of_hdr(u32 o) {
    return engine::obj_class_by_index(u16(*reinterpret_cast<be<u16>*>(p8(o) + 2)));
}

void obj_deactivate(u32 o) {
    engine::ObjClass* c = class_of_hdr(o);
    c->vt->deactivate(c, ptr<engine::ObjHdr>(o));
}

void obj_activate(u32 o) {
    engine::ObjClass* c = class_of_hdr(o);
    c->vt->activate(c, ptr<engine::ObjHdr>(o));
}

// @gow2 0013f22c @gow2 0013f310  the group made: kept at 0x58dddc, its handle (+0x118), idle; a class-26 object made from an empty
// definition (its flags 0x200) at +0x10c; then the handle itself is put to sleep
void sound_group_construct2(u8* g, u8* handle) {
    w32(g_0058ddd8, 4) = addr_of(g);
    w32(g, 0x118) = addr_of(handle);
    w32(g, 0x108) = 0u;
    w32(g, 0x104) = 0u;
    u8 def[0x58];
    engine::c26_def_init_empty2(def);
    auto& flags = *reinterpret_cast<be<u16>*>(def + 0x46);
    flags = u16(flags) | 0x200;
    engine::ObjClass* m = engine::obj_class_by_index(u16(*reinterpret_cast<be<u16>*>(def + 2)));
    w32(g, 0x10c) = addr_of(m->vt->create(m, reinterpret_cast<engine::ObjDef*>(def)));
    obj_deactivate(w32(g, 0x118));
}

// @gow2 0013f4ec  the group's frame: the time runs on; fading in (1) the share k follows the definition's ease (+0x1c
// length, +0x20 / +0x24 slopes) and ends held (2, k 1); fading out (3) k is 1 less its ease (+0x28, +0x2c / +0x30)
// and at the end every bus goes back to 1 / 0, both objects sleep and 0x58ddd8 is cleared; idle (0) nothing. Each of
// the definition's entries (+0x18: a count in the low 12 bits, the entries' offset in the top 20; 12 bytes each: +0
// a bus mask, +4 a level, +8 a value) moves its buses' targets k of the way from the slots; the mix value goes k of
// the way to 0x400 and every bus is set to its target
void sound_group_frame2(u8* g) {
    const f32 t = f32(f32at(g, 0x100)) + f32(g_0056baec);
    f32at(g, 0x100) = t;
    const u32 st = w32(g, 0x108);
    f32 k = 1.0f;
    u8* def = p8(w32(g, 0x104));
    if (st == 1) {
        if (t > f32(f32at(def, 0x1c))) {
            w32(g, 0x108) = 2u;
        } else {
            k = ease_hermite2(t / f32(f32at(def, 0x1c)), f32at(def, 0x20), f32at(def, 0x24));
        }
    } else if (st == 3) {
        if (t > f32(f32at(def, 0x28))) {
            w32(g, 0x108) = 0u;
            snd::sound_buses_set(-1, 1.0f, 0);
            w32(g, 0x110) = 0x400u;
            for (u32 j = 0; j < 16; ++j) {
                f32at(g, j * 8) = 1.0f;
                w32(g, j * 8 + 4) = 0u;
            }
            obj_deactivate(w32(g, 0x10c));
            obj_deactivate(w32(g, 0x118));
            w32(g_0058ddd8, 0) = 0u;
            return;
        }
        k = 1.0f - ease_hermite2(t / f32(f32at(def, 0x28)), f32at(def, 0x2c), f32at(def, 0x30));
    } else if (st == 0) {
        return;
    }
    def = p8(w32(g, 0x104));
    const u32 head = w32(def, 0x18);
    const s32 n = s32(head & 0xfff);
    for (s32 i = 0; i < n; ++i) {
        u8* list = p8(w32(g, 0x104)) + 0x18;
        const u32 word = w32(list, 0);
        u8* base = word ? list + (s32(word) >> 12) : nullptr;
        u8* e = base + i * 0xc;
        const u16 mask = *reinterpret_cast<be<u16>*>(e);
        const f32 level = f32at(e, 4);
        const s32 value = s16(*reinterpret_cast<be<s16>*>(e + 8));
        for (u32 j = 0; j < 16; ++j) {
            if (!((mask >> j) & 1)) continue;
            u8* slot = g + j * 8;
            const f32 l0 = f32at(slot, 0);
            const s32 v0 = s32at(slot, 4);
            f32at(slot, 0x80) = k * (level - l0) + l0;
            s32at(slot, 0x84) = v0 + s32(k * f32(value - v0));
        }
    }
    const s32 mb = s32at(g, 0x110);
    const s32 mix = mb + s32(k * f32(0x400 - mb));
    s32at(g, 0x114) = mix;
    w32(p8(w32(g, 0x10c)), 0x98) = u32(mix);   // 0x2a3674: the class-26 object's +0x98
    for (u32 j = 0; j < 16; ++j)
        snd::sound_buses_set(s32(1u << j), f32at(g, 0x80 + j * 8), s32at(g, 0x84 + j * 8));
}

// @gow2 003b6c00  the handle let go: the group freed
void sound_group_handle_release2(u8* o) {
    if (const u32 g = w32(o, 0x50)) mem::free_checked(p8(g));
    w32(o, 0x50) = 0u;
}

// @gow2 003b6c48
void sound_group_handle_tick2(u8* o) { sound_group_frame2(p8(w32(o, 0x50))); }

}  // namespace

// @gow2 003b6c54  the sound group handle's first run: the group made (0x11c bytes); once the handle is awake (+4 bit
// 2) and its instance is not asleep (+4 bit 0), the run becomes 0x3b6c48 and the group's first frame runs (unless the
// handle's delay is negative)
void sound_group_handle_run2(u8* o) {
    if (!w32(o, 0x50)) {
        void* g = mem::alloc(0x11c);
        sound_group_construct2(static_cast<u8*>(g), o);
        w32(o, 0x50) = addr_of(g);
    }
    w32(o, 0x48) = u32(reinterpret_cast<uintptr_t>(&sound_group_handle_release2));
    if (!(u16(*reinterpret_cast<be<u16>*>(o + 4)) & 4)) return;
    if (const u32 in = w32(o, 0x18))
        if (u16(*reinterpret_cast<be<u16>*>(p8(in) + 4)) & 1) return;
    w32(o, 0x3c) = u32(reinterpret_cast<uintptr_t>(&sound_group_handle_tick2));
    if (s16(*reinterpret_cast<be<s16>*>(o + 0x2a)) < 0) return;
    sound_group_frame2(p8(w32(o, 0x50)));
}

// @gow2 0013f3f4  the group's fade stopped (a save restored): 0x58ddd8 and the state cleared, the handle (+0x118) and
// the class-26 object (+0x10c) put to sleep when awake (+4 flag 4), every bus back to 1
void sound_group_stop2() {
    w32(g_0058ddd8, 0) = 0u;
    u8* g = p8(w32(g_0058ddd8, 4));
    w32(g, 0x108) = 0u;
    for (u32 off : {0x118u, 0x10cu}) {
        const u32 o = w32(g, off);
        if (u16(*reinterpret_cast<be<u16>*>(p8(o) + 4)) & 4) obj_deactivate(o);
    }
    snd::sound_buses_set(-1, 1.0f, 0);
}

// ---- SCR_SoundGroupMod (its object's +0x6c: the group definition to fade to)

namespace {

// @gow2 0013f028  a fade to the object's definition (+0x6c) started (0: it has none): the time restarts; while another
// fade runs (0x58ddd8 set) the slots and the mix base start from where its targets are now, else everything starts
// from 1 / 0 (mix base 0x400), both objects (+0x10c, +0x118) wake and the definition's sound (+0x14, a hash) plays on
// the class-26 object; then fading in (1) and this object is the one fading. Checked against the asm.
bool sound_group_start2(u8* g, u8* o) {
    const u32 def = w32(o, 0x6c);
    w32(g, 0x104) = def;
    if (!def) return false;
    w32(g, 0x100) = 0u;
    if (w32(g_0058ddd8, 0) != 0) {
        for (u32 j = 0; j < 16; ++j) {
            f32at(g, j * 8) = f32(f32at(g, 0x80 + j * 8));
            w32(g, j * 8 + 4) = u32(w32(g, 0x84 + j * 8));
        }
        w32(g, 0x110) = u32(w32(g, 0x114));
    } else {
        w32(g, 0x110) = 0x400u;
        for (u32 j = 0; j < 16; ++j) {
            w32(g, 0x84 + j * 8) = 0u;
            f32at(g, j * 8) = 1.0f;
            f32at(g, 0x80 + j * 8) = 1.0f;
            w32(g, j * 8 + 4) = 0u;
        }
        obj_activate(w32(g, 0x10c));
        obj_activate(w32(g, 0x118));
        if (const u32 hash = w32(p8(w32(g, 0x104)), 0x14))
            if (const u32 snd = engine::hashed_sound_find2(hash)) engine::c26_obj_play2(p8(w32(g, 0x10c)), snd);
    }
    w32(g, 0x108) = 1u;
    w32(g_0058ddd8, 0) = addr_of(o);
    return true;
}

// @gow2 0013ee9c  the fade out started, when `o` is the object fading: mix base 0, fading out (3), the time restarted,
// the slots back to 1 / 0. Checked against the asm.
void sound_group_end2(u8* g, u8* o) {
    if (w32(g_0058ddd8, 0) != addr_of(o)) return;
    w32(g, 0x110) = 0u;
    w32(g, 0x108) = 3u;
    w32(g, 0x100) = 0u;
    for (u32 j = 0; j < 16; ++j) {
        w32(g, j * 8 + 4) = 0u;
        f32at(g, j * 8) = 1.0f;
    }
}

// @gow2 0013eefc  SCR_SoundGroupMod's release: the group (0x58dddc) fades out if this object was fading it
void sound_group_mod_release2(u8* o) { sound_group_end2(p8(w32(g_0058ddd8, 4)), o); }

}  // namespace

// @gow2 0013f1bc  SCR_SoundGroupMod's run: the fade started (then the run is the nop and the release 0x13eefc), or
// with no definition the object's delay set to -1 (it never runs again). Checked against the asm.
void sound_group_mod_run2(u8* o) {
    if (sound_group_start2(p8(w32(g_0058ddd8, 4)), o)) {
        w32(o, 0x3c) = u32(reinterpret_cast<uintptr_t>(&fx::spring_nop));
        w32(o, 0x48) = u32(reinterpret_cast<uintptr_t>(&sound_group_mod_release2));
        return;
    }
    *reinterpret_cast<be<s16>*>(o + 0x2a) = -1;
}

}  // namespace gowc::game
