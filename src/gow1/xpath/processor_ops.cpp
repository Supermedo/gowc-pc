// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath xpath_processor arithmetic,
// comparison, boolean and axis helpers at the start of unit 132 (0x307548..).
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

// Action opcodes used by the multiply/divide/mod and relational helpers
enum : s32 {
    kOpLess = 0x30,
    kOpGreater = 0x31,
    kOpLessEqual = 0x32,
    kOpGreaterEqual = 0x33,
    kOpMultiply = 0x37,
    kOpDivide = 0x38,
    kOpModulo = 0x39,
};

// "*", "-", "+" - single-character names the int push records (debug / dump)
static const char kNameMul[] = "*";    // @gow1 004921e0 @gow2 004d4990
static const char kNameSub[] = "-";    // @gow1 004921e8 @gow2 004d4998
static const char kNameAdd[] = "+";    // @gow1 004921f0 @gow2 004d49a0

// Binary * / % : if either operand is a double, compute in double; else in int.
// @gow1 00307548 @gow2 00358400
void processor_op_mul_div_mod(XPathProcessor* self, Expression** args, s32 op) {
    Expression* a = args[0];
    Expression** second = args + 1;
    if (s32(a->content_type) == kContentDouble || s32((*second)->content_type) == kContentDouble) {
        f64 left = expression_to_double(a);
        f64 right = expression_to_double(*second);
        if (op == kOpDivide) {
            expression_stack_push_double(&self->stack, left / right);
            return;
        }
        if (op == kOpModulo) {
            s32 li = s32(left), ri = s32(right);
            expression_stack_push_double(&self->stack, f64(li - (li / ri) * ri));
            return;
        }
        if (op == kOpMultiply) left *= right;
        expression_stack_push_double(&self->stack, left);
        return;
    }
    if (op == kOpDivide) {
        // both ints, but division still promotes to double
        f64 left = expression_to_double(a);
        f64 right = expression_to_double(*second);
        expression_stack_push_double(&self->stack, left / right);
        return;
    }
    s32 left = expression_to_int(a);
    s32 right = expression_to_int(*second);
    s32 out = left;
    if (op == kOpMultiply) out = left * right;
    else if (op == kOpModulo) out = left - (left / right) * right;
    expression_stack_push_int(&self->stack, out, kNameMul);
}

// @gow1 003076ec @gow2 003585a4
void processor_op_subtract(XPathProcessor* self, Expression** args) {
    Expression* a = args[0];
    Expression* b = args[1];
    if (s32(a->content_type) != kContentDouble && s32(b->content_type) != kContentDouble) {
        s32 left = expression_to_int(a);
        s32 right = expression_to_int(b);
        expression_stack_push_int(&self->stack, left - right, kNameSub);
        return;
    }
    f64 left = expression_to_double(a);
    f64 right = expression_to_double(b);
    expression_stack_push_double(&self->stack, left - right);
}

// @gow1 003077e0 @gow2 00358698
void processor_op_add(XPathProcessor* self, Expression** args) {
    Expression* a = args[0];
    Expression* b = args[1];
    if (s32(a->content_type) != kContentDouble && s32(b->content_type) != kContentDouble) {
        s32 left = expression_to_int(a);
        s32 right = expression_to_int(b);
        expression_stack_push_int(&self->stack, left + right, kNameAdd);
        return;
    }
    f64 left = expression_to_double(a);
    f64 right = expression_to_double(b);
    expression_stack_push_double(&self->stack, left + right);
}

// count() - node-set size from the (only) argument when it is a node-set
// @gow1 003078d4 @gow2 0035878c
void processor_fn_count(XPathProcessor* self, Expression** /*unused*/, Expression** args) {
    s32 n = 0;
    if (s32(args[0]->content_type) == kContentNodeSet) n = s32(args[0]->node_set.count);
    expression_stack_push_int(&self->stack, n, "count result");
}

// Relational ops < > <= >= on two arguments.
// @gow1 00307920 @gow2 003587d8
void processor_op_relational(XPathProcessor* self, Expression** args, u32 op) {
    Expression* a = args[0];
    Expression* b = args[1];
    u8 truth = 0;
    if (s32(a->content_type) == kContentDouble || s32(b->content_type) == kContentDouble) {
        f64 left = expression_to_double(a);
        f64 right = expression_to_double(b);
        if (op == kOpGreater) truth = right < left ? 1 : 0;
        else if (op == kOpLess) truth = left < right ? 1 : 0;
        else if (op == kOpLessEqual) truth = left <= right ? 1 : 0;
        else if (op == kOpGreaterEqual) truth = right <= left ? 1 : 0;
        expression_stack_push_bool(&self->stack, truth);
        return;
    }
    s32 left = expression_to_int(a);
    s32 right = expression_to_int(b);
    if (op == kOpGreater) truth = right < left ? 1 : 0;
    else if (op == kOpLess) truth = left < right ? 1 : 0;
    else if (op == kOpLessEqual) truth = left <= right ? 1 : 0;
    else if (op == kOpGreaterEqual) truth = right <= left ? 1 : 0;
    expression_stack_push_bool(&self->stack, truth);
}

// true()
// @gow1 00307afc @gow2 003589b4
void processor_fn_true(XPathProcessor* self) { expression_stack_push_bool(&self->stack, 1); }

// false()
// @gow1 00307b2c @gow2 003589e4
void processor_fn_false(XPathProcessor* self) { expression_stack_push_bool(&self->stack, 0); }

// boolean and
// @gow1 00307b5c @gow2 00358a14
void processor_op_and(XPathProcessor* self, Expression** args) {
    if (expression_to_bool(args[0]) != 0 && expression_to_bool(args[1]) != 0) {
        expression_stack_push_bool(&self->stack, 1);
        return;
    }
    expression_stack_push_bool(&self->stack, 0);
}

// boolean or
// @gow1 00307c08 @gow2 00358ac0
void processor_op_or(XPathProcessor* self, Expression** args) {
    if (expression_to_bool(args[0]) == 0 && expression_to_bool(args[1]) == 0) {
        expression_stack_push_bool(&self->stack, 0);
        return;
    }
    expression_stack_push_bool(&self->stack, 1);
}

// boolean not
// @gow1 00307cb4 @gow2 00358b6c
void processor_op_not(XPathProcessor* self, Expression** /*unused*/, Expression** args) {
    u8 v = expression_to_bool(args[0]);
    expression_stack_push_bool(&self->stack, u8(v ^ 1));
}

// position()
// @gow1 00307d00 @gow2 00358bb8
void processor_fn_position(XPathProcessor* self) {
    s32 n = context_position(self->context_node, processor_context_is_attrib(self));
    expression_stack_push_int(&self->stack, n, "position()");
}

// last()
// @gow1 00307d50 @gow2 00358c08
void processor_fn_last(XPathProcessor* self) {
    s32 n = context_last(self->context_node);
    expression_stack_push_int(&self->stack, n, "last()");
}

// floor()
// @gow1 00307d9c @gow2 00358c54
void processor_fn_floor(XPathProcessor* self, Expression** /*unused*/, Expression** args) {
    Expression* a = args[0];
    s32 t = a->content_type;
    if (t != kContentInt) {
        if (t == kContentDouble) {
            f64 v = expression_to_double(a);
            expression_stack_push_int(&self->stack, s32(ps3std::floor_d(v)), "floor");
            return;
        }
        if (t != kContentBool) {
            expression_stack_push_int(&self->stack, 0, "floor");
            return;
        }
    }
    expression_stack_push_int(&self->stack, expression_to_int(a), "floor");
}

// ceiling()
// @gow1 00307e8c @gow2 00358d44
void processor_fn_ceiling(XPathProcessor* self, Expression** /*unused*/, Expression** args) {
    Expression* a = args[0];
    s32 t = a->content_type;
    if (t != kContentInt) {
        if (t == kContentDouble) {
            f64 v = expression_to_double(a);
            expression_stack_push_int(&self->stack, s32(ps3std::ceil_d(v)), "ceiling");
            return;
        }
        if (t != kContentBool) {
            expression_stack_push_int(&self->stack, 0, "ceiling");
            return;
        }
    }
    expression_stack_push_int(&self->stack, expression_to_int(a), "ceiling");
}

// Pop one recorded action (decrements the store position).
// @gow1 00307f7c @gow2 00358e34
void processor_pop_action(XPathProcessor* self, s32* action, s32* a1, s32* a2, xml::StdString* lit) {
    s32 act = 0, n1 = 0, n2 = 0;
    xml::action_store_get(&self->actions, self->actions.position, &act, &n1, &n2, lit);
    *a1 = n1;
    *a2 = n2;
    *action = act;
    self->actions.position = s32(self->actions.position) - 1;
}

// xpath_stream virtual: record an action into the processor's store (literal forwarded in r7).
// @gow1 00308010 @gow2 00358ec8
void processor_v_action(XPathProcessor* self, s32 action, s32 a1, s32 a2, const char* literal) {
    xml::action_store_add(&self->actions, action, a1, a2, literal);
}

// Attribute pointer at `index` of the result node-set, or null if that slot is a node / OOB.
// @gow1 00308048 @gow2 00358f00
void* processor_result_attrib_at(XPathProcessor* self, u32 index) {
    if (s32(self->result.content_type) != kContentNodeSet) return nullptr;
    if (u32(self->result.node_set.count) <= index) return nullptr;
    if (self->result.node_set.is_attrib.get()[index] == 0) return nullptr;
    return self->result.node_set.nodes.get()[index].get();
}

// Node pointer at `index` of the result node-set, or null if that slot is an attribute / OOB.
// @gow1 003080a0 @gow2 00358f58
void* processor_result_node_at(XPathProcessor* self, u32 index) {
    if (s32(self->result.content_type) != kContentNodeSet) return nullptr;
    if (u32(self->result.node_set.count) <= index) return nullptr;
    if (self->result.node_set.is_attrib.get()[index] != 0) return nullptr;
    return self->result.node_set.nodes.get()[index].get();
}

}  // namespace gowc::xpath
