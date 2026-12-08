// SuperMedo God of War Collection PC - decompiled GOW1: class 19's particle systems. C13Obj is the level
// definition (0x7c bytes, built by c13_record.cpp); C13Part is one live particle system (0x188 bytes) that
// owns a chain of particle blocks (particle/particle_writer.h) the emitters write new particles into.
#pragma once
#include "gowc/game.h"
#include "gowc/types.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

struct C13Obj {
    ObjDef def;            // 0x00
    HeapArray class8;      // 0x10
    char name[0x18];       // 0x28
    be<u32> _40;           // 0x40 payload +0x6c: most particles alive at once (< 0: no limit)
    be<f32> _44;           // 0x44 payload +0x70
    be<u32> _48;           // 0x48 payload +0x74
    be<f32> fade_near;     // 0x4c payload +0x78: camera distance where the fade-out starts (< 0: no fade)
    be<f32> fade_far;      // 0x50 payload +0x7c: where it ends
    be<u32> flags;         // 0x54 payload +0x80 (0x10/0x20: keep the world rotation/translation, 0x8000:
                           //      a wrapper, 0x10000: emitters add the motion velocity)
    be<u32> pos_count;     // 0x58 random numbers drawn per particle (the halfword blocks > 0)
    be<u32> _5c;           // 0x5c payload +0x8c  (the particle format, copied to C13Part +0x148)
    be<u32> _60;           // 0x60 payload +0x90
    be<u32> _64;           // 0x64 payload +0x94
    be<u32> extra;         // 0x68 n84*0x10 + copy[+8] + 0x90
    bep<u8> data;          // 0x6c payload +0x98 copy
    bep<void> level;       // 0x70 world's current level
    be<u32> _74;           // 0x74
    be<f32> scale;         // 0x78
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C13Obj, class8, 0x10);
GOWC_OFFSET(C13Obj, name, 0x28);
GOWC_OFFSET(C13Obj, fade_near, 0x4c);
GOWC_OFFSET(C13Obj, data, 0x6c);
GOWC_OFFSET(C13Obj, scale, 0x78);
#pragma clang diagnostic pop
GOWC_SIZE(C13Obj, 0x7c);

struct C13Part;
// a function a particle system's frame calls (the PS3 field holds a function descriptor's address)
struct C13PartFrameFn {
    void (*fn)(f32 step, u32 arg, C13Part* part);   // step: the frame's, or 0 when the system did not age
};

// a live class-19 particle system (0x188 bytes): WorldNode, a colour, bitfields, a 4x4, then shape counts
struct C13Part : WorldNode {
    be<f32> color[4];          // 0xb0
    be<u64> bits_c0;           // 0xc0
    be<u64> bits_c8;           // 0xc8
    bep<void> class8;          // 0xd0 the definition's HeapArray
    be<u32> sounds;            // 0xd4 current world level +0x4c
    be<u32> mask;              // 0xd8
    Mat4 mtx;                  // 0xdc identity; the emitters keep the inverse of the world matrix here
    be<f32> _11c, _120, _124;  // 0x11c the world translation before the last rebuild (part_update_world)
    be<u32> _128;              // 0x128 definition +0x48
    be<f32> rand[4];           // 0x12c the random seed of the next block (copy of g_006d0a2c before the stir)
    be<u32> _13c;              // 0x13c
    be<u64> _140;              // 0x140 the world stamp mtx was inverted at
    be<u32> _148, _14c, _150;  // 0x148 definition +0x5c, +0x60, +0x64: the particle format (12 bytes:
                               //       [0..8] field codes, [9]/[10] qwords per particle in streams 0/1,
                               //       [0xb] bit 0: stream 1 is copied after each batch)
    be<u32> block_qwords;      // 0x154 qwords of stream 1 per block (block_records * format[10])
    be<u32> _158;              // 0x158 g_006d0a24 at the last render frame (which stream-1 copy is current)
    be<s32> max_count;         // 0x15c definition +0x40: particles this system may emit (< 0: no limit)
    be<s32> emitted;           // 0x160 particles emitted so far
    be<u32> _164;              // 0x164 extra/16 + 0x16
    be<f32> _168;              // 0x168 definition +0x44 (copied to every new block's +0x24)
    be<s32> block_records;     // 0x16c particles per block
    be<u32> mode;              // 0x170
    bep<ObjClass> mgr;         // 0x174
    be<u32> block_tail;        // 0x178 the block being filled
    be<u32> block_head;        // 0x17c
    bep<const C13PartFrameFn> frame_fn;   // 0x180 replaces the render frame's block work (null: none)
    be<u32> frame_arg;         // 0x184 its first argument
#if GOWC_GAME == 2
    be<u16> _188;              // 0x188 GOW2 only: 0 at construction (0x28da64)
    be<u16> _18a;              // 0x18a
    u8 _18c[4];
#endif
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C13Part, color, 0xb0);
GOWC_OFFSET(C13Part, mtx, 0xdc);
GOWC_OFFSET(C13Part, rand, 0x12c);
GOWC_OFFSET(C13Part, _148, 0x148);
GOWC_OFFSET(C13Part, max_count, 0x15c);
GOWC_OFFSET(C13Part, mgr, 0x174);
GOWC_OFFSET(C13Part, block_head, 0x17c);
#pragma clang diagnostic pop
GOWC_SIZE(C13Part, GOWC_PICK(0x188, 0x190));

inline const C13Obj* c13_def(const C13Part* p) { return reinterpret_cast<const C13Obj*>(p->def.get()); }
inline const u8* c13_format(const C13Part* p) { return reinterpret_cast<const u8*>(&p->_148); }

void c13_part_mask(C13Part* o, u32 bits);              // 0x186f4c
void c13_part_set_alpha(C13Part* o, f32 alpha);        // 0x186ed8
void c13_part_init_class8(C13Part* o);                 // 0x1871e0
void c13_part_reset_colours(C13Part* o);               // 0x187100
void c13_part_set_layer_mode(C13Part* o, s32 mode);    // 0x186fb0
void c13_part_free_node(ObjClass* mgr, u8* node);      // 0x197520
void c13_part_release(void* part);                     // 0x1959dc
void c13_block_return(ObjClass* mgr, u8* block);       // 0x19776c c13_frame.cpp
void c13_part_base(C13Part* o, const ObjDef* def, void* class8);   // 0x1872fc the render part prefix
void c13_seed_take(be<f32>* out);   // a new system's seed; the shared seed stirred (src/engine/engine/c13_finish.cpp)

}  // namespace gowc::engine
