// SuperMedo God of War Collection PC - decompiled GOW1: expression-stack pop-as-string and
// push-node-set (used heavily by execute_step).
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::str_assign;
using gowc::xml::str_construct;
using gowc::xml::str_destruct;
using gowc::xml::StdString;

// Pop the top expression, convert it to a string, and return that string in `out`.
// @gow1 0030f9dc @gow2 00360894
StdString* expression_stack_pop_string(StdString* out, ExpressionStack* self) {
    str_construct(out);
    Expression* top = self->top.get();
    if (!top) {
        return out;
    }
    StdString tmp;
    expression_to_string(&tmp, top);
    // assign tmp into out (binary uses string::assign with full length)
    str_assign(out, tmp.c_str());
    str_destruct(&tmp);
    expression_stack_pop(self);
    return out;
}

// Push a node-set value onto the stack (copies `src`).
// @gow1 00310278 @gow2 00361130
void expression_stack_push_node_set(ExpressionStack* self, const NodeSet* src) {
    Expression tmp{};
    std::memset(&tmp, 0, sizeof(tmp));
    tmp.string_value.res = 0xf;
    tmp.content_type = kContentNodeSet;
    node_set_copy(&tmp.node_set, src);
    expression_stack_push(self, &tmp);
    // tidy the scratch (push already deep-copied)
    if (u32(tmp.node_set.count) != 0) {
        if (tmp.node_set.nodes) mem::free_checked(tmp.node_set.nodes.get());
        if (tmp.node_set.is_attrib) mem::free_checked(tmp.node_set.is_attrib.get());
        tmp.node_set.count = 0;
        tmp.node_set.nodes = nullptr;
        tmp.node_set.is_attrib = nullptr;
    }
    if (u32(tmp.string_value.res) > 0xf) mem::free_checked(tmp.string_value.bx.ptr.get());
}

}  // namespace gowc::xpath
