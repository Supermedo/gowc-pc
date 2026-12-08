// SuperMedo God of War Collection PC - decompiled GOW1: the compiled-shader cache's maps (the object at
// gfx+0xbc, its tree at +0x14; shader_cache.cpp fills it, gfx.cpp's state cache frees it):
//   map<u32 shader path crc, map<u32 technique id, CompiledTechnique*>>
// and their out-of-line Dinkumware members (0x3c1888-0x3c3d58), typed functions over dinkum_tree.h and
// ps3std::Tree.
#pragma once
#include "gow1/render/dinkum_tree.h"
#include "sdk/ps3std/tree.h"

namespace gowc::render {

struct CompiledTechnique;

// the inner map (0x18-byte nodes, color at 0x14)
using TechniqueTree = ps3std::Map<be<u32>, bep<CompiledTechnique>>;
// ... as the outer map's mapped type: map's own constructor, copy constructor and destructor
struct TechniqueMap : TechniqueTree {
    TechniqueMap() { construct(); }
    TechniqueMap(const TechniqueMap& o);   // a new head + _Copy (0x3c1b60)
    TechniqueMap& operator=(const TechniqueMap&) = delete;
    ~TechniqueMap();                        // 0x3c2ca0
};
static_assert(sizeof(TechniqueMap) == 0xc);
// the outer map (0x20-byte nodes, color at 0x1c)
using ShaderMap = ps3std::Map<be<u32>, TechniqueMap>;
static_assert(sizeof(ShaderMap::Node) == 0x20);
using ShaderEntry = ps3std::MapPair<be<u32>, TechniqueMap>;

// map<u32, CompiledTechnique*>
void technique_map_erase(TechniqueTree* t, TechniqueTree::Node* n);                         // 0x3c1888 _Erase
TechniqueTree::Node* technique_map_copy(TechniqueTree* t, TechniqueTree::Node* root,
                                        TechniqueTree::Node* where);                        // 0x3c1b60 _Copy
void technique_map_destruct(TechniqueTree* t);                                              // 0x3c2ca0
TechniqueTree::Node* technique_map_insert_at(TechniqueTree* t, bool addleft, TechniqueTree::Node* where,
                                             const ps3std::MapPair<be<u32>, bep<CompiledTechnique>>* v);   // 0x3c3710
TechniqueTree::Node* technique_map_insert(TechniqueTree* t,
                                          const ps3std::MapPair<be<u32>, bep<CompiledTechnique>>* v);   // insert (inlined)

// map<u32, map<...>>
ShaderMap::Node* shader_map_insert_at(ShaderMap* t, bool addleft, ShaderMap::Node* where,
                                      const ShaderEntry* v);                                // 0x3c2070 _Insert
void shader_map_erase(ShaderMap* t, ShaderMap::Node* n);                                    // 0x3c2fc8 _Erase
void shader_map_destruct(ShaderMap* t);                                                     // 0x3c3690
ShaderMap::Node* shader_map_insert(ShaderMap* t, const ShaderEntry* v);                     // insert (inlined)

}  // namespace gowc::render
