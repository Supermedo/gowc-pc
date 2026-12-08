// SuperMedo God of War Collection PC - decompiled GOW2: two node levels' update_all walks (the tree
// in pre-order with GOW1 c4_update_all's 16-deep stack of {ring head, cursor}; the walk steps past an object, into its
// children first, before it is looked at). Checked against the asm.
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

namespace {
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }

// rings are {next, prev, ...}; node(cursor) is the object a ring entry stands for, kids(o) its own ring (or 0)
template <class NodeOf, class KidsOf>
void walk_update(ObjClass* c, NodeOf node, KidsOf kids) {
    struct Frame {
        u32 head, cursor;
    };
    Frame stack[16];
    s32 top = -1;
    const bool skip_children = false;   // (a local the PS3 code clears and never sets)
    const u32 root = kids(ptr<u8>(word(c, 0x28)));
    if (root && word(ptr<u8>(root), 0) != root) {
        top = 0;
        stack[0] = {root, word(ptr<u8>(root), 0)};
    }
    while (top >= 0) {
        auto* o = reinterpret_cast<ObjHdr*>(node(stack[top].cursor));
        const u32 k = kids(reinterpret_cast<u8*>(o));
        if (!skip_children && k && word(ptr<u8>(k), 0) != k) {
            ++top;
            stack[top] = {k, word(ptr<u8>(k), 0)};
        } else {
            stack[top].cursor = word(ptr<u8>(stack[top].cursor), 0);
            while (stack[top].cursor == stack[top].head) {
                if (--top < 0) break;
                stack[top].cursor = word(ptr<u8>(stack[top].cursor), 0);
            }
        }
        const u16 st = o->state;
        if (st & 0x10) continue;
        if ((st & 3) == 0)
            c->vt->update(c, o);
        else
            c->vt->deactivate(c, o);
    }
}
}  // namespace

// @gow2 0041d47c  a class-4-style level's update_all: the objects of its tree (the root at +0x28; each ring at +0x24,
// entries the objects' active links, object = link - 8): paused ones (state bit 4) skipped, those being killed or
// destroyed (state bits 0/1) deactivated (slot 0x20), the rest updated (slot 0x1c)
void c4_level_update_walk_c16(ObjClass* c) {
    walk_update(
        c, [](u32 cur) { return cur ? ptr<u8>(cur - 8) : nullptr; },
        [](const u8* o) { return word(o, 0x24); });
}

// @gow2 00420f58  the same over an instance level's tree (rings at +0xb4, {next, prev, Instance*})
void instance_level_update_walk_c16(ObjClass* c) {
    walk_update(
        c, [](u32 cur) { return ptr<u8>(word(ptr<u8>(cur), 8)); },
        [](const u8* o) { return word(o, 0xb4); });
}

// @gow2 00255580  GOW1 instance_level_notify_all 0x15e4bc (instance_level_b.cpp; GOW2's walk stack is 16 deep, GOW1's
// NodeWalk 32): every instance of the level's tree (the root at +0x28, rings at +0xb4) told `event`, each before the
// walk steps past it
void instance_level_notify_all2(ObjClass* l, u32 event) {
    struct Frame {
        u32 head, cursor;
    };
    Frame stack[16];
    s32 top = -1;
    const bool skip_children = false;   // (a local the PS3 code clears and never sets)
    const u32 root = word(ptr<u8>(word(l, 0x28)), 0xb4);
    if (!root || word(ptr<u8>(root), 0) == root) return;
    top = 0;
    stack[0] = {root, word(ptr<u8>(root), 0)};
    while (top >= 0) {
        instance_notify(ptr<Instance>(word(ptr<u8>(stack[top].cursor), 8)), event);
        const u32 k = word(ptr<u8>(word(ptr<u8>(stack[top].cursor), 8)), 0xb4);
        if (!skip_children && k && word(ptr<u8>(k), 0) != k) {
            ++top;
            stack[top] = {k, word(ptr<u8>(k), 0)};
            continue;
        }
        stack[top].cursor = word(ptr<u8>(stack[top].cursor), 0);
        while (stack[top].cursor == stack[top].head) {
            if (--top < 0) break;
            stack[top].cursor = word(ptr<u8>(stack[top].cursor), 0);
        }
    }
}

}  // namespace gowc::engine
