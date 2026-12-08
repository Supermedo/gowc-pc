// SuperMedo God of War Collection PC - decompiled GOW2: engine helpers.
#include "gowc/types.h"
#include "gow1/engine/rb_tree.h"

namespace gowc::engine {

// @gow2 002ab654  the dyna descriptor tree below `node` (an RB node; its values the descriptors) walked, each
// descriptor's two trees (+0xc its pools by heap, +0x10 its reservations) emptied: the node's own, then its left
// subtree, then on to the right
void dyna_descs_reset_c12(u32 node) {
    RbNode* n = ptr<RbNode>(node);
    for (;;) {
        if (const u32 d = u32(n->value) & 0x7fffffffu) {
            *ptr<be<u32>>(d + 0x10) = 0u;
            *ptr<be<u32>>(d + 0xc) = 0u;
        }
        RbNode* l = ptr<RbNode>(u32(rb_nodes().base) + u32(u16(n->left)) * 0x10);
        if (l != rb_nil()) dyna_descs_reset_c12(addr_of(l));
        RbNode* nil = rb_nil();
        RbNode* r = ptr<RbNode>(u32(rb_nodes().base) + u32(u16(n->right)) * 0x10);
        if (r == nil) return;
        n = r;
    }
}

}  // namespace gowc::engine
