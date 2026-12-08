// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath equality helper (action '=' / '!=').
#include <cstring>

#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::str_construct;
using gowc::xml::str_destruct;

void processor_equal_nodeset(XPathProcessor* self, Expression* ns_expr, Expression* other);

// Compare two values for XPath '=' and push a bool. `args` is {left, right}.
// @gow1 0030a5f0 @gow2 0035b4a8
void processor_op_equal(XPathProcessor* self, Expression** args) {
    Expression* a = args[0];
    Expression* b = args[1];
    s32 ta = a->content_type;
    s32 tb = b->content_type;

    if (ta == kContentNodeSet) {
        processor_equal_nodeset(self, a, b);
        return;
    }
    if (tb == kContentNodeSet) {
        processor_equal_nodeset(self, b, a);
        return;
    }

    u8 eq = 0;
    if (ta == kContentBool || tb == kContentBool) {
        u8 ba = expression_to_bool(a);
        u8 bb = expression_to_bool(b);
        eq = ((ba ^ bb) == 0) ? 1 : 0;
    } else if (ta == kContentInt || tb == kContentInt || ta == kContentDouble || tb == kContentDouble) {
        eq = (expression_to_double(a) == expression_to_double(b)) ? 1 : 0;
    } else {
        xml::StdString sa, sb;
        str_construct(&sa);
        str_construct(&sb);
        expression_to_string(&sa, a);
        expression_to_string(&sb, b);
        u32 na = sa.size, nb = sb.size;
        u32 n = na < nb ? na : nb;
        int cmp = n ? std::memcmp(sa.c_str(), sb.c_str(), n) : 0;
        if (cmp == 0) eq = (na == nb) ? 1 : 0;
        str_destruct(&sb);
        str_destruct(&sa);
    }
    expression_stack_push_bool(&self->stack, eq);
}

}  // namespace gowc::xpath
