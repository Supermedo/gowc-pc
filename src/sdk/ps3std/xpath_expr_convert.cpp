// SuperMedo God of War Collection PC - TinyXPath expression value converters that spill into the
// C++-library map range (0x3184f8+). Kept under ps3std per ownership; logic matches TinyXPath.
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xpath/xpath.h"

extern "C" {
gowc::f64 fn_003211ac(const char* s, char** end, long* err);   // _Stod / strtod
gowc::s32 fn_00321c88(const char* s, char** end, int base);    // strtol
}

namespace gowc::xpath {

using gowc::xml::StdString;
using gowc::xml::TiXmlAttribute;
using gowc::xml::TiXmlNode;
using gowc::xml::str_assign;
using gowc::xml::str_construct;

static u8 nonzero_u32(u32 v) {
    // PS3: srawi/xor/subf/srwi - 1 if v != 0, else 0.
    s32 sign = s32(v) >> 31;
    return u8(u32(sign - (sign ^ s32(v))) >> 31);
}

// expression → string (constructs `out`, then fills from content_type).
// @gow1 003184f8 @gow2 003689d0
StdString* expression_to_string(StdString* out, Expression* e) {
    str_construct(out);
    if (!e) return out;
    u32 type = u32(e->content_type);
    if (type > 4) return out;

    switch (s32(type)) {
    case kContentBool:
        str_assign(out, e->bool_value ? "true" : "false");
        break;
    case kContentString:
        if (out != &e->string_value) str_assign(out, &e->string_value);
        break;
    case kContentInt:
        string_from_int(out, s32(e->int_value));
        break;
    case kContentDouble:
        string_from_double(out, f64(e->double_value));
        break;
    case kContentNodeSet: {
        NodeSet* ns = &e->node_set;
        if (u32(ns->count) == 0) break;
        node_set_sort_by_document_order(ns);
        if (u32(ns->count) == 0) break;
        u8 is_attr = ns->is_attrib.get() ? ns->is_attrib.get()[0] : 0;
        void* first = ns->nodes.get() ? ns->nodes.get()[0].get() : nullptr;
        if (!first) break;
        if (is_attr) {
            auto* a = static_cast<TiXmlAttribute*>(first);
            str_assign(out, &a->value);
        } else {
            auto* n = static_cast<TiXmlNode*>(first);
            str_assign(out, &n->value);
        }
        break;
    }
    default:
        break;
    }
    return out;
}

// expression → double (XPath number()).
// @gow1 003190e4 @gow2 003695bc
f64 expression_to_double(Expression* e) {
    if (!e) return 0.0;
    s32 t = e->content_type;
    if (t == kContentInt) return f64(s32(e->int_value));
    if (t == kContentDouble) return f64(e->double_value);
    if (t == kContentBool) return e->bool_value ? 1.0 : 0.0;

    StdString tmp;
    expression_to_string(&tmp, e);
    const char* p = tmp.c_str();
    f64 v = fn_003211ac(p, nullptr, nullptr);
    if (u32(tmp.res) > 0xf) mem::free_checked(tmp.bx.ptr.get());
    return v;
}

// expression → int (XPath floor(number()) style via strtol / cast).
// @gow1 00319218 @gow2 003696f0
s32 expression_to_int(Expression* e) {
    if (!e) return 0;
    s32 t = e->content_type;
    if (t == kContentInt) return s32(e->int_value);
    if (t == kContentDouble) return s32(f64(e->double_value));
    if (t == kContentBool) return s32(e->bool_value);

    StdString tmp;
    expression_to_string(&tmp, e);
    const char* p = tmp.c_str();
    s32 v = fn_00321c88(p, nullptr, 10);
    if (u32(tmp.res) > 0xf) mem::free_checked(tmp.bx.ptr.get());
    return v;
}

// expression → bool (XPath boolean()).
// Double case matches the binary: returns 1 iff value == 0.0 (inverted vs XPath 1.0 / TinyXPath upstream).
// @gow1 00319338 @gow2 00369810
u8 expression_to_bool(Expression* e) {
    if (!e) return 0;
    u32 type = u32(e->content_type);
    if (type > 4) return 0;
    switch (s32(type)) {
    case kContentBool:
        return e->bool_value;
    case kContentString:
        return nonzero_u32(u32(e->string_value.size));
    case kContentInt:
        return nonzero_u32(u32(e->int_value));
    case kContentDouble:
        // Binary: li r3,1; fcmpu; beq keep; li r3,0 - true when equal to +0.0.
        return f64(e->double_value) == 0.0 ? 1 : 0;
    case kContentNodeSet:
        return nonzero_u32(u32(e->node_set.count));
    default:
        return 0;
    }
}

}  // namespace gowc::xpath

extern "C" {
void fn_003184f8(gowc::xml::StdString* out, gowc::xpath::Expression* e) {
    gowc::xpath::expression_to_string(out, e);
}
gowc::f64 fn_003190e4(gowc::xpath::Expression* e) { return gowc::xpath::expression_to_double(e); }
gowc::s32 fn_00319218(gowc::xpath::Expression* e) { return gowc::xpath::expression_to_int(e); }
gowc::u8 fn_00319338(gowc::xpath::Expression* e) { return gowc::xpath::expression_to_bool(e); }
}
