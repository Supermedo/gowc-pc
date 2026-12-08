// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath xpath_processor compute
// wrappers that call processor_evaluate and project the result.
#include <cstring>

#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::StdString;
using gowc::xml::str_construct;
using gowc::xml::str_destruct;

static void eval_into(Expression* scratch, XPathProcessor* self) {
    std::memset(scratch, 0, sizeof(Expression));
    scratch->string_value.res = 0xf;
    scratch->content_type = kContentEmpty;
    processor_evaluate(scratch, self);
}

// @gow1 0030f324 @gow2 003601dc
u32 processor_compute_node_set_size(XPathProcessor* self) {
    Expression scratch{};
    eval_into(&scratch, self);
    ps3std::expression_destruct(&scratch);
    u32 n = 0;
    if (s32(self->result.content_type) == kContentNodeSet) n = self->result.node_set.count;
    return n;
}

// @gow1 0030ed74 @gow2 0035fc2c
f64 processor_compute_double(XPathProcessor* self) {
    Expression scratch{};
    eval_into(&scratch, self);
    f64 v = expression_to_double(&scratch);
    ps3std::expression_destruct(&scratch);
    return v;
}

// @gow1 0030eecc @gow2 0035fd84
s32 processor_compute_int(XPathProcessor* self) {
    Expression scratch{};
    eval_into(&scratch, self);
    s32 v = expression_to_int(&scratch);
    ps3std::expression_destruct(&scratch);
    return v;
}

// @gow1 0030f018 @gow2 0035fed0
StdString* processor_compute_string(StdString* out, XPathProcessor* self) {
    str_construct(out);
    Expression scratch{};
    eval_into(&scratch, self);
    expression_to_string(out, &scratch);
    ps3std::expression_destruct(&scratch);
    return out;
}

// @gow1 0030f168 @gow2 00360020
NodeSet* processor_compute_node_set(NodeSet* out, XPathProcessor* self) {
    std::memset(out, 0, sizeof(NodeSet));
    Expression scratch{};
    eval_into(&scratch, self);
    if (s32(scratch.content_type) == kContentNodeSet) node_set_copy(out, &scratch.node_set);
    ps3std::expression_destruct(&scratch);
    return out;
}

}  // namespace gowc::xpath
