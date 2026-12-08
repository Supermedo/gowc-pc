// SuperMedo God of War Collection PC - decompiled GOW1: class 39's level objects, drawn through a VU batch
// with the "MAT_stencil" material (a stencil volume). The level record is a packed record set; each of its
// parts counts two kinds of element (+0x1a and +0x1c), and the first count, three per element, is split over
// batches of at most about 244 records.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/engine/heap_array.h"

namespace gowc::render {
struct VuBatch;
struct VuBatchInfo;
}

namespace gowc::engine {

struct ModelObj;

// the object (0x148 bytes): the render part prefix of C13Part (c13_part_base), then its own fields
struct StencilVolume : WorldNode {
    be<f32> color[4];                   // 0xb0
    be<u64> bits_c0;                    // 0xc0
    be<u64> bits_c8;                    // 0xc8
    bep<void> class8;                   // 0xd0 (the PS3's points at a destroyed stack array; see the .cpp)
    be<u32> sounds;                     // 0xd4
    be<u32> mask;                       // 0xd8
    be<f32> base[4];                    // 0xdc (1, 0, 0, 0)
    be<f32> sphere[4];                  // 0xec the shadow's centre and size this frame (0: not drawn)
    be<f32> far[4];                     // 0xfc the owner's sphere pushed 1000 radii along the light
    bep<render::VuBatch> batch;         // 0x10c the class 28 batch (stencil_volume_batch)
    bep<render::VuBatchInfo> info;      // 0x110 its definition (the batch's +0x1c)
    be<s32> per_batch;                  // 0x114 records per batch
    be<s32> batches;                    // 0x118
    be<u32> rec_qword;                  // 0x11c qwords filled in the record being built
    be<s32> rec;                        // 0x120 the record being built
    be<u32> _124;                       // 0x124 0 each frame
    be<f32> fade;                       // 0x128 1 (lit: the light's reach over the size, then the far fade)
    be<u32> lit;                        // 0x12c 0: no light direction on the owner's model
    be<f32> _130;                       // 0x130 g_006a24d4[1] (16 once the level sets are made)
    bep<ModelObj> model;                // 0x134 the owner's class 15 object it shadows (found at the first frame)
    be<u32> _138;                       // 0x138 2 (bit 0 cleared when the shape test misses; bit 1: far 0x6a24dc)
    be<u32> mode;                       // 0x13c 0 / 2: a blob along the light, 1 / 2: the shape test 0x19e364
    be<f32> _140;                       // 0x140 2.4
    be<f32> _144;                       // 0x144 1.6
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(StencilVolume, base, 0xdc);
GOWC_OFFSET(StencilVolume, batch, 0x10c);
GOWC_OFFSET(StencilVolume, _144, 0x144);
#pragma clang diagnostic pop
GOWC_SIZE(StencilVolume, 0x148);

// the definition class 28 makes a batch from (0x38 bytes): the VuBatchInfo fields around a class8 array
struct StencilBatchDef {
    ObjDef def;              // 0x00 id 0x1c (class 28; GOW2 0x17), +8 the info flags 0x31, +0xc head code 5
    be<u32> head_field;      // 0x10 0x44
    HeapArray class8;        // 0x14 one entry: the "MAT_stencil" definition
    be<u32> _2c;             // 0x2c 0x10
    be<s32> block_qwords;    // 0x30 the volume's records per batch
    be<s32> records;         // 0x34 its batches
};
GOWC_SIZE(StencilBatchDef, 0x38);

void stencil_volume_counts(const u8* def, be<s32>* first, be<s32>* second);         // 0x19d060
render::VuBatch* stencil_volume_batch(StencilVolume* v, s32 per_batch, s32 batches);  // 0x19d15c
void stencil_volume_construct(StencilVolume* v, const ObjDef* def);                 // 0x19d474
void stencil_volume_destruct(StencilVolume* v);                                     // 0x19d79c
f32 stencil_volume_far(const StencilVolume* v);                                     // 0x19d0d8
void stencil_volume_base(be<f32>* out, const StencilVolume* v);                     // 0x19d0fc
void stencil_volume_frame(StencilVolume* v);                                        // 0x19e660
void c27_frame_begin(ObjClass* c);                                                  // 0x19ed60 the render frame's start
void c27_update_all(ObjClass* c);                                                   // 0x19ef9c the render frame's draw

// class 39's server slots
ObjHdr* c27_record_load(ObjClass* c, void* record, void* payload);   // 0x19ee1c slot 0x28
ObjHdr* c27_alloc(ObjClass* c, const ObjDef* def);                   // 0x38d544 slot 0x4c
void c27_free(ObjClass* c, ObjHdr* o);                               // 0x38d4fc slot 0x54
void c27_destroy(ObjClass* c, ObjHdr* o);                            // 0x19d908 slot 0x24
bool c27_can_deactivate(ObjClass* c, ObjHdr* o);                     // 0x19d854 slot 0x60
bool c27_can_activate(ObjClass* c, ObjHdr* o);                       // 0x19d8f4 slot 0x64

// class 28's (VU batches)
ObjHdr* c1c_alloc(ObjClass* c, const ObjDef* def);                   // 0x1de440 slot 0x4c
void c1c_free(ObjClass* c, ObjHdr* o);                               // 0x1de3f8 slot 0x54

}  // namespace gowc::engine
