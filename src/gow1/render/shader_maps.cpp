// SuperMedo God of War Collection PC - decompiled GOW1: the compiled-shader cache's map instantiations (see
// shader_maps.h). The _Erase copies are the library's recursion (right subtree recursively, left in the
// loop) with the PS3 compiler's partial unrolling; the destructors are erase(begin(), end()) (a full range:
// _Erase(root) and an empty head) followed by freeing the head.
#include "gow1/render/shader_maps.h"

namespace gowc::render {

TechniqueMap::TechniqueMap(const TechniqueMap& o) { dinkum::tree_copy_construct<TechniqueTree>(this, &o, technique_map_copy); }
TechniqueMap::~TechniqueMap() { technique_map_destruct(this); }

// @gow1 003c1888 @gow2 003cbba0
void technique_map_erase(TechniqueTree* t, TechniqueTree::Node* n) {
    while (!n->isnil) {
        technique_map_erase(t, n->right.get());
        TechniqueTree::Node* left = n->left.get();
        ps3std::deallocate(n);
        n = left;
    }
}

// @gow1 003c1b60 @gow2 003cbe78
TechniqueTree::Node* technique_map_copy(TechniqueTree* t, TechniqueTree::Node* root, TechniqueTree::Node* where) {
    return dinkum::tree_copy(t, root, where, technique_map_copy);
}

// @gow1 003c2ca0 @gow2 003ccfb8
void technique_map_destruct(TechniqueTree* t) {
    TechniqueTree::Node* h = t->head.get();
    technique_map_erase(t, h->parent.get());
    t->size = 0;
    h->parent = h;
    h->left = h;
    h->right = h;
    ps3std::deallocate(h);
    t->size = 0;
    t->head = nullptr;
}

// @gow1 003c3710 @gow2 003cda28  ("map/set<T> too long" past max_size - 1 nodes)
TechniqueTree::Node* technique_map_insert_at(TechniqueTree* t, bool addleft, TechniqueTree::Node* where,
                                             const ps3std::MapPair<be<u32>, bep<CompiledTechnique>>* v) {
    return t->insert_at(addleft, where, *v);
}

TechniqueTree::Node* technique_map_insert(TechniqueTree* t, const ps3std::MapPair<be<u32>, bep<CompiledTechnique>>* v) {
    return dinkum::tree_insert_unique(t, u32(v->first), v, technique_map_insert_at);
}

// @gow1 003c2070 @gow2 003cc388  the new node's value is a deep copy (the inner map's copy constructor inlined)
ShaderMap::Node* shader_map_insert_at(ShaderMap* t, bool addleft, ShaderMap::Node* where, const ShaderEntry* v) {
    return t->insert_at(addleft, where, *v);
}

ShaderMap::Node* shader_map_insert(ShaderMap* t, const ShaderEntry* v) {
    return dinkum::tree_insert_unique(t, u32(v->first), v, shader_map_insert_at);
}

// @gow1 003c2fc8 @gow2 003cd2e0  (each value's destructor is 0x3c2ca0)
void shader_map_erase(ShaderMap* t, ShaderMap::Node* n) {
    while (!n->isnil) {
        shader_map_erase(t, n->right.get());
        ShaderMap::Node* left = n->left.get();
        ps3std::destroy(&n->value);
        ps3std::deallocate(n);
        n = left;
    }
}

// @gow1 003c3690 @gow2 003cd9a8
void shader_map_destruct(ShaderMap* t) {
    ShaderMap::Node* h = t->head.get();
    shader_map_erase(t, h->parent.get());
    t->size = 0;
    h->parent = h;
    h->left = h;
    h->right = h;
    ps3std::deallocate(h);
    t->size = 0;
    t->head = nullptr;
}

}  // namespace gowc::render
