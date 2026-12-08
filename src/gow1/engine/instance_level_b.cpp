// SuperMedo God of War Collection PC - decompiled GOW1: instance level helpers next to
// world_class.cpp that nothing in GOW1 calls: the two words at +0x9c, an event for every instance of a tree,
// a node id looked up through all levels of a class, the instances made from one definition collected, and
// the removal of one entry from a null-ended table.
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

namespace {
LevelNodeRing* tree_of(InstanceLevel* l) { return ptr<LevelNode>(addr_of(l->root.get()))->children; }
// the levels of a level class: its active ring at +0x24, a level 0xc bytes before its link (0x8: none)
template <class F>
InstanceLevel* each_level(ObjClass* c, F f) {
    for (u32 link = addr_of(c->active.get()); link != 0; link = u32(*ptr<be<u32>>(link))) {
        auto* il = link == 8 ? nullptr : ptr<InstanceLevel>(link - 0xc);
        if (f(il)) return il;
    }
    return nullptr;
}
}  // namespace

// @gow1 0015d4f0 @gow2-twin 00252108  +0x9c, and +0xa0 into *second (when given)
u32 instance_level_words(InstanceLevel* l, be<u32>* second) {
    if (second != nullptr) *second = u32(l->_a0);
    return l->_9c;
}

// @gow1 0015e4bc  every instance of the level's tree (pre-order) told `event`
void instance_level_notify_all(InstanceLevel* l, u32 event) {
    for (NodeWalk w(tree_of(l)); !w.done(); w.advance()) instance_notify(w.node(), event);
}

// @gow1 001601ac @gow2-open 0025372c  the first instance with node id `node_id` under `parent` in any level of the class
Instance* level_class_find_node(ObjClass* c, ObjClass* parent, u16 node_id) {
    Instance* found = nullptr;
    each_level(c, [&](InstanceLevel* il) {
        found = instance_level_find_node(il, parent, node_id);
        return found != nullptr;
    });
    return found;
}

// @gow1 00160ad0  every instance of the level's tree made from `def` appended to `list` (12-byte nodes
// {next, prev, instance} from the 12-byte pool)
void instance_level_collect_def(InstanceLevel* l, const ObjDef* def, be<u32>* list) {
    for (NodeWalk w(tree_of(l)); !w.done(); w.advance()) {
        Instance* in = w.node();
        if (in->def.get() != def) continue;
        auto* n = static_cast<be<u32>*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
        n[2] = addr_of(in);
        n[1] = 0u;
        const u32 prev = list[1];
        n[0] = addr_of(list);
        list[1] = addr_of(n);
        n[1] = prev;
        *ptr<be<u32>>(prev) = addr_of(n);
    }
}

// @gow1 00160cd0  the same through every level of the class
void level_class_collect_def(ObjClass* c, const ObjDef* def, be<u32>* list) {
    each_level(c, [&](InstanceLevel* il) {
        instance_level_collect_def(il, def, list);
        return false;
    });
}

// @gow1 001ce9c8  `value` taken out of the table of up to six words at +0x50 (ended by 0); the words after it
// move down one and the last is cleared. Not found: unchanged.
void slot_table_remove(u8* obj, u32 value) {
    auto* t = reinterpret_cast<be<u32>*>(obj + 0x50);
    bool searching = true;
    s32 i = 0;
    for (; i < 6; i++) {
        const u32 v = t[i];
        if (v == 0) break;
        if (searching) {
            if (v == value) searching = false;
        } else {
            t[i - 1] = v;
        }
    }
    if (searching) return;
    t[i - 1] = 0u;
}

// @gow1 001ce914  1: `value` is in the table at +0x50 (before its first 0)
s32 slot_table_has(const u8* obj, u32 value) {
    const auto* t = reinterpret_cast<const be<u32>*>(obj + 0x50);
    for (s32 i = 0; i < 6; i++) {
        const u32 v = t[i];
        if (v == 0) return 0;
        if (v == value) return 1;
    }
    return 0;
}

// @gow1 001ce95c  the entries before the table's first 0 (at most six)
u32 slot_table_count(const u8* obj) {
    const auto* t = reinterpret_cast<const be<u32>*>(obj + 0x50);
    u32 n = 0;
    for (s32 i = 0; i < 6 && u32(t[i]) != 0; i++) n++;
    return n;
}

}  // namespace gowc::engine
