// SuperMedo God of War Collection PC - decompiled GOW1: two default levels' constructors from a definition
//. Their only callers, the sets' slot 0x58 makers (0x197f44, 0x181bfc), are decompiled with
// the construction inlined (level_sets.cpp's c13_make_default / c21_make_default through make_default_level).
#include "gow1/engine/level_set.h"

namespace gowc::engine {

struct LevelDef;
void level_base_construct(LevelClass* l, const LevelDef* d);   // level_sets.cpp (the level base 0x4d16f8 / 0x4d1680)
extern const ObjClassVt g_c13_level_vt;                        // level_sets.cpp 0x4d5d30
extern const ObjClassVt g_c21_level_vt;                        // level_sets.cpp 0x4d5388

// @gow1 00197e60 @gow2 0028eb20 @gow1 0019761c @gow2 0028df8c  a class 0x13 level: the level base from `d`, then (over the render level 0x4d5648) 0x4d5d30
void c13_level_construct(LevelClass* l, const LevelDef* d) {
    level_base_construct(l, d);
    l->vt = &g_c13_level_vt;
}

// @gow1 00181b18 @gow2 00276e24 @gow1 0017b794 @gow2 00270c04  a class 0x21 level: the same with 0x4d5388
void c21_level_construct(LevelClass* l, const LevelDef* d) {
    level_base_construct(l, d);
    l->vt = &g_c21_level_vt;
}

}  // namespace gowc::engine
