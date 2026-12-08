// SuperMedo God of War Collection PC - decompiled GOW2: the pre-order walk of a node level's object tree that the
// pause_all / resume_all slots share (class 4's 0x41d85c / 0x41d6a4, the instances' 0x420dbc / 0x420c24; GOW1's is
// c4_walk in src/gow1/engine/level_sets_b.cpp, with the stack's top in a word, here a signed byte). 32 frames.
#pragma once

#include "gow1/engine/object.h"

namespace gowc::engine {

// `kids(node)` the children ring (a ring head whose +0 is the first link; null or empty: none), `node(link)` the
// object of a ring link; visit(ObjHdr*) for each node, then its children, then its next sibling
template <class Kids, class Node, class F>
void node_tree_walk2(u32 root_ring, Kids kids, Node node, F visit) {
    struct Frame {
        u32 head;
        u32 cursor;
    };
    Frame stack[32];
    auto next = [](u32 link) { return u32(*ptr<be<u32>>(link)); };
    if (!root_ring || next(root_ring) == root_ring) return;
    s8 top = 0;
    stack[0] = {root_ring, next(root_ring)};
    while (top >= 0) {
        visit(node(stack[top].cursor));
        const u32 k = kids(node(stack[top].cursor));
        if (k && next(k) != k) {
            top = s8(top + 1);
            stack[top] = {k, next(k)};
            continue;
        }
        stack[top].cursor = next(stack[top].cursor);
        while (stack[top].cursor == stack[top].head) {
            top = s8(top - 1);
            if (top < 0) return;
            stack[top].cursor = next(stack[top].cursor);
        }
    }
}

inline void node_pause2(ObjHdr* h) {   // paused if it is new (state bit 5 copied into bit 4)
    const u16 s = h->state;
    h->state = u16(s | ((s >> 1) & kObjStatePaused));
}
inline void node_resume2(ObjHdr* h) { h->state = u16(u16(h->state) & ~kObjStatePaused); }

}  // namespace gowc::engine
