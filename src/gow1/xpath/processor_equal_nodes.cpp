// SuperMedo God of War Collection PC - decompiled GOW1: node-set equality helper (0x30a0b8).
#include <cstring>

#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::StdString;
using gowc::xml::str_construct;
using gowc::xml::str_destruct;
using gowc::xml::TiXmlAttribute;
using gowc::xml::TiXmlNode;

static const char* slot_string(const NodeSet* ns, u32 i) {
    void* p = ns->nodes.get()[i].get();
    if (ns->is_attrib.get() && ns->is_attrib.get()[i]) {
        auto* a = static_cast<TiXmlAttribute*>(p);
        return a ? a->value.c_str() : "";
    }
    auto* n = static_cast<TiXmlNode*>(p);
    return n ? n->value.c_str() : "";
}

// Compare a node-set expression against another expression (string/bool/number/node-set).
// Pushes a bool onto the processor stack.
// Local cold epilogues in the same body: 0x30a188 (SSO grow) / 0x30a2c0 (push false).
// @gow1 0030a0b8 @gow1 0030a188 @gow1 0030a2c0 @gow2 0035af70
void processor_equal_nodeset(XPathProcessor* self, Expression* ns_expr, Expression* other) {
    NodeSet* ns = &ns_expr->node_set;
    u32 n = ns->count;
    u8 eq = 0;
    s32 ot = s32(other->content_type);

    if (ot == kContentString || ot == kContentBool || ot == kContentInt || ot == kContentDouble) {
        StdString right;
        expression_to_string(&right, other);
        for (u32 i = 0; i < n; ++i) {
            if (std::strcmp(slot_string(ns, i), right.c_str()) == 0) {
                eq = 1;
                break;
            }
        }
        str_destruct(&right);
    } else if (ot == kContentNodeSet) {
        NodeSet* rhs = &other->node_set;
        for (u32 i = 0; i < n && !eq; ++i) {
            const char* a = slot_string(ns, i);
            for (u32 j = 0; j < u32(rhs->count); ++j) {
                if (std::strcmp(a, slot_string(rhs, j)) == 0) {
                    eq = 1;
                    break;
                }
            }
        }
    }
    expression_stack_push_bool(&self->stack, eq);
}

}  // namespace gowc::xpath
