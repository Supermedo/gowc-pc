// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath expression stack (unit 133).
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

// @gow1 00307388 @gow2 00358240 @gow1 00307380 @gow2 00358238 @gow1 002167d4 @gow2 00011a44 @gow2 001684d0 @gow2 001684d8 @gow1 002167dc @gow1 0041e194 @gow2 0046d0cc @gow1 0041e1fc @gow2 0046d134 @gow1 0041e204 @gow2 0046d13c @gow1 0041e578 @gow2 0046d4b0 @gow1 00426b90 @gow2 00475ac8 @gow1 00426c10 @gow2 00475b48 @gow1 00426c18 @gow2 00475b50 @gow1 00426fb4 @gow2 00475eec  TinyXPath's execution_error(code) constructor (in the xml unit); the game is built
// without exceptions, so the callers build one and drop it
void error_construct(s32* err, s32 code) { *err = code; }

// @gow1 0030f390 @gow2 00360248 @gow1 0030f3a0 @gow2 00360258
void expression_stack_construct(ExpressionStack* self) {
    self->count = 0;
    self->top = nullptr;
}

// Walk `index` links from the top (0 = top).
// @gow1 0030f3b0 @gow2 00360268
Expression* expression_stack_at(ExpressionStack* self, u32 index) {
    Expression* e = self->top;
    for (u32 n = index; n != 0; --n) e = e->next;
    return e;
}

// @gow1 0030f4a4 @gow2 0036035c
Expression* expression_stack_top(ExpressionStack* self) {
    if (self->top) return self->top;
    s32 err = 0;
    error_construct(&err, 0x22);
    return self->top;
}

// @gow1 0030f508 @gow2 003603c0
s32 expression_stack_top_as_int(ExpressionStack* self) {
    if (self->top) return expression_to_int(self->top);
    s32 err = 0;
    error_construct(&err, 0x22);
    return expression_to_int(self->top);
}

// Pop the top expression and free it.
// @gow1 0030f584 @gow2 0036043c
void expression_stack_pop(ExpressionStack* self) {
    if (s32(self->count) == 0) {
        s32 err = 0;
        error_construct(&err, 0x23);
    }
    Expression* e = self->top;
    if (!e) {
        s32 err = 0;
        error_construct(&err, 0x24);
        e = self->top;
    }
    self->top = e->next;
    if (u32(e->node_set.count) != 0) {
        if (e->node_set.nodes) mem::free_checked(e->node_set.nodes.get());
        if (u32(e->node_set.count) != 0 && e->node_set.is_attrib) {
            mem::free_checked(e->node_set.is_attrib.get());
        }
    }
    e->node_set.count = 0;
    e->node_set.is_attrib = nullptr;
    e->node_set.nodes = nullptr;
    if (u32(e->string_value.res) > 0xf) mem::free_checked(e->string_value.bx.ptr.get());
    e->string_value.res = 0xf;
    e->string_value.bx.buf[0] = 0;
    e->string_value.size = 0;
    mem::free_checked(e);
    self->count = s32(self->count) - 1;
}

// @gow1 0030f6b8 @gow2 00360570
void expression_stack_pop_n(ExpressionStack* self, s32 n) {
    if (n != 0) {
        for (s32 i = 0; i != n; ++i) expression_stack_pop(self);
    }
}

// @gow1 0030f718 @gow2 003605d0 @gow1 0030f76c @gow2 00360624
void expression_stack_clear(ExpressionStack* self) {
    while (self->top) expression_stack_pop(self);
}

// Pop the top as a node-set into `out` (copies the set, then frees the expression).
// @gow1 0030f7c4 @gow2 0036067c
NodeSet* expression_stack_pop_node_set(NodeSet* out, ExpressionStack* self) {
    out->count = 0;
    out->nodes = nullptr;
    out->is_attrib = nullptr;
    Expression* e = self->top;
    if (!e) {
        s32 err = 0;
        error_construct(&err, 0x22);
        e = self->top;
    }
    node_set_copy(out, &e->node_set);
    expression_stack_pop(self);
    return out;
}

// Pop the top as a bool (and free it).
// @gow1 0030f894 @gow2 0036074c
u8 expression_stack_pop_bool(ExpressionStack* self) {
    Expression* e = self->top;
    if (!e) {
        s32 err = 0;
        error_construct(&err, 0x22);
        e = self->top;
    }
    u8 v = expression_to_bool(e);
    expression_stack_pop(self);
    return v;
}

// Pop the top as an int (and free it).
// @gow1 0030f938 @gow2 003607f0
s32 expression_stack_pop_int(ExpressionStack* self) {
    Expression* e = self->top;
    if (!e) {
        s32 err = 0;
        error_construct(&err, 0x22);
        e = self->top;
    }
    s32 v = expression_to_int(e);
    expression_stack_pop(self);
    return v;
}

static void expression_init_scratch(Expression* e, s32 type) {
    std::memset(e, 0, sizeof(Expression));
    e->string_value.res = 0xf;
    e->content_type = type;
}

static void expression_scratch_tidy(Expression* e) {
    if (u32(e->node_set.count) != 0) {
        if (e->node_set.nodes) mem::free_checked(e->node_set.nodes.get());
        if (e->node_set.is_attrib) mem::free_checked(e->node_set.is_attrib.get());
    }
    if (u32(e->string_value.res) > 0xf) mem::free_checked(e->string_value.bx.ptr.get());
}

// @gow1 0031068c @gow2 00361544
void expression_stack_push_double(ExpressionStack* self, f64 value) {
    Expression tmp;
    expression_init_scratch(&tmp, kContentDouble);
    tmp.double_value = value;
    expression_stack_push(self, &tmp);
    expression_scratch_tidy(&tmp);
}

// @gow1 00310824 @gow2 003616dc
void expression_stack_push_int(ExpressionStack* self, s32 value, const char* /*name*/) {
    Expression tmp;
    expression_init_scratch(&tmp, kContentInt);
    tmp.int_value = value;
    expression_stack_push(self, &tmp);
    expression_scratch_tidy(&tmp);
}

// @gow1 00311284 @gow2 0036213c
void expression_stack_push_bool(ExpressionStack* self, u8 value) {
    Expression tmp;
    expression_init_scratch(&tmp, kContentBool);
    tmp.bool_value = value;
    expression_stack_push(self, &tmp);
    expression_scratch_tidy(&tmp);
}

}  // namespace gowc::xpath
