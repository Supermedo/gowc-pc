// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath string/number function bodies
// (concat, contains, starts-with, normalize-space, name, substring, sum).
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xpath/xpath.h"

extern "C" {
gowc::f64 fn_003211ac(const char* s, char** end, int base);  // strtod-ish
}

namespace gowc::xpath {

using gowc::xml::StdString;
using gowc::xml::str_append;
using gowc::xml::str_assign;
using gowc::xml::str_construct;
using gowc::xml::str_destruct;
using gowc::xml::TiXmlAttribute;
using gowc::xml::TiXmlNode;

// Forward: normalize-space transform lives in stream_normalize.cpp
StdString* string_normalize_space(StdString* out, const char* in);  // 0x315188

// concat(string, string, ...): join string-values and push.
// @gow1 00309b24 @gow2 0035a9dc
void processor_fn_concat(XPathProcessor* self, u32 nargs, Expression** args) {
    StdString acc;
    str_construct(&acc);
    if (nargs && args) {
        StdString piece;
        for (u32 i = 0; i < nargs; ++i) {
            expression_to_string(&piece, args[i]);
            str_append(&acc, piece.c_str());
            str_destruct(&piece);
        }
    }
    expression_stack_push_string(&self->stack, &acc);
    str_destruct(&acc);
}

// contains(haystack, needle) → bool.
// @gow1 00308aec @gow2 003599a4
void processor_fn_contains(XPathProcessor* self, u32 /*nargs*/, Expression** args) {
    StdString a, b;
    str_construct(&a);
    str_construct(&b);
    expression_to_string(&a, args[0]);
    expression_to_string(&b, args[1]);
    u8 ok = (std::strstr(a.c_str(), b.c_str()) != nullptr) ? 1 : 0;
    expression_stack_push_bool(&self->stack, ok);
    str_destruct(&b);
    str_destruct(&a);
}

// starts-with(string, prefix) → bool.
// @gow1 00308940 @gow2 003597f8
void processor_fn_starts_with(XPathProcessor* self, u32 /*nargs*/, Expression** args) {
    StdString a, b;
    str_construct(&a);
    str_construct(&b);
    expression_to_string(&a, args[0]);
    expression_to_string(&b, args[1]);
    u32 n = b.length();
    u8 ok = (a.length() >= n && std::strncmp(a.c_str(), b.c_str(), n) == 0) ? 1 : 0;
    expression_stack_push_bool(&self->stack, ok);
    str_destruct(&b);
    str_destruct(&a);
}

// normalize-space(string?) → string.
// @gow1 00309600 @gow2 0035a4b8
void processor_fn_normalize_space(XPathProcessor* self, u32 /*nargs*/, Expression** args) {
    StdString raw, norm;
    str_construct(&raw);
    expression_to_string(&raw, args[0]);
    string_normalize_space(&norm, raw.c_str());
    expression_stack_push_string(&self->stack, &norm);
    str_destruct(&norm);
    str_destruct(&raw);
}

// name(node-set?) → string (name of first node / attribute).
// @gow1 003097b4 @gow2 0035a66c
void processor_fn_name(XPathProcessor* self, u32 /*nargs*/, Expression** args) {
    StdString out;
    str_construct(&out);
    Expression* e = args[0];
    if (e && s32(e->content_type) == kContentNodeSet && u32(e->node_set.count) != 0) {
        void* p = e->node_set.nodes.get()[0].get();
        if (e->node_set.is_attrib.get() && e->node_set.is_attrib.get()[0]) {
            auto* a = static_cast<TiXmlAttribute*>(p);
            if (a) str_assign(&out, a->name.c_str());
        } else {
            auto* n = static_cast<TiXmlNode*>(p);
            if (n) str_assign(&out, n->value.c_str());
        }
    }
    expression_stack_push_string(&self->stack, &out);
    str_destruct(&out);
}

// substring(string, start[, length]) - 1-based start.
// @gow1 0030908c @gow2 00359f44
void processor_fn_substring(XPathProcessor* self, u32 nargs, Expression** args) {
    StdString src, out;
    str_construct(&src);
    str_construct(&out);
    expression_to_string(&src, args[0]);
    s32 start = expression_to_int(args[1]);  // 1-based
    s32 len = -1;
    if (nargs == 3) len = expression_to_int(args[2]);
    s32 n = s32(src.length());
    if (start >= 1 && start - 1 < n) {
        s32 begin = start - 1;
        s32 take = (len < 0) ? (n - begin) : len;
        if (take > n - begin) take = n - begin;
        if (take > 0) str_assign(&out, src.c_str() + begin, u32(take));
    }
    expression_stack_push_string(&self->stack, &out);
    str_destruct(&out);
    str_destruct(&src);
}

// Push a copy of `src` as a node-set expression (internal helper).
// @gow1 00309fa0 @gow2 0035ae58
void processor_push_node_set_copy(XPathProcessor* self, const NodeSet* src) {
    NodeSet tmp{};
    tmp.count = 0;
    tmp.nodes = nullptr;
    tmp.is_attrib = nullptr;
    if (src) {
        u32 n = src->count;
        for (u32 i = 0; i < n; ++i) {
            node_set_add(&tmp, src->nodes.get()[i].get(),
                         src->is_attrib.get() ? src->is_attrib.get()[i] : 0);
        }
    }
    expression_stack_push_node_set(&self->stack, &tmp);
    if (u32(tmp.count) != 0) {
        if (tmp.nodes) mem::free_checked(tmp.nodes.get());
        if (tmp.is_attrib) mem::free_checked(tmp.is_attrib.get());
    }
}

// string-length(string?) → int.
// @gow1 00308868 @gow2 00359720
void processor_fn_string_length(XPathProcessor* self, u32 /*nargs*/, Expression** args) {
    StdString s;
    str_construct(&s);
    expression_to_string(&s, args[0]);
    expression_stack_push_int(&self->stack, s32(s.length()), "string-length");
    str_destruct(&s);
}

// text(): concatenate TEXT children of the context node.
// @gow1 0030a8d0 @gow2 0035b788
void processor_fn_text(XPathProcessor* self) {
    StdString acc;
    str_construct(&acc);
    TiXmlNode* ctx = self->context_node.get();
    if (ctx) {
        for (TiXmlNode* n = ctx->firstChild.get(); n; n = n->next.get()) {
            if (s32(n->type) != xml::NODE_TEXT) continue;
            str_append(&acc, n->value.c_str());
        }
    }
    expression_stack_push_string(&self->stack, &acc);
    str_destruct(&acc);
}

// sum(node-set) → number (int if all integral-looking, else double).
// @gow1 00308c90 @gow2 00359b48
void processor_fn_sum(XPathProcessor* self, u32 /*nargs*/, Expression** args) {
    Expression* e = args[0];
    NodeSet* ns = &e->node_set;
    if (u32(ns->count) > 1) node_set_sort_by_document_order(ns);

    s32 iacc = 0;
    f64 dacc = 0.0;
    bool any_float = false;
    u32 n = ns->count;
    for (u32 i = 0; i < n; ++i) {
        const char* s = "";
        void* p = ns->nodes.get()[i].get();
        if (ns->is_attrib.get() && ns->is_attrib.get()[i]) {
            auto* a = static_cast<TiXmlAttribute*>(p);
            if (a) s = a->value.c_str();
        } else {
            auto* node = static_cast<TiXmlNode*>(p);
            if (node) s = node->value.c_str();
        }
        // binary also runs an int parse path; keep a simple strtod + int accumulate
        char* end = nullptr;
        f64 v = fn_003211ac(s, &end, 0);
        dacc += v;
        // detect a '.' in the text → float result
        if (std::strchr(s, '.') != nullptr) any_float = true;
        iacc += s32(v);
    }
    if (any_float) expression_stack_push_double(&self->stack, dacc);
    else expression_stack_push_int(&self->stack, iacc, "sum");
}

}  // namespace gowc::xpath
