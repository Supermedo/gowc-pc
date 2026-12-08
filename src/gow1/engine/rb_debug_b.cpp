// SuperMedo God of War Collection PC - decompiled GOW1: pieces next to subsystems.cpp
// that nothing in GOW1 calls: whether a frame has a name hash registered, the red-black tree's debug walks
// (a black count down the left side, a walk that only builds indent strings: its printing was compiled out)
// and the two pads' reading of one axis averaged.
#include <cstdio>

#include "gow1/engine/rb_tree.h"

extern "C" gowc::u8 g_006d074c[0x100];   // the pad state (platform/pad_state.cpp)

namespace gowc::media {
u32 pad_axis_dead_zone(u32 axis);   // pad_state.cpp 0x1c0730
}

namespace gowc::engine {

namespace {
RbNode* rb_at(u16 index) { return ptr<RbNode>(rb_nodes().base + u32(index) * 0x10); }
RbNode* rb_root(bep<RbNode>* root) {
    if (root->get() == nullptr) *root = rb_nil();
    return root->get();
}
}  // namespace

// @gow1 001b6c88 @gow2 002aad8c  1: the frame (+4: its registry) has an entry for `hash`; frame+0 says whether it was missing
s32 frame_has_hash(void* frame, u32 hash) {
    auto* f = static_cast<be<u32>*>(frame);
    RbNode* n = rb_find(reinterpret_cast<bep<RbNode>*>(f + 1), hash);
    u32 e = 0;
    u32 missing = 1;
    if (n) {
        e = u32(n->value) & 0x7fffffff;
        missing = e ? 0 : 1;
    }
    f[0] = missing;
    return e != 0 ? 1 : 0;
}

// @gow1 001b723c @gow2 002ac01c  `depth` plus the node's black count (1: black) plus its left subtree's; the right subtree
// is walked and its count dropped
s32 rb_black_count(RbNode* n, s32 depth) {
    const s32 here = depth + s32((~u32(n->value)) >> 31);
    RbNode* right = rb_at(n->right);
    RbNode* left = rb_at(n->left);
    RbNode* nil = rb_nil();
    if (right == nil && left == nil) return here;
    s32 sum = 0;
    if (left != nil) sum = rb_black_count(left, 0);
    if (right != nil) rb_black_count(right, 0);
    return here + sum;
}

// @gow1 001b7558 @gow2 002ac338  ... of a tree (an empty one gets the nil node as its root)
s32 rb_tree_black_count(bep<RbNode>* root) { return rb_black_count(rb_root(root), 0); }

// @gow1 001b7650 @gow2 002ac430  the subtree walked with `indent` growing by one space per level (nothing printed)
void rb_dump(RbNode* n, const char* indent) {
    if (n == rb_nil()) return;
    char deeper[0x40];
    std::snprintf(deeper, sizeof deeper, " %s", indent);   // (sprintf on the PS3)
    rb_dump(rb_at(n->left), deeper);
    rb_dump(rb_at(n->right), deeper);
}

// @gow1 001b7780 @gow2 002ac560  ... from the root (an empty tree gets the nil node as its root)
void rb_tree_dump(bep<RbNode>* root) { rb_dump(rb_root(root), ""); }

}  // namespace gowc::engine

namespace gowc::media {

// @gow1 001c0df4  axis `axis` of the two pads (+0x10 and +0x8c, the value at +8) averaged over the pads that
// read it: stick axes (a dead zone) as offsets from 0x80 outside it, the others as raw values above 0
u8 pads_axis_average(s32 axis) {
    const s32 dz = s32(pad_axis_dead_zone(u32(axis)));
    s32 a = g_006d074c[axis + 0x10 + 8];
    const s32 b = g_006d074c[axis + 0x8c + 8];
    s32 n;
    s32 sum;
    if (dz == 0) {
        n = a > 0 ? 1 : 0;
        sum = b;
        if (b != 0) n++;
    } else {
        a -= 0x80;
        n = 1;
        if ((a < 0 ? -a : a) < dz) {
            n = 0;
            a = 0;
        }
        const s32 c = b - 0x80;
        sum = 0;
        if ((c < 0 ? -c : c) >= dz) {
            n++;
            sum = c;
        }
    }
    s32 r = sum + a;
    if (n != 0) r /= n;
    if (dz != 0) r += 0x80;
    return u8(r);
}

}  // namespace gowc::media
