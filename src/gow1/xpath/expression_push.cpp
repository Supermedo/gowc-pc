// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath expression_stack_push (0x30fc84).
//
// Allocates a new Expression, copies `src` by content_type, and links it as the new stack top.
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::str_assign;
using gowc::xml::str_construct;

// @gow1 0030fc84 @gow2 00360b3c
void expression_stack_push(ExpressionStack* stack, Expression* src) {
    auto* e = static_cast<Expression*>(mem::alloc(0x48));
    std::memset(e, 0, 0x48);
    str_construct(&e->string_value);
    e->content_type = src->content_type;
    e->next = stack->top.get();

    switch (s32(src->content_type)) {
    case kContentBool:
        e->bool_value = src->bool_value;
        break;
    case kContentString:
        str_assign(&e->string_value, &src->string_value);
        break;
    case kContentInt:
        e->int_value = src->int_value;
        break;
    case kContentDouble:
        e->double_value = src->double_value;
        break;
    case kContentNodeSet:
        node_set_copy(&e->node_set, &src->node_set);
        break;
    default:
        break;
    }

    stack->top = e;
    stack->count = s32(stack->count) + 1;
}

}  // namespace gowc::xpath
