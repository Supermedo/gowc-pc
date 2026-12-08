// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath node_set (unit 137, 0x316088..).
#include <cstring>

#include "gow1/mem/heap.h"
#include "gowc/arena.h"
#include "gow1/xpath/xpath.h"

extern "C" {
int fn_0031dac4(const char* s);                               // puts
}

namespace gowc::xpath {

using gowc::xml::attribute_next;
using gowc::xml::node_first_child_element;
using gowc::xml::node_next_sibling_element;
using gowc::xml::to_element;

// qsort item: node pointer + is_attrib byte (8 bytes)
struct NodeSetSortItem {
    bep<void> node;   // 0x00
    u8 is_attrib;     // 0x04
    u8 _pad[3];
};
GOWC_SIZE(NodeSetSortItem, 8);

// @gow1 00316088 @gow2 00366560
void node_set_dump(NodeSet* self) {
    gowc::log("-- start node set (%d items) --\n", s32(u32(self->count)));
    u32 n = self->count;
    for (u32 i = 0; i < n; ++i) {
        void* p = self->nodes.get()[i].get();
        if (self->is_attrib.get()[i] != 0) {
            auto* a = static_cast<xml::TiXmlAttribute*>(p);
            gowc::log("   [%d] : Attribute : %s=%s\n", s32(i), a->name.c_str(), a->value.c_str());
        } else {
            auto* node = static_cast<TiXmlNode*>(p);
            gowc::log("   [%d] : Node : %s\n", s32(i), node->value.c_str());
        }
    }
    gowc::log("%s\n", "-- end node set --");   // puts
}

// Compare by TiXmlBase::userData (TinyXPath's document-order stamp). Attributes compare equal (0).
// @gow1 003166a0 @gow2 00366b78
s32 node_set_compare(const void* a, const void* b) {
    const auto* left = static_cast<const NodeSetSortItem*>(a);
    const auto* right = static_cast<const NodeSetSortItem*>(b);
    s32 out = 0;
    if (left->is_attrib == 0 && right->is_attrib == 0) {
        auto* ln = static_cast<xml::TiXmlBase*>(left->node.get());
        auto* rn = static_cast<xml::TiXmlBase*>(right->node.get());
        out = s32(u32(ln->userData.addr)) - s32(u32(rn->userData.addr));
    }
    return out;
}

// @gow1 003161d8 @gow2 003666b0
void node_set_sort_by_document_order(NodeSet* self) {
    if (u32(self->count) <= 1) return;
    auto* tmp = static_cast<NodeSetSortItem*>(mem::alloc((u32(self->count) & 0x1fffffffu) * 8));
    u32 n = self->count;
    if (n != 0) {
        u8* flags = self->is_attrib.get();
        bep<void>* nodes = self->nodes.get();
        for (u32 i = 0; i < n; ++i) {
            tmp[i].node = nodes[i].get();
            tmp[i].is_attrib = flags[i];
        }
    }
    ps3std::qsort_wrap(tmp, n, 8, node_set_compare);
    if (u32(self->count) != 0) {
        u8* flags = self->is_attrib.get();
        bep<void>* nodes = self->nodes.get();
        for (u32 i = 0; i < u32(self->count); ++i) {
            flags[i] = tmp[i].is_attrib;
            nodes[i] = tmp[i].node.get();
        }
    }
    if (tmp) mem::free_checked(tmp);
}

// @gow1 00316314 @gow2 003667ec
void node_set_add(NodeSet* self, void* node_or_attrib, u8 is_attrib) {
    u32 n = self->count;
    if (n != 0) {
        bep<void>* list = self->nodes.get();
        for (u32 left = n; left != 0; --left, ++list) {
            if (list->get() == node_or_attrib) return;
        }
    }
    auto* new_nodes = static_cast<bep<void>*>(mem::alloc(((n + 1) & 0x3fffffffu) * 4));
    auto* new_flags = static_cast<u8*>(mem::alloc(u32(self->count) + 1));
    u32 kept = n;
    if (n != 0) {
        std::memcpy(new_nodes, self->nodes.get(), (n & 0x3fffffffu) * 4);
        if (self->nodes) mem::free_checked(self->nodes.get());
        std::memcpy(new_flags, self->is_attrib.get(), u32(self->count));
        if (self->is_attrib) mem::free_checked(self->is_attrib.get());
        kept = u32(self->count);
    }
    self->nodes = new_nodes;
    self->count = s32(kept + 1);
    new_flags[kept] = is_attrib;
    new_nodes[kept] = node_or_attrib;
    self->is_attrib = new_flags;
}

// @gow1 00316494 @gow2 0036696c @gow1 00316a20 @gow2 00366ef8 @gow1 00316ad0 @gow2 00366fa8
NodeSet* node_set_copy(NodeSet* dst, const NodeSet* src) {
    u32 n = src->count;
    dst->count = n;
    if (n == 0) {
        dst->is_attrib = nullptr;
        dst->nodes = nullptr;
        return dst;
    }
    auto* nodes = static_cast<bep<void>*>(mem::alloc((n & 0x3fffffffu) * 4));
    dst->nodes = nodes;
    std::memcpy(nodes, src->nodes.get(), (u32(dst->count) & 0x3fffffffu) * 4);
    auto* flags = static_cast<u8*>(mem::alloc(u32(dst->count)));
    dst->is_attrib = flags;
    std::memcpy(flags, src->is_attrib.get(), u32(dst->count));
    return dst;
}

// @gow1 0031655c @gow2 00366a34
void node_set_add_children(NodeSet* self, TiXmlNode* parent, const char* name) {
    TiXmlElement* child = node_first_child_element(parent);
    if (!child) return;
    if (name == nullptr) {
        // the binary unrolls two adds per iteration
        do {
            node_set_add(self, child, 0);
            child = node_next_sibling_element(child);
            if (!child) return;
            node_set_add(self, child, 0);
            child = node_next_sibling_element(child);
        } while (child);
    } else {
        do {
            if (std::strcmp(child->value.c_str(), name) == 0) node_set_add(self, child, 0);
            child = node_next_sibling_element(child);
        } while (child);
    }
}

// @gow1 003166d8 @gow2 00366bb0
void node_set_add_descendants(NodeSet* self, TiXmlNode* parent, const char* name) {
    TiXmlElement* child = node_first_child_element(parent);
    if (!child) return;
    if (name == nullptr) {
        do {
            node_set_add(self, child, 0);
            node_set_add_descendants(self, child, nullptr);
            child = node_next_sibling_element(child);
            if (!child) return;
            node_set_add(self, child, 0);
            node_set_add_descendants(self, child, nullptr);
            child = node_next_sibling_element(child);
        } while (child);
    } else {
        do {
            if (std::strcmp(child->value.c_str(), name) == 0) {
                node_set_add(self, child, 0);
                node_set_add_descendants(self, child, name);
            } else {
                node_set_add_descendants(self, child, name);
            }
            child = node_next_sibling_element(child);
        } while (child);
    }
}

// @gow1 00316a18 @gow2 00366ef0
void node_set_add_recursive_all(NodeSet* self, TiXmlNode* node) {
    node_set_add_recursive(self, node, nullptr);
}

// @gow1 00316880 @gow2 00366d58
void node_set_add_recursive(NodeSet* self, TiXmlNode* node, const char* name) {
    if (name != nullptr) {
        if (std::strcmp(node->value.c_str(), name) != 0) {
            if (s32(node->type) == xml::NODE_ELEMENT) goto add_attribs;
            goto walk_children;
        }
    }
    node_set_add(self, node, 0);
    if (s32(node->type) != xml::NODE_ELEMENT) goto walk_children;
add_attribs: {
    TiXmlElement* elem = to_element(node);
    auto* sentinel = &elem->attributeSet.sentinel;
    TiXmlAttribute* attr = sentinel->next;
    if (sentinel != attr) {
        for (; attr; attr = attribute_next(attr)) node_set_add(self, attr, 1);
    }
}
walk_children:
    for (TiXmlNode* child = node->firstChild; child;) {
        node_set_add_recursive(self, child, name);
        child = node_next_sibling_element(child);
    }
}

}  // namespace gowc::xpath
