// SuperMedo God of War Collection PC - TinyXPath helpers that live at 0x443bf8+ (ps3std range).
#include <cstring>

#include "gow1/assets/std_error.h"
#include "gow1/mem/heap.h"
#include "gow1/xml/std_string.h"
#include "gow1/xpath/xpath.h"
#include "sdk/cxxrt.h"

extern "C" {
void fn_0033972c(const gowc::xml::StdString* s);
void fn_00339e04(const gowc::xml::StdString* s);
void* fn_0031c028(void* dst, const void* src, gowc::u32 n);  // memcpy
}

namespace gowc::ps3std {
namespace {

using xml::StdString;
using xml::TiXmlNode;
using xml::str_assign;
using xml::str_construct;
using xml::str_destruct;
using xpath::Expression;
using xpath::ExpressionStack;
using xpath::NodeSet;
using xpath::XPathProcessor;
using xpath::XPathStream;
using xpath::kContentBool;
using xpath::kContentDouble;
using xpath::kContentInt;
using xpath::kContentNodeSet;
using xpath::kContentString;

bool name_is_star(const StdString* name) {
    if (!name) return false;
    u32 n = name->length();
    if (n == 0) return false;
    const char* p = name->c_str();
    return n == 1 && p[0] == '*';
}

// Grow helper mirroring Dinkumware _Grow for append.
bool string_grow(StdString* s, u32 newsize) {
    if (newsize >= 0xffffffffu) {
        fn_0033972c(s);
        return false;
    }
    u32 res = s->res;
    if (newsize <= res) return true;
    u32 prefer = newsize | 0xf;
    u32 half = res >> 1;
    if (prefer != 0xffffffffu && prefer / 3 < half && res <= u32(-s32(half) - 2)) prefer = res + half;
    char* neu = static_cast<char*>(mem::alloc_aligned(prefer + 1, 1));
    u32 old = s->size;
    if (old) std::memcpy(neu, s->myptr(), old);
    if (res >= StdString::kBufSize) mem::free_checked(s->bx.ptr.get());
    s->bx.ptr = neu;
    s->res = prefer;
    s->eos(old);
    return true;
}

}  // namespace

// Add node when name is "*" or equals node->value.
// @gow1 00443bf8 @gow2 00488f90
void node_set_add_if_named(NodeSet* ns, TiXmlNode* node, StdString* name) {
    if (!ns || !node) return;
    if (name && name->length() != 0) {
        if (name_is_star(name)) {
            xpath::node_set_add(ns, node, 0);
            return;
        }
        const char* want = name->c_str();
        const char* have = node->value.c_str();
        if (std::strcmp(have, want) != 0) return;
    } else if (name && name->length() == 0) {
        // empty name: still strcmp against node value (only empty matches)
        if (std::strcmp(node->value.c_str(), "") != 0) return;
    }
    xpath::node_set_add(ns, node, 0);
}

// Expression copy (content_type switch).
// @gow1 00443d40 @gow2 004890d8
void expression_copy(Expression* dst, Expression* src) {
    assets::string_tidy(reinterpret_cast<ps3std::string*>(&dst->string_value), false, 0);
    s32 t = src->content_type;
    dst->content_type = t;
    dst->node_set.count = 0;
    dst->node_set.nodes = nullptr;
    dst->node_set.is_attrib = nullptr;
    if (u32(t) > 4) return;
    switch (t) {
    case kContentBool:
        dst->bool_value = src->bool_value;
        break;
    case kContentString:
        assets::string_assign(reinterpret_cast<ps3std::string*>(&dst->string_value),
                              reinterpret_cast<const ps3std::string*>(&src->string_value), 0, StdString::npos);
        break;
    case kContentInt:
        dst->int_value = src->int_value;
        break;
    case kContentDouble:
        dst->double_value = f64(src->double_value);
        break;
    case kContentNodeSet:
        xpath::node_set_copy(&dst->node_set, &src->node_set);
        break;
    default:
        break;
    }
}

// basic_string::operator+=(const char*) / append(cstr).
// @gow1 00443eb8 @gow2 00489250
StdString* string_append_cstr(StdString* s, const char* p) {
    if (!s) return s;
    if (!p) p = "";
    u32 add = u32(std::strlen(p));
    // Self-overlap: if p points into s, convert to offset and re-resolve after grow.
    const char* base = s->myptr();
    u32 size = s->size;
    if (p >= base && p < base + size) {
        u32 off = u32(p - base);
        if (StdString::npos - size <= add) fn_0033972c(s);
        u32 neu = size + add;
        if (!string_grow(s, neu)) return s;
        std::memcpy(s->myptr() + size, s->myptr() + off, add);
        s->eos(neu);
        return s;
    }
    if (StdString::npos - size <= add) fn_0033972c(s);
    u32 neu = size + add;
    if (add == 0) {
        if (neu == 0) {
            s->eos(0);
        }
        return s;
    }
    if (!string_grow(s, neu)) return s;
    std::memcpy(s->myptr() + size, p, add);
    s->eos(neu);
    return s;
}

// Push a StdString copy onto the processor expression stack.
// @gow1 00444400 @gow1 00444550 @gow2 00489798
void processor_push_string_copy(XPathProcessor* self, const StdString* src) {
    StdString tmp;
    str_construct(&tmp);
    if (src) str_assign(&tmp, src);
    xpath::expression_stack_push_string(&self->stack, &tmp);
    str_destruct(&tmp);
}

// Expression destructor (no free of the Expression itself).
// @gow1 004446c0 @gow2 00489a58
void expression_destruct(Expression* e) {
    if (!e) return;
    if (u32(e->node_set.count) != 0) {
        if (e->node_set.nodes) mem::free_checked(e->node_set.nodes.get());
        if (e->node_set.is_attrib) mem::free_checked(e->node_set.is_attrib.get());
    }
    e->node_set.count = 0;
    e->node_set.nodes = nullptr;
    e->node_set.is_attrib = nullptr;
    assets::string_tidy(reinterpret_cast<ps3std::string*>(&e->string_value), true, 0);
}

// ---- xpath_stream (vtable 0x4d9978): its destructors delete the token tree (through the tree's vtable
// slot 1) and free the copy of the expression text

struct XPathStreamVt {
    void (*dtor)(XPathStream* s);       // 0x00
    void (*destroy)(XPathStream* s);    // 0x04
    void (*_08)(XPathStream* s);        // 0x08 pure
    void (*_0c)(XPathStream* s);        // 0x0c pure
};
static void stream_destruct(XPathStream* s);
static void stream_destroy(XPathStream* s);
static void stream_pure(XPathStream*) { sdk::pure_virtual_called(); }
static const XPathStreamVt g_xpath_stream_vt = {   // @gow1 004d9978 @gow2 00518638
    stream_destruct, stream_destroy, stream_pure, stream_pure,
};

static void stream_destruct_body(XPathStream* s) {
    s->vt = &g_xpath_stream_vt;
    if (void* token_tree = s->token_tree.get()) {
        u32 vt = *reinterpret_cast<be<u32>*>(token_tree);
        auto del = reinterpret_cast<void (*)(void*)>(uintptr_t(*ptr<be<u32>>(vt + 4)));
        if (del) del(token_tree);
    }
    if (s->xpath_buf) mem::free_checked(s->xpath_buf.get());
}
// @gow1 0041b1f8 @gow2 0046a130
static void stream_destruct(XPathStream* s) { stream_destruct_body(s); }
// @gow1 0041b164 @gow2 0046a09c
static void stream_destroy(XPathStream* s) {
    stream_destruct_body(s);
    mem::free_checked(s);
}

// XPathProcessor deleting / non-deleting destructors.
static void processor_tear_down(XPathProcessor* self) {
    // vt at 0x4da0c0 during dtor body
    expression_destruct(&self->result);
    xml::action_store_destruct(&self->actions);
    xpath::expression_stack_clear(&self->stack);
    stream_destruct_body(&self->stream);   // (the base destructor, inlined)
}

// @gow1 00444768 @gow2 00489b00
void processor_destroy(XPathProcessor* self) {
    processor_tear_down(self);
    mem::free_checked(self);
}

// @gow1 00444838 @gow2 00489bd0
void processor_destruct(XPathProcessor* self) { processor_tear_down(self); }

}  // namespace gowc::ps3std

extern "C" {

void fn_00443bf8(gowc::xpath::NodeSet* ns, gowc::xml::TiXmlNode* node, gowc::xml::StdString* name) {
    gowc::ps3std::node_set_add_if_named(ns, node, name);
}
void fn_00443d40(gowc::xpath::Expression* dst, gowc::xpath::Expression* src) {
    gowc::ps3std::expression_copy(dst, src);
}
gowc::xml::StdString* fn_00443eb8(gowc::xml::StdString* s, const char* p) {
    return gowc::ps3std::string_append_cstr(s, p);
}
void fn_00444400(gowc::xpath::XPathProcessor* self, gowc::xml::StdString* src) {
    gowc::ps3std::processor_push_string_copy(self, src);
}
// Mid-body label of 0x444400 (functions.tsv split); real entry is tagged above.
// @gow1 00444550
void fn_00444550() {}
void fn_004446c0(gowc::xpath::Expression* e) { gowc::ps3std::expression_destruct(e); }
void fn_00444768(gowc::xpath::XPathProcessor* self) { gowc::ps3std::processor_destroy(self); }
void fn_00444838(gowc::xpath::XPathProcessor* self) { gowc::ps3std::processor_destruct(self); }

// Token-tree node vt slots (lock/unlock style); call through child at +0x14.
// @gow1 004448f0 @gow2 00489c88
void fn_004448f0(void* self) {
    using gowc::u32;
    using gowc::u8;
    void* child = *reinterpret_cast<gowc::bep<void>*>(reinterpret_cast<u8*>(self) + 0x14);
    if (!child) return;
    u32 vt = *reinterpret_cast<gowc::be<u32>*>(child);
    auto fn = reinterpret_cast<void (*)(void*)>(uintptr_t(*gowc::ptr<gowc::be<u32>>(vt + 8)));
    if (fn) fn(child);
}
// @gow1 00444934 @gow2 00489ccc
gowc::u32 fn_00444934(void* self) {
    using gowc::u32;
    using gowc::u8;
    void* child = *reinterpret_cast<gowc::bep<void>*>(reinterpret_cast<u8*>(self) + 0x14);
    if (!child) return 0;
    u32 vt = *reinterpret_cast<gowc::be<u32>*>(child);
    auto fn = reinterpret_cast<gowc::u32 (*)(void*)>(uintptr_t(*gowc::ptr<gowc::be<u32>>(vt + 0xc)));
    return fn ? fn(child) : 0;
}

}
