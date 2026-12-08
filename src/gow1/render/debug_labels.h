// SuperMedo God of War Collection PC - decompiled GOW1: the debug drawer's 3D text labels
// (a vector at +0x40 of the drawer; model_instance_b.cpp adds, ages and draws them).
#pragma once
#include "gowc/types.h"
#include "sdk/ps3std/string.h"
#include "sdk/ps3std/vector.h"

namespace gowc::render {

// a label: its text, point, size, colour and frames left (copied and assigned member by member)
struct DebugLabel {
    ps3std::string text;   // 0x00
    be<f32> pos[3];        // 0x1c
    be<f32> size;          // 0x28
    be<u32> color;         // 0x2c
    be<u32> _30;           // 0x30
    be<s32> ttl;           // 0x34 frames left
};
static_assert(sizeof(DebugLabel) == 0x38);

// vector<DebugLabel>::_Insert_n(where, count, val)
void label_vec_insert_n(ps3std::vector<DebugLabel>* v, DebugLabel* where, u32 count, const DebugLabel* val);   // 0x3c8318

}  // namespace gowc::render
