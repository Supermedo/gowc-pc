// SuperMedo God of War Collection PC - decompiled GOW1: class 15's model objects (0x150 bytes, built by
// model_record.cpp's model_obj_construct) and their draw (model_draw.cpp).
#pragma once
#include "gow1/engine/heap_array.h"
#include "gow1/engine/object.h"

namespace gowc::render {
struct View;
}

namespace gowc::engine {

struct ObjClass;
struct Model;

// a bounding sphere (20 bytes): an index (a tree leaf's entry, -1 in a merged node), then radius and centre.
// The model parts' sphere trees use the index as a (group, entry) pair.
struct BoundSphere {
    be<s16> index;     // 0x00
    be<u16> _2;        // 0x02 (the parts' trees: the entry in the group)
    be<f32> r;         // 0x04
    be<f32> x, y, z;   // 0x08
};
GOWC_SIZE(BoundSphere, 0x14);

// bits of ModelObj::bits_c0
constexpr u64 kModelMaskBillboard = 0x0080000000000000ull;   // the rows turned to face the camera (0x192fb0)
constexpr u64 kModelMaskScaleOnly = 0x0100000000000000ull;   // the rows replaced by the joint's scale
constexpr u64 kModelMaskAtCamera = 0x4000000000000000ull;    // drawn at the camera (no translation)
constexpr u64 kModelMaskWorld = 0x0010000000000000ull;       // the object's own world matrix, not the camera's
constexpr u64 kModelMaskFresh = 0x0040000000000000ull;       // set at the frame begin, cleared once drawn
constexpr u64 kModelMaskAlways = 0x10;                       // drawn without the view test

// a class 15 model object: the class 13 part's header, a copy of the description's model data array (the
// parts), per part a sphere, and the draw settings
struct ModelObj : WorldNode {
    be<f32> color[4];          // 0x0b0 (+0xbc: the alpha)
    be<u64> bits_c0;           // 0x0c0 kModelMask*
    be<u64> bits_c8;           // 0x0c8
    bep<HeapArray> class8;     // 0x0d0 the description's materials (class 8 objects)
    be<u32> _d4;               // 0x0d4
    be<u32> mask;              // 0x0d8 the views it is drawn in
    bep<u8> draw_state;        // 0x0dc render::model_draw_state_new
    HeapArray parts;           // 0x0e0 the model data (parts), one word each
    Vec4 light_dir;            // 0x0f8 the lights' weighted direction, w its distance term (lights_on_sphere)
    be<u32> _108;              // 0x108
    be<f32> fade_depth;        // 0x10c (description +0x6c) parts blended once nearer than this (flag 0x10)
    be<f32> max_depth;         // 0x110 the deepest depth drawn this frame (reset to minus the far plane)
    be<u32> flags;             // 0x114 description +0x50
    be<s16> lod;               // 0x118 a fixed level of detail (-1: by depth)
    be<s16> tree_slot;         // 0x11a its entry in the class's sphere tree (-1: none)
    be<u32> _11c, _120;        // 0x11c
    BoundSphere spheres[2];    // 0x124 the parts' spheres (parts without their own tree)
    be<u32> _14c;              // 0x14c 2 for "MDL_Athn01E"
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(ModelObj, bits_c0, 0xc0);
GOWC_OFFSET(ModelObj, parts, 0xe0);
GOWC_OFFSET(ModelObj, lod, 0x118);
GOWC_OFFSET(ModelObj, spheres, 0x124);
#pragma clang diagnostic pop
GOWC_SIZE(ModelObj, 0x150);

// the draw record of a model (0x54 bytes from the render server's frame scratch)
struct ModelDrawRec {
    bep<be<u32>> packet;       // 0x00 &g_006a0ff4 (the view's packet)
    be<u32> lights;            // 0x04 the lights' block (0: unlit)
    bep<Mat4> joints;          // 0x08 the skinning matrices (joints + 1, from the frame arena)
    bep<Mat4> blended;         // 0x0c the blended ones (0: none)
    Mat4 projection;           // 0x10 render::gs_draw_projection
    bep<ModelObj> obj;         // 0x50
};
GOWC_SIZE(ModelDrawRec, 0x54);

void model_obj_draw(ObjClass* c, ModelObj* o, u32 inside);   // 0x1946f8 inside: in all the view's planes
Mat4* model_matrix_fix(Mat4* m, u64 bits);                   // 0x192fb0
u32 sphere_in_view(f32 x, f32 y, f32 z, f32 r, const render::View* view);   // 0x1a21e8 0x80000000: outside
Mat4* mat4_orthonormalize(Mat4* out, const Mat4* in);        // 0x1cc4f0

// the render-node handle of a mesh cell of the object's draw state (model_draw.cpp)
u32 mesh_handle(ModelObj* o, s32 part, s32 group, s32 level, s32 entry);   // 0x18db10

// the object's material instance +0x108 (model_record.cpp)
u8* model_obj_level(ModelObj* o);                            // 0x18d850
void model_obj_material_set(ModelObj* o, u32 n);             // 0x18da14
void model_obj_material_drop(ModelObj* o);                   // 0x18d97c
void model_obj_reset_color(ModelObj* o);                     // 0x18d9e8

}  // namespace gowc::engine
