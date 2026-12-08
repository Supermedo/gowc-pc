// SuperMedo God of War Collection PC - decompiled GOW2: the wind (wind2.cpp).
#pragma once
#include "gow1/engine/object.h"

namespace gowc::game {

// the wind at p (w 0) of the sources of `type` (1: also the kind-6 force objects around p)
void wind_at2(u32 type, engine::Vec4 p, engine::Vec4* out);                                          // 0x234118
// v scaled per axis (x, then y, then z) into [low, high]
engine::Vec4* wind_limit2(engine::Vec4* out, engine::Vec4 v, engine::Vec4 low, engine::Vec4 high);    // 0x233bd0

// wind sources: a new one (at most 3; its id in *id), one in force for `frames` frames, one placed (sphere at.xyz,
// radius at.w, the force)
s32 wind_source_add2(be<u32>* id);                                              // 0x233720
s32 wind_source_add_timed2(s32 frames, be<u32>* id);                            // 0x233dd4
void wind_source_set2(s32 id, engine::Vec4 at, engine::Vec4 force);             // 0x233cfc

}  // namespace gowc::game
