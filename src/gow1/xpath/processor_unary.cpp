// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath unary-minus on the expression stack.
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

// Unary minus: replace the top-of-stack value with its negation.
// @gow1 00309df4 @gow2 0035acac
void processor_op_unary_minus(XPathProcessor* self) {
    ExpressionStack* st = &self->stack;
    Expression* top = expression_stack_top(st);
    s32 t = top->content_type;
    if (t == kContentInt || t == kContentBool) {
        s32 v = (t == kContentBool) ? (expression_to_bool(top) ? -1 : 0) : -expression_to_int(top);
        expression_stack_pop_n(st, 1);
        expression_stack_push_int(st, v, "unary -");
        return;
    }
    if (t == kContentDouble || t == kContentString || t == kContentNodeSet) {
        f64 v = -expression_to_double(top);
        expression_stack_pop_n(st, 1);
        expression_stack_push_double(st, v);
        return;
    }
    expression_stack_pop_n(st, 1);
    expression_stack_push_int(st, 0, "unary -");
}

}  // namespace gowc::xpath
