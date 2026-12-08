// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath xpath_processor::v_execute_one
// (0x30b5b0). Pops one action from the store and dispatches on xpath_construct / xpath_sub.
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xpath/xpath.h"

extern "C" {
gowc::f64 fn_003211ac(const char* s, char** end, int base);                     // strtod-ish
}

namespace gowc::xpath {

using gowc::xml::action_store_get;
using gowc::xml::str_assign;
using gowc::xml::str_construct;
using gowc::xml::str_destruct;

// xpath_sub values from recognizer v_action immediates (0x311880)
enum : s32 {
    kSubMultSimple = 0x36,
    kSubMultStar = 0x37,
    kSubMultDiv = 0x38,
    kSubMultMod = 0x39,
    kSubAddPlus = 0x27,
    kSubAddMinus = 0x28,
    kSubUnaryMinus = 0x35,
    kSubRelLt = 0x30,
    kSubRelGt = 0x31,
    kSubRelLe = 0x32,
    kSubRelGe = 0x33,
    kSubEqEqual = 0x21,
    kSubEqNotEqual = 0x22,
};

static Expression* clone_top(ExpressionStack* st) {
    Expression* top = expression_stack_top(st);
    auto* c = static_cast<Expression*>(mem::alloc(0x40));
    std::memset(c, 0, 0x40);
    ps3std::expression_copy(c, top);
    expression_stack_pop_n(st, 1);
    return c;
}

static void free_clone(Expression* e) {
    if (!e) return;
    ps3std::expression_destruct(e);
    mem::free_checked(e);
}

static Expression** make_arg2(Expression* a, Expression* b) {
    auto* args = static_cast<Expression**>(mem::alloc(8));
    args[0] = a;
    args[1] = b;
    return args;
}

static void free_arg2(Expression** args) {
    if (!args) return;
    free_clone(args[0]);
    free_clone(args[1]);
    mem::free_checked(args);
}

// @gow1 0030b5b0 @gow2 0035c468
void processor_execute_one(XPathProcessor* self, s32 /*expected_rule*/, bool skip_only) {
    StdString literal;
    str_construct(&literal);
    s32 action = 0, sub = 0, variable = 0;
    action_store_get(&self->actions, self->actions.position, &action, &sub, &variable, &literal);
    self->actions.position = s32(self->actions.position) - 1;

    if (u32(action) > 0xd0u) {
        str_destruct(&literal);
        return;
    }

    switch (action) {
    case kXcExpr:   // 14 - Expr ::= OrExpr
        processor_execute_one(self, kXcOrExpr, skip_only);
        break;

    case kXcPredicateExpr:  // 9
    case kXcArgument:       // 17
        processor_execute_one(self, kXcExpr, skip_only);
        break;

    case kXcOrExpr: {  // 21 - sub 0x2b simple / 0x2c 'or' (from recognizer v_action)
        if (sub == 0x2c) {
            processor_execute_one(self, kXcAndExpr, skip_only);
            Expression** args = nullptr;
            if (!skip_only) {
                args = static_cast<Expression**>(mem::alloc(8));
                std::memset(args, 0, 8);
                args[1] = clone_top(&self->stack);
            }
            processor_execute_one(self, kXcAndExpr, skip_only);
            if (!skip_only) {
                args[0] = clone_top(&self->stack);
                processor_op_or(self, args);
                free_arg2(args);
            }
        } else {
            processor_execute_one(self, kXcAndExpr, skip_only);
        }
        break;
    }

    case kXcAndExpr: {  // 22 - sub 0x2d simple / 0x2e 'and'
        if (sub == 0x2e) {
            processor_execute_one(self, kXcEqualityExpr, skip_only);
            if (skip_only) {
                processor_execute_one(self, kXcEqualityExpr, skip_only);
            } else {
                Expression** args = static_cast<Expression**>(mem::alloc(8));
                std::memset(args, 0, 8);
                args[1] = clone_top(&self->stack);
                processor_execute_one(self, kXcEqualityExpr, skip_only);
                args[0] = clone_top(&self->stack);
                processor_op_and(self, args);
                free_arg2(args);
            }
        } else {
            processor_execute_one(self, kXcEqualityExpr, skip_only);
        }
        break;
    }

    case kXcEqualityExpr: {  // 23
        processor_execute_one(self, kXcRelationalExpr, skip_only);
        if (sub == kSubEqEqual || sub == kSubEqNotEqual) {
            if (skip_only) {
                processor_execute_one(self, kXcRelationalExpr, skip_only);
            } else {
                Expression** args = static_cast<Expression**>(mem::alloc(8));
                std::memset(args, 0, 8);
                args[1] = clone_top(&self->stack);
                processor_execute_one(self, kXcRelationalExpr, skip_only);
                args[0] = clone_top(&self->stack);
                if (sub == kSubEqNotEqual) processor_op_not_equal(self, args);
                else processor_op_equal(self, args);
                free_arg2(args);
            }
        }
        break;
    }

    case kXcRelationalExpr: {  // 24
        processor_execute_one(self, kXcAdditiveExpr, skip_only);
        if (sub >= kSubRelLt && sub <= kSubRelGe) {
            if (skip_only) {
                processor_execute_one(self, kXcAdditiveExpr, skip_only);
            } else {
                Expression** args = static_cast<Expression**>(mem::alloc(8));
                std::memset(args, 0, 8);
                args[1] = clone_top(&self->stack);
                processor_execute_one(self, kXcAdditiveExpr, skip_only);
                args[0] = clone_top(&self->stack);
                processor_op_relational(self, args, u32(sub));
                free_arg2(args);
            }
        }
        break;
    }

    case kXcAdditiveExpr: {  // 25
        processor_execute_one(self, kXcMultiplicativeExpr, skip_only);
        if (sub == kSubAddPlus || sub == kSubAddMinus) {
            if (skip_only) {
                processor_execute_one(self, kXcMultiplicativeExpr, skip_only);
            } else {
                Expression** args = static_cast<Expression**>(mem::alloc(8));
                std::memset(args, 0, 8);
                args[1] = clone_top(&self->stack);
                processor_execute_one(self, kXcMultiplicativeExpr, skip_only);
                args[0] = clone_top(&self->stack);
                if (sub == kSubAddMinus) processor_op_subtract(self, args);
                else processor_op_add(self, args);
                free_arg2(args);
            }
        }
        break;
    }

    case kXcMultiplicativeExpr: {  // 26
        if (sub == kSubMultSimple) {
            processor_execute_one(self, kXcUnaryExpr, skip_only);
            break;
        }
        if (sub >= kSubMultStar && sub <= kSubMultMod) {
            processor_execute_one(self, kXcUnaryExpr, skip_only);
            if (skip_only) {
                processor_execute_one(self, kXcUnaryExpr, false);
            } else {
                Expression** args = static_cast<Expression**>(mem::alloc(8));
                std::memset(args, 0, 8);
                args[1] = clone_top(&self->stack);
                processor_execute_one(self, kXcUnaryExpr, false);
                args[0] = clone_top(&self->stack);
                processor_op_mul_div_mod(self, args, sub);
                free_arg2(args);
            }
        }
        break;
    }

    case kXcUnaryExpr: {  // 27
        if (sub == kSubUnaryMinus) {
            processor_execute_one(self, kXcUnaryExpr, skip_only);
            if (!skip_only) processor_op_unary_minus(self);
        } else {
            processor_execute_one(self, kXcUnionExpr, skip_only);
        }
        break;
    }

    case kXcUnionExpr:  // 18
        processor_execute_one(self, kXcPathExpr, skip_only);
        break;

    case kXcPathExpr:  // 19
        // location_path / filter / slash variants - delegate location vs filter by sub
        if (sub == 0x15 || sub == 0x16) processor_execute_one(self, kXcLocationPath, skip_only);
        else processor_execute_one(self, kXcFilterExpr, skip_only);
        break;

    case kXcFilterExpr:  // 20
        processor_execute_one(self, kXcPrimaryExpr, skip_only);
        break;

    case kXcPrimaryExpr: {  // 15
        // sub: variable / paren / literal / number / function
        if (sub >= 8 && sub <= 12) {
            // primary_expr_number or literal - binary inspects the literal string
            if (!skip_only && literal.c_str()[0]) {
                const char* s = literal.c_str();
                if (std::strchr(s, '.')) {
                    expression_stack_push_double(&self->stack, fn_003211ac(s, nullptr, 0));
                } else {
                    // integer or literal string
                    bool digits = true;
                    for (const char* p = s; *p; ++p) {
                        if (*p < '0' || *p > '9') {
                            if (!(*p == '-' && p == s)) {
                                digits = false;
                                break;
                            }
                        }
                    }
                    if (digits && *s) {
                        expression_stack_push_int(&self->stack, s32(fn_003211ac(s, nullptr, 0)), s);
                    } else {
                        Expression tmp{};
                        std::memset(&tmp, 0, sizeof(tmp));
                        str_construct(&tmp.string_value);
                        tmp.content_type = kContentString;
                        str_assign(&tmp.string_value, s);
                        expression_stack_push(&self->stack, &tmp);
                        str_destruct(&tmp.string_value);
                    }
                }
            }
        } else if (sub == 12 /*function_call approx*/) {
            processor_execute_one(self, kXcFunctionCall, skip_only);
        } else {
            processor_execute_one(self, kXcExpr, skip_only);  // paren expr
        }
        break;
    }

    case kXcFunctionCall: {  // 16
        // pop name + N argument expressions; call the function table
        if (!skip_only) {
            // binary walks arguments first via recursive execute; simplified: still stub the body
            processor_execute_function(self, &literal, u32(variable), nullptr);
        }
        break;
    }

    case kXcLocationPath:  // 1
        if (sub /*abs*/ ) processor_execute_one(self, kXcAbsoluteLocationPath, skip_only);
        else processor_execute_one(self, kXcRelativeLocationPath, skip_only);
        break;

    case kXcAbsoluteLocationPath:  // 2
        processor_execute_absolute(self, variable, /*do_it*/ 1, /*abbrev*/ 0);
        break;

    case kXcRelativeLocationPath:  // 3
    case kXcStep: {                // 4
        s32 scratch = 1;
        processor_execute_step(self, &scratch, skip_only ? 1 : 0);
        break;
    }

    case kXcAxisSpecifier:  // 5
        if (!skip_only && sub == 0x12) {
            expression_stack_push_int(&self->stack, 1, "axis specifier is at");
        }
        break;

    case kXcAxisName:   // 6
    case kXcNodeTest:   // 7
    case kXcNameTest:   // 37
    case kXcXmlQName:   // 206
    case kXcXmlPrefix:  // 207
    case kXcXmlLocalPart:  // 208
        // name pieces are consumed by execute_step; nothing to do on the value stack
        break;

    case kXcPredicate:  // 8
        processor_execute_one(self, kXcPredicateExpr, skip_only);
        break;

    default:
        break;
    }

    str_destruct(&literal);
}

}  // namespace gowc::xpath
