// SuperMedo God of War Collection PC - decompiled GOW1: the engine's compact red-black tree. Nodes are 16
// bytes from one pool (the RB NODE heap); links are u16 indices from the pool's base, and every tree
// shares one black nil node, made on first use.
#pragma once
#include "gowc/types.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

struct RbNode {
    be<u32> key;      // 0x00 compared unsigned
    be<u32> value;    // 0x04 bit 31: red
    be<u16> parent;   // 0x08
    be<u16> left;     // 0x0a
    be<u16> right;    // 0x0c
    u16 _0e;
};
static_assert(sizeof(RbNode) == 0x10);

// 0x6cffb0
struct RbNodePool {
    bep<mem::Pool> pool;   // 0x00
    be<u32> base;          // 0x04 the heap's first 16-aligned address after its header
    bep<RbNode> nil;       // 0x08
};

RbNodePool& rb_nodes();
RbNode* rb_nil();                                      // inlined everywhere: the nil node, made on first use
RbNode* rb_node_create(bep<RbNode>* root, u32 value, u32 key);   // 0x1bb820 inserted; the node
void rb_insert(bep<RbNode>* root, RbNode* node, u32 key);      // 0x1ba674 equal keys are not inserted
void rb_insert_fixup(bep<RbNode>* root, RbNode* node);         // 0x1b9220
void rb_rotate_left(bep<RbNode>* root, RbNode* x);             // 0x1b8514
RbNode* rb_find(bep<RbNode>* root, u32 key);                   // 0x1b7a1c
void rb_rotate_right(bep<RbNode>* root, RbNode* x);            // 0x1b7bf8
void rb_erase(bep<RbNode>* root, RbNode* z);                   // 0x1b95d0 frees a node
void rb_erase_fixup(bep<RbNode>* root, RbNode* x);             // 0x1b8e30
void rb_free_subtree(bep<RbNode>* root, RbNode* n);            // 0x1b7878

}  // namespace gowc::engine
