// SuperMedo God of War Collection PC - decompiled GOW1: expression_stack::v_push_string (0x3109c4).
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::StdString;
using gowc::xml::str_assign;
using gowc::xml::str_construct;
using gowc::xml::str_destruct;

static void expression_init_scratch(Expression* e, s32 type) {
    std::memset(e, 0, sizeof(*e));
    e->string_value.res = 0xf;
    e->string_value.bx.buf[0] = 0;
    e->string_value.size = 0;
    e->content_type = type;
}

static void expression_scratch_tidy(Expression* e) {
    if (u32(e->node_set.count) != 0) {
        if (e->node_set.nodes) mem::free_checked(e->node_set.nodes.get());
        if (e->node_set.is_attrib) mem::free_checked(e->node_set.is_attrib.get());
    }
    if (u32(e->string_value.res) > 0xf) mem::free_checked(e->string_value.bx.ptr.get());
}

// Push a string-typed expression (copies `value`).
// @gow1 003109c4 @gow2 0036187c
void expression_stack_push_string(ExpressionStack* self, const StdString* value) {
    Expression tmp;
    expression_init_scratch(&tmp, kContentString);
    if (value) str_assign(&tmp.string_value, value);
    expression_stack_push(self, &tmp);
    expression_scratch_tidy(&tmp);
}

}  // namespace gowc::xpath
