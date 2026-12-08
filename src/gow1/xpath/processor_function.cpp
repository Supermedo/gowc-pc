// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath xpath_processor::v_execute_function
// (0x30aa00). Name → built-in dispatch; bodies reuse the small op helpers already decompiled.
#include <cstring>

#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::StdString;

void processor_fn_concat(XPathProcessor* self, u32 nargs, Expression** args);
void processor_fn_contains(XPathProcessor* self, u32 nargs, Expression** args);
void processor_fn_starts_with(XPathProcessor* self, u32 nargs, Expression** args);
void processor_fn_normalize_space(XPathProcessor* self, u32 nargs, Expression** args);
void processor_fn_name(XPathProcessor* self, u32 nargs, Expression** args);
void processor_fn_substring(XPathProcessor* self, u32 nargs, Expression** args);
void processor_fn_string_length(XPathProcessor* self, u32 nargs, Expression** args);
void processor_fn_sum(XPathProcessor* self, u32 nargs, Expression** args);
void processor_fn_text(XPathProcessor* self);

static bool name_eq(const StdString* s, const char* lit, u32 lit_len) {
    if (s->length() != lit_len) return false;
    return std::memcmp(s->c_str(), lit, lit_len) == 0;
}

// @gow1 0030aa00 @gow2 0035b8b8
void processor_execute_function(XPathProcessor* self, StdString* name, u32 nargs, Expression** args) {
    if (name->length() == 0) return;

    if (name_eq(name, "ceiling", 7)) {
        processor_fn_ceiling(self, nullptr, args);
        return;
    }
    if (name_eq(name, "concat", 6)) {
        processor_fn_concat(self, nargs, args);
        return;
    }
    if (name_eq(name, "contains", 8)) {
        processor_fn_contains(self, nargs, args);
        return;
    }
    if (name_eq(name, "count", 5)) {
        u32 n = 0;
        if (nargs && args && args[0] && s32(args[0]->content_type) == kContentNodeSet)
            n = args[0]->node_set.count;
        expression_stack_push_int(&self->stack, s32(n), "count");
        return;
    }
    if (name_eq(name, "false", 5)) {
        processor_fn_false(self);
        return;
    }
    if (name_eq(name, "floor", 5)) {
        processor_fn_floor(self, nullptr, args);
        return;
    }
    if (name_eq(name, "last", 4)) {
        processor_fn_last(self);
        return;
    }
    if (name_eq(name, "name", 4)) {
        processor_fn_name(self, nargs, args);
        return;
    }
    if (name_eq(name, "normalize-space", 15)) {
        processor_fn_normalize_space(self, nargs, args);
        return;
    }
    if (name_eq(name, "not", 3)) {
        processor_op_not(self, nullptr, args);
        return;
    }
    if (name_eq(name, "position", 8)) {
        processor_fn_position(self);
        return;
    }
    if (name_eq(name, "starts-with", 11)) {
        processor_fn_starts_with(self, nargs, args);
        return;
    }
    if (name_eq(name, "string-length", 13)) {
        processor_fn_string_length(self, nargs, args);
        return;
    }
    if (name_eq(name, "substring", 9)) {
        processor_fn_substring(self, nargs, args);
        return;
    }
    if (name_eq(name, "sum", 3)) {
        processor_fn_sum(self, nargs, args);
        return;
    }
    if (name_eq(name, "text", 4)) {
        processor_fn_text(self);
        return;
    }
    if (name_eq(name, "true", 4)) {
        processor_fn_true(self);
        return;
    }
}

}  // namespace gowc::xpath
