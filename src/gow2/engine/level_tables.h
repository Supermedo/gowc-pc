// SuperMedo God of War Collection PC - decompiled GOW2: level-set helpers other GOW2 files use (level_tables.cpp).
#pragma once
#include "gow1/engine/object.h"

namespace gowc::engine {

ObjHdr* level_base_make_def2(ObjClass*, void* level, const ObjDef* def);   // 0x39d4a0
// as the class tables' slot 0x28
#define GOWC_LEVEL_MAKE_DEF2 reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(::gowc::engine::level_base_make_def2)

}  // namespace gowc::engine
