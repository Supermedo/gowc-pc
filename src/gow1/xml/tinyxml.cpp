// SuperMedo God of War Collection PC - decompiled GOW1: tinyxml.cpp, first half (0x2f50e0..0x2fac68).
//
// Navigation by name, element printing and streaming, node/element/attribute construction and
// destruction, the attribute accessors of TiXmlElement and the copy functions of the simple nodes.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xml/iostream.h"
#include "gow1/xml/tinyxml.h"

namespace gowc::xml {

// ---------------------------------------------------------------------------------------------- attributes

// @gow1 002f50e0 @gow2 00345f98
TiXmlAttribute* attribute_set_find(TiXmlAttributeSet* self, const StdString* name) {
    TiXmlAttribute* sentinel = &self->sentinel;
    for (TiXmlAttribute* node = sentinel->next; node != sentinel; node = node->next) {
        if (str_compare(&node->name, name) == 0) return node;
    }
    return nullptr;
}

// atof(value)
// @gow1 002f55c8 @gow2 00346480
double attribute_double_value(const TiXmlAttribute* self) { return std::atof(self->value.c_str()); }

// atoi(value)
// @gow1 002f5610 @gow2 003464c8
int attribute_int_value(const TiXmlAttribute* self) { return std::atoi(self->value.c_str()); }

// ---------------------------------------------------------------------------------------------- printing

static void print_indent(File* cfile, s32 depth) {
    for (s32 i = 0; i < depth; ++i) fn_0031bb88("    ", 1, 4, cfile);   // fprintf(cfile, "    ")
}

// <name attr="..."> children </name>; a lone text child stays on the element's line
// @gow1 002f52a0 @gow2 00346158
void element_print(const TiXmlBase* self, File* cfile, s32 depth) {
    auto* e = static_cast<const TiXmlElement*>(self);
    print_indent(cfile, depth);
    fn_00324568(cfile, "<%s", e->value.c_str());

    const TiXmlAttributeSet* set = &e->attributeSet;
    const TiXmlAttribute* first = set->sentinel.next;   // attributeSet.First()
    const TiXmlAttribute* attrib = first == &set->sentinel ? nullptr : first;
    for (; attrib; attrib = attribute_next(attrib)) {
        fn_0031b5a4(' ', cfile);
        print(attrib, cfile, depth);
    }

    if (!e->firstChild) {
        fn_0031bb88(" />", 1, 3, cfile);
    } else if (e->firstChild.get() == e->lastChild.get() && to_text(e->firstChild.get())) {
        fn_0031b5a4('>', cfile);
        print(e->firstChild.get(), cfile, depth + 1);
        fn_00324568(cfile, "</%s>", e->value.c_str());
    } else {
        fn_0031b5a4('>', cfile);
        for (TiXmlNode* node = e->firstChild; node; node = node->next) {
            if (!to_text(node)) fn_0031b5a4('\n', cfile);
            print(node, cfile, depth + 1);
        }
        fn_0031b5a4('\n', cfile);
        print_indent(cfile, depth);
        fn_00324568(cfile, "</%s>", e->value.c_str());
    }
}

// ---------------------------------------------------------------------------------------------- navigation

// Adds a clone of add_this as the last child
// @gow1 002f565c @gow2 00346514
TiXmlNode* node_insert_end_child(TiXmlNode* self, const TiXmlNode* add_this) {
    TiXmlNode* node = clone(add_this);
    if (!node) return nullptr;
    TiXmlNode* last = self->lastChild;
    node->parent = self;
    node->next = nullptr;
    node->prev = last;
    if (!last) {
        self->firstChild = node;
    } else {
        last->next = node;
    }
    self->lastChild = node;
    return node;
}

// @gow1 002f56ec @gow2 003465a4
const TiXmlElement* node_first_child_element(const TiXmlNode* self, const char* value) {
    for (const TiXmlNode* node = node_first_child(self, value); node; node = node_next_sibling(node, value)) {
        if (to_element(node)) return to_element(node);
    }
    return nullptr;
}

// @gow1 002f5c98 @gow2 00346b50
TiXmlElement* node_first_child_element(TiXmlNode* self, const char* value) {
    for (TiXmlNode* node = node_first_child(self, value); node; node = node_next_sibling(node, value)) {
        if (to_element(node)) return to_element(node);
    }
    return nullptr;
}

// @gow1 002f5914 @gow2 003467cc
const TiXmlElement* node_next_sibling_element(const TiXmlNode* self, const char* value) {
    for (const TiXmlNode* node = node_next_sibling(self, value); node; node = node_next_sibling(node, value)) {
        if (to_element(node)) return to_element(node);
    }
    return nullptr;
}

// @gow1 002f5ed0 @gow2 00346d88
TiXmlElement* node_next_sibling_element(TiXmlNode* self, const char* value) {
    for (TiXmlNode* node = node_next_sibling(self, value); node; node = node_next_sibling(node, value)) {
        if (to_element(node)) return to_element(node);
    }
    return nullptr;
}

// The next child named value after previous (the first one if previous is null)
// @gow1 002f5a5c @gow2 00346914
const TiXmlNode* node_iterate_children(const TiXmlNode* self, const char* value, const TiXmlNode* previous) {
    if (!previous) return node_first_child(self, value);
    return node_next_sibling(previous, value);
}

// @gow1 002f5de4 @gow2 00346c9c
TiXmlNode* node_iterate_children(TiXmlNode* self, const char* value, TiXmlNode* previous) {
    if (!previous) return node_first_child(self, value);
    return node_next_sibling(previous, value);
}

// ---------------------------------------------------------------------------------------------- TiXmlHandle

// @gow1 002f5834 @gow2 003466ec
TiXmlHandle* handle_first_child(TiXmlHandle* ret, const TiXmlHandle* self, const char* value) {
    if (self->node) {
        TiXmlNode* child = node_first_child(self->node.get(), value);
        if (child) {
            ret->node = child;
            return ret;
        }
    }
    ret->node = nullptr;
    return ret;
}

// The index-th child named value
// @gow1 002f5b48 @gow2 00346a00
TiXmlHandle* handle_child(TiXmlHandle* ret, const TiXmlHandle* self, const char* value, s32 index) {
    if (self->node) {
        TiXmlNode* child = node_first_child(self->node.get(), value);
        for (s32 i = 0; child && i < index; ++i) child = node_next_sibling(child, value);
        if (child) {
            ret->node = child;
            return ret;
        }
    }
    ret->node = nullptr;
    return ret;
}

// The index-th child element
// @gow1 002f6124 @gow2 00346fdc
TiXmlHandle* handle_child_element(TiXmlHandle* ret, const TiXmlHandle* self, s32 index) {
    if (self->node) {
        TiXmlElement* child = node_first_child_element(self->node.get());
        for (s32 i = 0; child && i < index; ++i) child = node_next_sibling_element(child);
        if (child) {
            ret->node = child;
            return ret;
        }
    }
    ret->node = nullptr;
    return ret;
}

// @gow1 002f62a4 @gow2 0034715c
TiXmlHandle* handle_first_child_element(TiXmlHandle* ret, const TiXmlHandle* self) {
    if (self->node) {
        TiXmlElement* child = node_first_child_element(self->node.get());
        if (child) {
            ret->node = child;
            return ret;
        }
    }
    ret->node = nullptr;
    return ret;
}

// ---------------------------------------------------------------------------------------------- TiXmlElement

// Deletes the children and every attribute
// @gow1 002f601c @gow2 00346ed4
void element_clear_this(TiXmlElement* self) {
    node_clear(self);
    TiXmlAttributeSet* set = &self->attributeSet;
    for (;;) {
        TiXmlAttribute* node = set->sentinel.next;   // attributeSet.First()
        if (node == &set->sentinel || !node) break;
        attribute_set_remove(set, node);
        destroy(node);
    }
}

// ---------------------------------------------------------------------------------------------- TiXmlNode

// TiXmlNode(type)
// @gow1 002f6a14 @gow2 003478cc
// @gow1 002f6aa8 @gow2 00347960
void node_construct(TiXmlNode* self, NodeType type) {
    base_construct(self, &g_base_vt);
    self->vt = &g_node_vt;
    str_construct(&self->value);
    self->next = nullptr;
    self->type = type;
    self->parent = nullptr;
    self->firstChild = nullptr;
    self->lastChild = nullptr;
    self->prev = nullptr;
}

// ~TiXmlNode(): deletes every child
// @gow1 002f6398 @gow2 00347250
// @gow1 002f64f8 @gow2 003473b0
void node_destruct(TiXmlBase* self) {
    auto* n = static_cast<TiXmlNode*>(self);
    n->vt = &g_node_vt;
    TiXmlNode* node = n->firstChild;
    while (node) {
        TiXmlNode* temp = node;
        node = node->next;
        destroy(temp);
    }
    str_destruct(&n->value);
    n->vt = &g_base_vt;
}

// @gow1 002f6444 @gow2 003472fc
void node_destroy(TiXmlBase* self) {
    node_destruct(self);
    mem::free_checked(self);
}

// target->SetValue(value.c_str()); target->userData = userData
// @gow1 002faaa8 @gow2 0034b960
void node_copy_to(const TiXmlNode* self, TiXmlNode* target) {
    str_assign(&target->value, self->value.c_str());
    target->userData = self->userData;
}

// operator>>(istream&, TiXmlNode&): reads one tag into a string and parses it
// @gow1 002f7590 @gow2 00348448
StdIStream* istream_get_node(StdIStream* in, TiXmlNode* base) {
    StdString tag;
    str_construct(&tag);
    str_reserve(&tag, 8000);
    stream_in(base, in, &tag);
    parse(base, tag.c_str(), nullptr, TIXML_DEFAULT_ENCODING);
    str_destruct(&tag);
    return in;
}

// ---------------------------------------------------------------------------------------------- TiXmlAttribute

// ~TiXmlAttribute()
// @gow1 002f6684 @gow2 0034753c
// @gow1 002f76f4 @gow2 003485ac
void attribute_destruct(TiXmlAttribute* self) {
    self->vt = &g_attribute_vt;
    str_destruct(&self->value);
    str_destruct(&self->name);
    self->vt = &g_base_vt;
}

// TiXmlAttributeSet(): the sentinel (an empty attribute) links to itself
// @gow1 002f6968 @gow2 00347820
// @gow1 002f6b3c @gow2 003479f4
void attribute_set_construct(TiXmlAttributeSet* self) {
    TiXmlAttribute* s = &self->sentinel;
    base_construct(s, &g_base_vt);
    s->vt = &g_attribute_vt;
    str_construct(&s->name);
    str_construct(&s->value);
    s->prev = nullptr;
    s->next = nullptr;
    s->document = nullptr;
    s->prev = s;
    s->next = s;
}

// TiXmlAttributeSet::Add (inlined into the callers)
static void attribute_set_add_inline(TiXmlAttributeSet* self, TiXmlAttribute* add_me) {
    TiXmlAttribute* old_prev = self->sentinel.prev;
    add_me->next = &self->sentinel;
    add_me->prev = old_prev;
    self->sentinel.prev = add_me;
    old_prev->next = add_me;
}

// ---------------------------------------------------------------------------------------------- PutString

// Copies str to out, escaping the five entities and control characters; "&#x" sequences pass unchanged
// @gow1 002f7780 @gow2 00348638
void base_put_string(const StdString* str, StdString* out) {
    s32 i = 0;
    const s32 len = s32(str->length());
    while (i < len) {
        u8 c = u8(str->c_str()[i]);
        if (c == '&' && i < len - 2 && str->c_str()[i + 1] == '#' && str->c_str()[i + 2] == 'x') {
            // Hexadecimal character reference: copy up to and including the ';'
            while (i < len - 1) {
                str_append(out, str->c_str() + i, 1);
                ++i;
                if (str->c_str()[i] == ';') break;
            }
        } else if (c == '&') {
            str_append(out, g_entity[0].str, g_entity[0].strLength);
            ++i;
        } else if (c == '<') {
            str_append(out, g_entity[1].str, g_entity[1].strLength);
            ++i;
        } else if (c == '>') {
            str_append(out, g_entity[2].str, g_entity[2].strLength);
            ++i;
        } else if (c == '\"') {
            str_append(out, g_entity[3].str, g_entity[3].strLength);
            ++i;
        } else if (c == '\'') {
            str_append(out, g_entity[4].str, g_entity[4].strLength);
            ++i;
        } else if (c < 32) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "&#x%02X;", unsigned(c));
            str_append(out, buf, u32(std::strlen(buf)));
            ++i;
        } else {
            str_push_back(out, char(c));
            ++i;
        }
    }
}

// @gow1 002f7cac @gow2 00348b64
void base_put_string(const StdString* str, StdOStream* stream) {
    StdString buffer;
    str_construct(&buffer);
    base_put_string(str, &buffer);
    ostream_put_string(stream, &buffer);
    str_destruct(&buffer);
}

// ---------------------------------------------------------------------------------------------- printing / streaming

// @gow1 002f7af8 @gow2 003489b0
void text_print(const TiXmlBase* self, File* cfile, s32 depth) {
    auto* t = static_cast<const TiXmlText*>(self);
    if (t->cdata) {
        fn_0031b5a4('\n', cfile);
        print_indent(cfile, depth);
        fn_0031bb88("<![CDATA[", 1, 9, cfile);
        fn_0031b698(t->value.c_str(), cfile);
        fn_0031bb88("]]>\n", 1, 4, cfile);
    } else {
        StdString buffer;
        str_construct(&buffer);
        base_put_string(&t->value, &buffer);
        fn_0031b698(buffer.c_str(), cfile);
        str_destruct(&buffer);
    }
}

// <value>
// @gow1 002f66ec @gow2 003475a4
void unknown_stream_out(const TiXmlBase* self, StdOStream* out) {
    auto* n = static_cast<const TiXmlNode*>(self);
    ostream_put_cstr(ostream_put_string(ostream_put_cstr(out, "<"), &n->value), ">");
}

// <!--value-->
// @gow1 002f6748 @gow2 00347600
void comment_stream_out(const TiXmlBase* self, StdOStream* out) {
    auto* n = static_cast<const TiXmlNode*>(self);
    ostream_put_cstr(out, "<!--");
    ostream_put_string(out, &n->value);
    ostream_put_cstr(out, "-->");
}

// @gow1 002f67b0 @gow2 00347668
void element_stream_out(const TiXmlBase* self, StdOStream* out) {
    auto* e = static_cast<const TiXmlElement*>(self);
    ostream_put_string(ostream_put_cstr(out, "<"), &e->value);

    const TiXmlAttributeSet* set = &e->attributeSet;
    const TiXmlAttribute* first = set->sentinel.next;
    for (const TiXmlAttribute* attrib = first == &set->sentinel ? nullptr : first; attrib;
         attrib = attribute_next(attrib)) {
        ostream_put_cstr(out, " ");
        stream_out(attrib, out);
    }

    if (e->firstChild) {
        ostream_put_cstr(out, ">");
        for (const TiXmlNode* node = e->firstChild; node; node = node->next) stream_out(node, out);
        ostream_put_cstr(ostream_put_string(ostream_put_cstr(out, "</"), &e->value), ">");
    } else {
        ostream_put_cstr(out, " />");
    }
}

// ---------------------------------------------------------------------------------------------- saving

// @gow1 002f65a4 @gow2 0034745c
bool document_save_file(const TiXmlDocument* self, const char* filename) {
    File* fp = fn_0031b530(filename, "w");
    if (!fp) return false;
    if (self->useMicrosoftBOM) {
        fn_0031b5a4(0xef, fp);
        fn_0031b5a4(0xbb, fp);
        fn_0031b5a4(0xbf, fp);
    }
    print(self, fp, 0);
    fn_0031b150(fp);
    return true;
}

// Saves to the file named by the document's value
// @gow1 002f6be8 @gow2 00347aa0
bool document_save_file(const TiXmlDocument* self) {
    StringToBuffer f;
    string_to_buffer_construct(&f, &self->value);
    bool result = false;
    if (f.buffer) result = document_save_file(self, f.buffer.get());
    string_to_buffer_destruct(&f);
    return result;
}

// ---------------------------------------------------------------------------------------------- TiXmlHandle by name

// @gow1 002f6fec @gow2 00347ea4
TiXmlHandle* handle_first_child_element(TiXmlHandle* ret, const TiXmlHandle* self, const char* value) {
    if (self->node) {
        TiXmlElement* child = node_first_child_element(self->node.get(), value);
        if (child) {
            ret->node = child;
            return ret;
        }
    }
    ret->node = nullptr;
    return ret;
}

// The index-th child element named value
// @gow1 002f6d34 @gow2 00347bec
TiXmlHandle* handle_child_element(TiXmlHandle* ret, const TiXmlHandle* self, const char* value, s32 index) {
    if (self->node) {
        TiXmlElement* child = node_first_child_element(self->node.get(), value);
        for (s32 i = 0; child && i < index; ++i) child = node_next_sibling_element(child, value);
        if (child) {
            ret->node = child;
            return ret;
        }
    }
    ret->node = nullptr;
    return ret;
}

// ---------------------------------------------------------------------------------------------- TiXmlElement

// TiXmlElement(const char*)
// @gow1 002f9f80 @gow2 0034ae38
// @gow1 002fa824 @gow2 0034b6dc
void element_construct(TiXmlElement* self, const char* value) {
    node_construct(self, NODE_ELEMENT);
    self->vt = &g_element_vt;
    attribute_set_construct(&self->attributeSet);
    self->firstChild = nullptr;
    self->lastChild = nullptr;
    str_assign(&self->value, value);
}

// TiXmlElement(const std::string&)
// @gow1 002f8010 @gow2 00348ec8
// @gow1 002f816c @gow2 00349024
void element_construct(TiXmlElement* self, const StdString* value) {
    node_construct(self, NODE_ELEMENT);
    self->vt = &g_element_vt;
    attribute_set_construct(&self->attributeSet);
    self->firstChild = nullptr;
    self->lastChild = nullptr;
    str_assign(&self->value, value);
}

// ~TiXmlElement()
// @gow1 002f72e0 @gow2 00348198
// @gow1 002f7438 @gow2 003482f0
void element_destruct(TiXmlBase* self) {
    auto* e = static_cast<TiXmlElement*>(self);
    e->vt = &g_element_vt;
    element_clear_this(e);
    attribute_destruct(&e->attributeSet.sentinel);
    node_destruct(e);
}

// @gow1 002f7170 @gow2 00348028
void element_destroy(TiXmlBase* self) {
    element_destruct(self);
    mem::free_checked(self);
}

// Sets an existing attribute's value or appends a new attribute
// @gow1 002f7d34 @gow2 00348bec
void element_set_attribute(TiXmlElement* self, const StdString* name, const StdString* value) {
    TiXmlAttribute* node = attribute_set_find(&self->attributeSet, name);
    if (node) {
        str_assign(&node->value, value);
        return;
    }
    // new TiXmlAttribute(name, value): no null check on the allocation
    auto* attrib = static_cast<TiXmlAttribute*>(mem::alloc(sizeof(TiXmlAttribute)));
    base_construct(attrib, &g_base_vt);
    attrib->vt = &g_attribute_vt;
    str_construct(&attrib->name);
    str_construct(&attrib->value);
    str_assign(&attrib->name, name);
    str_assign(&attrib->value, value);
    attrib->document = nullptr;
    attrib->prev = nullptr;
    attrib->next = nullptr;
    attribute_set_add_inline(&self->attributeSet, attrib);
}

// SetAttribute(name, int): the PS3 code formats val with an inlined std::ostringstream in the "C"
// locale (num_put, default flags), which writes plain decimal; snprintf("%d") gives the same text.
// @gow1 002f9648 @gow2 0034a500
void element_set_attribute(TiXmlElement* self, const StdString* name, int value) {
    // std::ostringstream oss; oss << value; SetAttribute(name, oss.str());
    OStringStream oss;
    ostringstream_construct(&oss, 2);   // ios::out
    ostream_put_int(&oss, value);
    StdString v;
    ostringstream_str(&oss, &v);
    element_set_attribute(self, name, &v);
    str_destruct(&v);
    ostringstream_destruct(&oss);
}

// @gow1 002f8b84 @gow2 00349a3c
void element_remove_attribute(TiXmlElement* self, const char* name) {
    StdString str;
    str_construct(&str);
    str_assign(&str, name);
    TiXmlAttribute* node = attribute_set_find(&self->attributeSet, &str);
    if (node) {
        attribute_set_remove(&self->attributeSet, node);
        destroy(node);
    }
    str_destruct(&str);
}

// TIXML_SUCCESS, TIXML_NO_ATTRIBUTE, or TIXML_WRONG_TYPE when sscanf converts nothing
// @gow1 002f8dfc @gow2 00349cb4
int element_query_int_attribute(const TiXmlElement* self, const char* name, s32* ival) {
    StdString str;
    str_construct(&str);
    str_assign(&str, name);
    const TiXmlAttribute* node = attribute_set_find(&self->attributeSet, &str);
    int result;
    if (!node) {
        result = TIXML_NO_ATTRIBUTE;
    } else {
        result = std::sscanf(node->value.c_str(), "%d", ival) == 1 ? TIXML_SUCCESS : TIXML_WRONG_TYPE;
    }
    str_destruct(&str);
    return result;
}

// @gow1 002f93d8 @gow2 0034a290
int element_query_double_attribute(const TiXmlElement* self, const char* name, double* dval) {
    StdString str;
    str_construct(&str);
    str_assign(&str, name);
    const TiXmlAttribute* node = attribute_set_find(&self->attributeSet, &str);
    int result;
    if (!node) {
        result = TIXML_NO_ATTRIBUTE;
    } else {
        result = std::sscanf(node->value.c_str(), "%lf", dval) == 1 ? TIXML_SUCCESS : TIXML_WRONG_TYPE;
    }
    str_destruct(&str);
    return result;
}

// The attribute's value, or null
// @gow1 002f9070 @gow2 00349f28
const char* element_attribute(const TiXmlElement* self, const char* name) {
    StdString str;
    str_construct(&str);
    str_assign(&str, name);
    const TiXmlAttribute* node = attribute_set_find(&self->attributeSet, &str);
    const char* result = node ? node->value.c_str() : nullptr;
    str_destruct(&str);
    return result;
}

// @gow1 002f934c @gow2 0034a204
const char* element_attribute(const TiXmlElement* self, const char* name, s32* i) {
    const char* s = element_attribute(self, name);
    if (i) *i = s ? std::atoi(s) : 0;
    return s;
}

// @gow1 002f92bc @gow2 0034a174
const char* element_attribute(const TiXmlElement* self, const char* name, double* d) {
    const char* s = element_attribute(self, name);
    if (d) *d = s ? std::atof(s) : 0.0;
    return s;
}

// ---------------------------------------------------------------------------------------------- TiXmlComment / TiXmlUnknown

// TiXmlComment(const TiXmlComment&)
// @gow1 002f87f4 @gow2 003496ac
// @gow1 002f8aa0 @gow2 00349958
void comment_construct_copy(TiXmlComment* self, const TiXmlComment* copy) {
    node_construct(self, NODE_COMMENT);
    self->vt = &g_comment_vt;
    node_copy_to(copy, self);   // copy.CopyTo(this), inlined
}

// operator=: Clear() then base.CopyTo(this)
// @gow1 002f88d8 @gow2 00349790
void comment_assign(TiXmlComment* self, const TiXmlComment* base) {
    node_clear(self);
    node_copy_to(base, self);
}

// @gow1 002f86fc @gow2 003495b4
TiXmlNode* comment_clone(const TiXmlNode* self) {
    auto* clone = static_cast<TiXmlComment*>(mem::alloc(sizeof(TiXmlComment)));
    node_construct(clone, NODE_COMMENT);
    clone->vt = &g_comment_vt;
    node_copy_to(self, clone);
    return clone;
}

// @gow1 002f89a8 @gow2 00349860
TiXmlNode* unknown_clone(const TiXmlNode* self) {
    auto* clone = static_cast<TiXmlUnknown*>(mem::alloc(sizeof(TiXmlUnknown)));
    node_construct(clone, NODE_UNKNOWN);
    clone->vt = &g_unknown_vt;
    node_copy_to(self, clone);
    return clone;
}

// ---------------------------------------------------------------------------------------------- TiXmlDeclaration

// TiXmlDeclaration(const std::string& version, encoding, standalone)
// @gow1 002f82c8 @gow2 00349180
// @gow1 002f8440 @gow2 003492f8
void declaration_construct(TiXmlDeclaration* self, const StdString* version, const StdString* encoding,
                           const StdString* standalone) {
    node_construct(self, NODE_DECLARATION);
    self->vt = &g_declaration_vt;
    str_construct(&self->version);
    str_construct(&self->encoding);
    str_construct(&self->standalone);
    str_assign(&self->version, version);
    str_assign(&self->encoding, encoding);
    str_assign(&self->standalone, standalone);
}

// ---------------------------------------------------------------------------------------------- TiXmlDocument

// Node part, error flag and description, and clones of every child. errorId, tabsize and the error
// location are not copied in this TinyXML version.
// @gow1 002fa204 @gow2 0034b0bc
void document_copy_to(const TiXmlDocument* self, TiXmlDocument* target) {
    str_assign(&target->value, self->value.c_str());   // TiXmlNode::CopyTo, inlined
    target->userData = self->userData;
    target->error = self->error;
    str_assign(&target->errorDesc, self->errorDesc.c_str());

    for (const TiXmlNode* node = self->firstChild; node; node = node->next) {
        node_link_end_child(target, clone(node));
    }
}

// @gow1 002fa49c @gow2 0034b354
TiXmlNode* document_clone(const TiXmlNode* self) {
    auto* clone = static_cast<TiXmlDocument*>(mem::alloc(sizeof(TiXmlDocument)));
    document_construct(clone);
    document_copy_to(static_cast<const TiXmlDocument*>(self), clone);
    return clone;
}

// operator=: Clear() then copy.CopyTo(this)
// @gow1 002fa5b0 @gow2 0034b468
void document_assign(TiXmlDocument* self, const TiXmlDocument* copy) {
    node_clear(self);
    document_copy_to(copy, self);
}

// TiXmlDocument(const TiXmlDocument&)
// @gow1 002fa654 @gow2 0034b50c
// @gow1 002fa73c @gow2 0034b5f4
void document_construct_copy(TiXmlDocument* self, const TiXmlDocument* copy) {
    node_construct(self, NODE_DOCUMENT);
    self->vt = &g_document_vt;
    str_construct(&self->errorDesc);
    self->errorLocation.row = -1;
    self->errorLocation.col = -1;
    document_copy_to(copy, self);
}

}  // namespace gowc::xml
