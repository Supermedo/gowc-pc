// SuperMedo God of War Collection PC - decompiled GOW1: class 30's trail object (factory 0x4d75d0, 0x178 bytes,
// vtable 0x4d49e0): a ribbon of points that follows its node (the blades' swing trails, MAT_trail1 /
// MAT_swordtrail). It keeps the node's motion, a ring of the last point sets, and a class-28 VU batch whose
// records hold the ribbon's vertices.
#pragma once
#include "gowc/types.h"
#include "gowc/game.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/object.h"
#include "gow1/particle/emitter_motion.h"

namespace gowc::render {
struct VuBatch;
}

namespace gowc::engine {

struct C30ObjVt;

// the trail's definition (class 30 payload kind 0x64, c30_obj_64_construct / trail_def_build)
struct TrailDef {
    ObjDef def;            // 0x00
    be<u32> src_04;        // 0x10 payload +4
    be<f32> life;          // 0x14 seconds a point stays (0.32 by default)
    be<s32> points;        // 0x18 points across the ribbon
    be<u32> flags;         // 0x1c bit 0: two colours a vertex; bit 1 (set by the trail): a textured material
    bep<be<f32>> shape;    // 0x20 points * vec4 (x16), sampled from a named curve
    Mat4 local;            // 0x24 identity
};
GOWC_SIZE(TrailDef, 0x64);

// the shape's last three point sets (each `count` vec4s; [0] the oldest, [2] the newest) and the quadratic
// through them: p(u) = sets[0] + u * lin + u^2 * quad, u = 0, 1, 2 at the three sets
struct TrailRing {
    bep<be<f32>> sets[3];  // 0x00
    bep<be<f32>> quad;     // 0x0c
    bep<be<f32>> lin;      // 0x10
    be<s32> count;         // 0x14
    be<u32> empty;         // 0x18 1 after a clear: the next push fills all three sets
};
GOWC_SIZE(TrailRing, 0x1c);

// the definition class 28 makes the trail's batch from (0x38 bytes): VuBatchInfo fields around a class8 array
struct TrailBatchDef {
    ObjDef def;            // 0x00 id 0x1c (class 28); +8 the info flags, +0xc the second head code
    be<u32> head_field;    // 0x10
    HeapArray class8;      // 0x14 one entry: the material
    be<u32> _2c;           // 0x2c 0x10 per UNPACK block
    be<s32> block_qwords;  // 0x30 qwords of each record's block
    be<s32> records;       // 0x34
};
GOWC_SIZE(TrailBatchDef, 0x38);

// GOW2's trail (0x180 bytes, factory 0x517ce0, vtable 0x5156d8; src/gow2/engine/trail2.cpp) has no type-list /
// definition words, word-sized emitting / joined flags, a word after the colour and one (-1) before the ages.
// Offsets: GOW1 first, GOW2 in brackets (the same code reading both: work/b68_imm.py 0x14a700 0x23d7ec etc.).
struct Trail {
    bep<const C30ObjVt> vt;         // 0x000
    u8 _04[4];
    Node node;                      // 0x008
#if GOWC_GAME == 1
    be<u32> list;                   // 0x078 the owner's type list
    be<u32> src_04;                 // 0x07c definition +0x10
#endif
    particle::EmitterMotion motion; // 0x080 [0x078]
    TrailRing ring;                 // 0x114 [0x10c]
    be<s32> row_qwords;             // 0x130 [0x128] 2 * points: a row is one segment (two vertices a point)
    be<s32> records;                // 0x134 [0x12c] the batch's records
    be<s32> rows;                   // 0x138 [0x130] records * per_record: the ring of rows
    be<s32> per_record;             // 0x13c [0x134] rows one record holds
    be<s32> slot;                   // 0x140 [0x138] a batch slot whose rows the next frame empties (-1: none)
    be<f32> clock;                  // 0x144 [0x13c] seconds since construction
    be<u32> flags;                  // 0x148 [0x140] definition +0x1c (| 2 with a textured material)
#if GOWC_GAME == 1
    u8 emitting;                    // 0x14c 1: a row is added every frame
    u8 joined;                      // 0x14d the last frame added a row (0: the next row starts a new strip)
    u8 _14e[2];
#else
    be<u32> emitting;               //       [0x144]
    be<u32> joined;                 //       [0x148]
#endif
    be<f32> color[4];               // 0x150 [0x14c] 1, 1, 1, 1 (GOW2: the definition's +0x64..)
#if GOWC_GAME == 2
    be<u32> _15c;                   //       [0x15c]
#endif
    be<s32> head[2];                // 0x160 per batch slot: the oldest live row
    be<s32> tail[2];                // 0x168 per batch slot: the next row written
#if GOWC_GAME == 2
    be<s32> _170;                   //       [0x170] -1 (reset)
#endif
    bep<be<f32>> ages;              // 0x170 [0x174] per row: the clock when it was written
    bep<render::VuBatch> batch;     // 0x174 [0x178]
#if GOWC_GAME == 2
    u8 _17c[4];
#endif
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Trail, node, 0x8);
GOWC_OFFSET(Trail, motion, GOWC_PICK(0x80, 0x78));
GOWC_OFFSET(Trail, ring, GOWC_PICK(0x114, 0x10c));
GOWC_OFFSET(Trail, row_qwords, GOWC_PICK(0x130, 0x128));
GOWC_OFFSET(Trail, records, GOWC_PICK(0x134, 0x12c));
GOWC_OFFSET(Trail, rows, GOWC_PICK(0x138, 0x130));
GOWC_OFFSET(Trail, per_record, GOWC_PICK(0x13c, 0x134));
GOWC_OFFSET(Trail, slot, GOWC_PICK(0x140, 0x138));
GOWC_OFFSET(Trail, clock, GOWC_PICK(0x144, 0x13c));
GOWC_OFFSET(Trail, flags, GOWC_PICK(0x148, 0x140));
GOWC_OFFSET(Trail, emitting, GOWC_PICK(0x14c, 0x144));
GOWC_OFFSET(Trail, joined, GOWC_PICK(0x14d, 0x148));
GOWC_OFFSET(Trail, color, GOWC_PICK(0x150, 0x14c));
GOWC_OFFSET(Trail, head, 0x160);
GOWC_OFFSET(Trail, tail, 0x168);
GOWC_OFFSET(Trail, ages, GOWC_PICK(0x170, 0x174));
GOWC_OFFSET(Trail, batch, GOWC_PICK(0x174, 0x178));
#pragma clang diagnostic pop
GOWC_SIZE(Trail, GOWC_PICK(0x178, 0x180));

void trail_ring_clear(TrailRing* r);               // 0x14ba44
void trail_ring_free(TrailRing* r);                // 0x14bab0
void trail_ring_init(TrailRing* r, s32 count);     // 0x14bbe8
void trail_ring_latest(const TrailRing* r, be<f32>* out);       // 0x14bd40 the newest set
void trail_ring_push(TrailRing* r, const be<f32>* pts);         // 0x14bd98
void trail_ring_eval(f32 u, const TrailRing* r, be<f32>* out);  // 0x14be8c the curve at 1 + u
void trail_ring_fit(TrailRing* r);                              // 0x14cd38
void trail_construct(Trail* t, const TrailDef* def);   // 0x14a160 / 0x14a9d8
void trail_reset(Trail* t);                        // 0x149808 the ribbon emptied (GOW2 0x23bff0)
void trail_on_activate(u8* o);                     // 0x149d44 slot 8 (src/engine/engine/trail_slots.cpp)
void trail_on_deactivate(u8* o);                   // 0x14a0e8 slot 0xc
void trail_dtor(u8* o);                            // 0x14af78
void trail_destroy(u8* o);                         // 0x14a860
void trail_set_color(Trail* t, f32 r, f32 g, f32 b, f32 a);   // 0x149768
// the rows (src/engine/engine/trail_rows.cpp)
void trail_clear_row(Trail* t, s32 row);           // 0x14b350 / GOW2 0x23bf18
bool trail_sync_slot(Trail* t, s32 kind);          // 0x14b0d8 / GOW2 0x23df78
void trail_emit(Trail* t, const Mat4* m, f32 time);   // 0x14b408 / GOW2 0x23d94c
// a frame: the other slot's new rows copied, the motion and shape advanced, rows emitted (sub-stepped along
// the motion when it moved fast), old rows expired, the ages written into the colour / uv blocks
void trail_frame(Trail* t);                        // 0x381f5c
void* trail_alloc(void* factory, const ObjDef* def);   // 0x3a20f4 factory 0x4d75d0's slot 1

}  // namespace gowc::engine
