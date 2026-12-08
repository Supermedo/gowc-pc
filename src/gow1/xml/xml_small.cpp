// SuperMedo God of War Collection PC - decompiled GOW1: the first TinyXML translation unit (0x2f2df8..0x2f50e0).
//
// It starts with TinyXPath's action_store (the list of actions the XPath parser produces) and holds the
// small TinyXML methods: child/sibling navigation, attribute list links, handles, the Print functions of the
// simple nodes. The vtables and the TinyXML globals are defined here too.
#include <cstdio>
#include <cstring>

#include "gow1/mem/heap.h"
#include "sdk/cxxrt.h"
#include "gow1/xml/tinyxml.h"

using gowc::xml::TiXmlBase;
using gowc::xml::TiXmlNode;

extern "C" {
// <iostream> static objects (C++ library, not decompiled yet)
extern gowc::u8 g_008106aa;                 // this file's ios_base::Init object
extern gowc::u8 g_008106ab;                 // this file's _Winit object
extern gowc::be<gowc::u64> g_00924bb0;      // init counters of two template static members (locale ids)
extern gowc::be<gowc::u64> g_00924bb8;
extern gowc::be<gowc::u32> g_00924bc0;
extern gowc::be<gowc::u32> g_00924bc4;
}

// TinyXML's attribute/document virtuals that sit in the 0x443188 block (sdk/ps3std/tinyxml_vt_440.cpp)
namespace gowc::ps3std {
void attribute_destruct_vt(xml::TiXmlBase* self);                          // 0x443b60 ~TiXmlAttribute
void attribute_destroy(xml::TiXmlBase* self);                              // 0x443a10 deleting destructor
void document_destruct(xml::TiXmlBase* self);                              // 0x443ab4 ~TiXmlDocument
void document_destroy(xml::TiXmlBase* self);                               // 0x443190 deleting destructor
const xml::TiXmlDocument* document_to_document_const(const xml::TiXmlNode* self);   // 0x443188
xml::TiXmlDocument* document_to_document(xml::TiXmlNode* self);                     // 0x44318c
}  // namespace gowc::ps3std

namespace gowc::xml {

// ---------------------------------------------------------------------------------------------- vtables

namespace {
void pure_dtor(TiXmlBase*) { sdk::pure_virtual_called(); }
void pure_print(const TiXmlBase*, File*, s32) { sdk::pure_virtual_called(); }
const char* pure_parse(TiXmlBase*, const char*, TiXmlParsingData*, TiXmlEncoding) {
    sdk::pure_virtual_called();
    return nullptr;
}
void pure_stream_out(const TiXmlBase*, StdOStream*) { sdk::pure_virtual_called(); }
TiXmlNode* pure_clone(const TiXmlNode*) {
    sdk::pure_virtual_called();
    return nullptr;
}
void pure_stream_in(TiXmlNode*, StdIStream*, StdString*) { sdk::pure_virtual_called(); }
}  // namespace

const TiXmlBaseVt g_base_vt = {   // @gow1 004d9fd0 @gow2 00518b88
    base_destruct, base_destroy, pure_print, pure_parse, pure_stream_out,
};

const TiXmlBaseVt g_attribute_vt = {   // @gow1 004da048 @gow2 00518c00
    ps3std::attribute_destruct_vt, ps3std::attribute_destroy, attribute_print, attribute_parse, attribute_stream_out,
};

const TiXmlNodeVt g_node_vt = {   // @gow1 004d9df8 @gow2 005189b0
    {node_destruct, node_destroy, pure_print, pure_parse, pure_stream_out},
    node_to_document_c, node_to_element_c, node_to_comment_c, node_to_unknown_c, node_to_text_c, node_to_declaration_c,
    node_to_document, node_to_element, node_to_comment, node_to_unknown, node_to_text, node_to_declaration,
    pure_clone, pure_stream_in,
};

const TiXmlNodeVt g_unknown_vt = {   // @gow1 004d9c40 @gow2 005187f8
    {unknown_destruct, unknown_destroy, unknown_print, unknown_parse, unknown_stream_out},
    node_to_document_c, node_to_element_c, node_to_comment_c, unknown_to_unknown_c, node_to_text_c, node_to_declaration_c,
    node_to_document, node_to_element, node_to_comment, unknown_to_unknown, node_to_text, node_to_declaration,
    unknown_clone, unknown_stream_in,
};

const TiXmlNodeVt g_declaration_vt = {   // @gow1 004d9c98 @gow2 00518850
    {declaration_destruct, declaration_destroy, declaration_print, declaration_parse, declaration_stream_out},
    node_to_document_c, node_to_element_c, node_to_comment_c, node_to_unknown_c, node_to_text_c, declaration_to_declaration_c,
    node_to_document, node_to_element, node_to_comment, node_to_unknown, node_to_text, declaration_to_declaration,
    declaration_clone, declaration_stream_in,
};

const TiXmlNodeVt g_text_vt = {   // @gow1 004d9cf0 @gow2 005188a8
    {text_destruct, text_destroy, text_print, text_parse, text_stream_out},
    node_to_document_c, node_to_element_c, node_to_comment_c, node_to_unknown_c, text_to_text_c, node_to_declaration_c,
    node_to_document, node_to_element, node_to_comment, node_to_unknown, text_to_text, node_to_declaration,
    text_clone, text_stream_in,
};

const TiXmlNodeVt g_comment_vt = {   // @gow1 004d9d48 @gow2 00518900
    {comment_destruct, comment_destroy, comment_print, comment_parse, comment_stream_out},
    node_to_document_c, node_to_element_c, comment_to_comment_c, node_to_unknown_c, node_to_text_c, node_to_declaration_c,
    node_to_document, node_to_element, comment_to_comment, node_to_unknown, node_to_text, node_to_declaration,
    comment_clone, comment_stream_in,
};

const TiXmlNodeVt g_element_vt = {   // @gow1 004d9da0 @gow2 00518958
    {element_destruct, element_destroy, element_print, element_parse, element_stream_out},
    node_to_document_c, element_to_element_c, node_to_comment_c, node_to_unknown_c, node_to_text_c, node_to_declaration_c,
    node_to_document, element_to_element, node_to_comment, node_to_unknown, node_to_text, node_to_declaration,
    element_clone, element_stream_in,
};

const TiXmlNodeVt g_document_vt = {   // @gow1 004da068 @gow2 00518c20
    {ps3std::document_destruct, ps3std::document_destroy, document_print, document_parse, document_stream_out},
    ps3std::document_to_document_const, node_to_element_c, node_to_comment_c, node_to_unknown_c, node_to_text_c, node_to_declaration_c,
    ps3std::document_to_document, node_to_element, node_to_comment, node_to_unknown, node_to_text, node_to_declaration,
    document_clone, document_stream_in,
};

// ---------------------------------------------------------------------------------------------- globals

const Entity g_entity[NUM_ENTITY] = {   // @gow1 00534954 @gow2 0056f9a0
    {"&amp;", 5, '&'}, {"&lt;", 4, '<'}, {"&gt;", 4, '>'}, {"&quot;", 6, '\"'}, {"&apos;", 6, '\''},
};

const char* const g_error_string[TIXML_ERROR_STRING_COUNT] = {   // @gow1 00534990 @gow2 0056f9dc
    "No error",
    "Error",
    "Failed to open file",
    "Memory allocation failed.",
    "Error parsing Element.",
    "Failed to read Element name",
    "Error reading Element value.",
    "Error reading Attributes.",
    "Error: empty tag.",
    "Error reading end tag.",
    "Error parsing Unknown.",
    "Error parsing Comment.",
    "Error parsing Declaration.",
    "Error document empty.",
    "Error null (0) or unexpected EOF found in input stream.",
    "Error parsing CDATA.",
};

bool g_condense_white_space = true;   // @gow1 0052bb58 @gow2 0056bc28

// bytes in a UTF-8 sequence, by its first byte (0x80..0xc1 are not lead bytes: 1)
const s32 g_utf8_byte_table[256] = {   // @gow1 00479f04
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0x00
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0x10
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0x20
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0x30
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0x40
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0x50
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0x60
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0x70
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0x80
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0x90
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0xa0
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0xb0
    1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,   // 0xc0
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,   // 0xd0
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,   // 0xe0
    4, 4, 4, 4, 4, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   // 0xf0
};

const u32 g_first_byte_mark[7] = {0x00, 0x00, 0xc0, 0xe0, 0xf0, 0xf8, 0xfc};   // @gow1 00479ee8 @gow2 004beb58

// ---------------------------------------------------------------------------------------------- action_store

// ~action_store: deletes every item, then the list
// @gow1 002f2df8 @gow2 00343cb0 @gow1 002f2eec @gow2 00343da4
void action_store_destruct(ActionStore* self) {
    if (s32(self->size) == 0) return;
    for (s32 i = 0; i < s32(self->size); ++i) {
        ActionItem* item = self->list.get()[i];
        if (item) {
            str_destruct(&item->literal);
            mem::free_checked(item);
        }
    }
    if (self->list) mem::free_checked(self->list);
}

// @gow1 002f2fe4 @gow2 00343e9c
void action_store_add(ActionStore* self, s32 action, s32 nb_arg_1, s32 nb_arg_2, const char* literal) {
    if (s32(self->size) == s32(self->alloc)) {
        // grow by 100 entries
        u32 new_alloc = u32(self->size) + 100;
        u32 bytes = (new_alloc & 0x3fffffff) * 4;
        auto* new_list = static_cast<bep<ActionItem>*>(mem::alloc(bytes));
        std::memset(new_list, 0, bytes);
        if (s32(self->size) != 0) {
            std::memcpy(new_list, self->list, (u32(self->size) & 0x3fffffff) * 4);
            if (self->list) mem::free_checked(self->list);
        }
        self->list = new_list;
        self->alloc = s32(new_alloc);
    }
    s32 index = self->size;
    auto* item = static_cast<ActionItem*>(mem::alloc(sizeof(ActionItem)));
    item->action = action;
    item->nb_arg_1 = nb_arg_1;
    item->nb_arg_2 = nb_arg_2;
    str_construct(&item->literal);
    str_assign(&item->literal, literal);
    self->size = index + 1;
    self->list.get()[index] = item;
}

// @gow1 002f34a4 @gow2 0034435c
void action_store_get(ActionStore* self, s32 entry, s32* action, s32* nb_arg_1, s32* nb_arg_2,
                      StdString* literal) {
    ActionItem* item = self->list.get()[entry];
    *action = item->action;
    *nb_arg_1 = item->nb_arg_1;
    *nb_arg_2 = item->nb_arg_2;
    str_assign(literal, &item->literal);
}

// ---------------------------------------------------------------------------------------------- TiXmlNode

// Delete all the children
// @gow1 002f37d0 @gow2 00344688
void node_clear(TiXmlNode* self) {
    TiXmlNode* node = self->firstChild;
    while (node) {
        TiXmlNode* temp = node;
        node = node->next;
        destroy(temp);
    }
    self->lastChild = nullptr;
    self->firstChild = nullptr;
}

// Adds node (owned from now on) as the last child
// @gow1 002f3854 @gow2 0034470c
TiXmlNode* node_link_end_child(TiXmlNode* self, TiXmlNode* node) {
    TiXmlNode* last = self->lastChild;
    node->next = nullptr;
    node->parent = self;
    node->prev = last;
    if (last) {
        self->lastChild = node;
        last->next = node;
    } else {
        self->firstChild = node;
        self->lastChild = node;
    }
    return node;
}

// Inserts a clone of add_this before before_this (a child of self)
// @gow1 002f3898 @gow2 00344750
TiXmlNode* node_insert_before_child(TiXmlNode* self, TiXmlNode* before_this, const TiXmlNode* add_this) {
    if (!before_this || before_this->parent.get() != self) return nullptr;
    TiXmlNode* node = clone(add_this);
    if (!node) return nullptr;
    node->next = before_this;
    node->prev = before_this->prev;
    node->parent = self;
    if (before_this->prev) {
        before_this->prev->next = node;
    } else {
        self->firstChild = node;
    }
    before_this->prev = node;
    return node;
}

// Inserts a clone of add_this after after_this (a child of self)
// @gow1 002f3958 @gow2 00344810
TiXmlNode* node_insert_after_child(TiXmlNode* self, TiXmlNode* after_this, const TiXmlNode* add_this) {
    if (!after_this || after_this->parent.get() != self) return nullptr;
    TiXmlNode* node = clone(add_this);
    if (!node) return nullptr;
    node->prev = after_this;
    node->next = after_this->next;
    node->parent = self;
    if (after_this->next) {
        after_this->next->prev = node;
    } else {
        self->lastChild = node;
    }
    after_this->next = node;
    return node;
}

// Replaces the child replace_this (deleted) with a clone of with_this
// @gow1 002f3a18 @gow2 003448d0
TiXmlNode* node_replace_child(TiXmlNode* self, TiXmlNode* replace_this, const TiXmlNode* with_this) {
    if (replace_this->parent.get() != self) return nullptr;
    TiXmlNode* node = clone(with_this);
    if (!node) return nullptr;
    node->next = replace_this->next;
    node->prev = replace_this->prev;
    if (replace_this->next) {
        replace_this->next->prev = node;
    } else {
        self->lastChild = node;
    }
    if (replace_this->prev) {
        replace_this->prev->next = node;
    } else {
        self->firstChild = node;
    }
    destroy(replace_this);
    node->parent = self;
    return node;
}

// Unlinks and deletes the child remove_this
// @gow1 002f3b20 @gow2 003449d8
bool node_remove_child(TiXmlNode* self, TiXmlNode* remove_this) {
    if (remove_this->parent.get() != self) return false;
    if (remove_this->next) {
        remove_this->next->prev = remove_this->prev;
    } else {
        self->lastChild = remove_this->prev;
    }
    if (remove_this->prev) {
        remove_this->prev->next = remove_this->next;
    } else {
        self->firstChild = remove_this->next;
    }
    destroy(remove_this);
    return true;
}

// The child after previous, or the first child if previous is null
// @gow1 002f3bd8 @gow2 00344a90
const TiXmlNode* node_iterate_children(const TiXmlNode* self, const TiXmlNode* previous) {
    return previous ? previous->next.get() : self->firstChild.get();
}

// @gow1 002f3bf8 @gow2 00344ab0
TiXmlNode* node_iterate_children(TiXmlNode* self, TiXmlNode* previous) {
    return previous ? previous->next.get() : self->firstChild.get();
}

// @gow1 002f3c18 @gow2 00344ad0
TiXmlElement* node_first_child_element(TiXmlNode* self) {
    for (TiXmlNode* node = self->firstChild; node; node = node->next) {
        if (to_element(node)) return to_element(node);
    }
    return nullptr;
}

// @gow1 002f3ccc @gow2 00344b84
TiXmlElement* node_next_sibling_element(TiXmlNode* self) {
    for (TiXmlNode* node = self->next; node; node = node->next) {
        if (to_element(node)) return to_element(node);
    }
    return nullptr;
}

// @gow1 002f4e78 @gow2 00345d30
const TiXmlElement* node_first_child_element(const TiXmlNode* self) {
    for (const TiXmlNode* node = self->firstChild; node; node = node->next) {
        if (to_element(node)) return to_element(node);
    }
    return nullptr;
}

// @gow1 002f4a70 @gow2 00345928
const TiXmlElement* node_next_sibling_element(const TiXmlNode* self) {
    for (const TiXmlNode* node = self->next; node; node = node->next) {
        if (to_element(node)) return to_element(node);
    }
    return nullptr;
}

// @gow1 002f3d80 @gow2 00344c38
const TiXmlDocument* node_get_document(const TiXmlNode* self) {
    for (const TiXmlNode* node = self; node; node = node->parent) {
        if (to_document(node)) return to_document(node);
    }
    return nullptr;
}

// @gow1 002f3e40 @gow2 00344cf8
TiXmlDocument* node_get_document(TiXmlNode* self) {
    for (TiXmlNode* node = self; node; node = node->parent) {
        if (to_document(node)) return to_document(node);
    }
    return nullptr;
}

// First child / last child / sibling whose value equals value
// @gow1 002f453c @gow2 003453f4
const TiXmlNode* node_first_child(const TiXmlNode* self, const char* value) {
    for (const TiXmlNode* node = self->firstChild; node; node = node->next) {
        if (std::strcmp(node_value(node), value) == 0) return node;
    }
    return nullptr;
}

// @gow1 002f45c4 @gow2 0034547c
TiXmlNode* node_first_child(TiXmlNode* self, const char* value) {
    for (TiXmlNode* node = self->firstChild; node; node = node->next) {
        if (std::strcmp(node_value(node), value) == 0) return node;
    }
    return nullptr;
}

// @gow1 002f44b4 @gow2 0034536c
const TiXmlNode* node_last_child(const TiXmlNode* self, const char* value) {
    for (const TiXmlNode* node = self->lastChild; node; node = node->prev) {
        if (std::strcmp(node_value(node), value) == 0) return node;
    }
    return nullptr;
}

// @gow1 002f4c34 @gow2 00345aec
TiXmlNode* node_last_child(TiXmlNode* self, const char* value) {
    for (TiXmlNode* node = self->lastChild; node; node = node->prev) {
        if (std::strcmp(node_value(node), value) == 0) return node;
    }
    return nullptr;
}

// @gow1 002f43a4 @gow2 0034525c
const TiXmlNode* node_next_sibling(const TiXmlNode* self, const char* value) {
    for (const TiXmlNode* node = self->next; node; node = node->next) {
        if (std::strcmp(node_value(node), value) == 0) return node;
    }
    return nullptr;
}

// @gow1 002f442c @gow2 003452e4
TiXmlNode* node_next_sibling(TiXmlNode* self, const char* value) {
    for (TiXmlNode* node = self->next; node; node = node->next) {
        if (std::strcmp(node_value(node), value) == 0) return node;
    }
    return nullptr;
}

// @gow1 002f4b24 @gow2 003459dc
const TiXmlNode* node_previous_sibling(const TiXmlNode* self, const char* value) {
    for (const TiXmlNode* node = self->prev; node; node = node->prev) {
        if (std::strcmp(node_value(node), value) == 0) return node;
    }
    return nullptr;
}

// @gow1 002f4bac @gow2 00345a64
TiXmlNode* node_previous_sibling(TiXmlNode* self, const char* value) {
    for (TiXmlNode* node = self->prev; node; node = node->prev) {
        if (std::strcmp(node_value(node), value) == 0) return node;
    }
    return nullptr;
}

// operator<<(std::ostream&, const TiXmlNode&)
// @gow1 002f3fb4 @gow2 00344e6c
StdOStream* ostream_put_node(StdOStream* out, const TiXmlNode* base) {
    stream_out(base, out);
    return out;
}

// ---------------------------------------------------------------------------------------------- TiXmlBase

// @gow1 002f464c @gow2 00345504 @gow1 002f46d4 @gow2 0034558c
void string_to_buffer_construct(StringToBuffer* self, const StdString* str) {
    auto* buffer = static_cast<char*>(mem::alloc(u32(str->size) + 1));
    self->buffer = buffer;
    if (buffer) std::strcpy(buffer, str->c_str());
}

// @gow1 002f400c @gow2 00344ec4 @gow1 002f4040 @gow2 00344ef8
void string_to_buffer_destruct(StringToBuffer* self) {
    if (self->buffer) mem::free_checked(self->buffer);
}

// ---------------------------------------------------------------------------------------------- TiXmlAttribute

// The next / previous attribute; the sentinel (empty name and value) ends the list
// @gow1 002f3f00 @gow2 00344db8
const TiXmlAttribute* attribute_next(const TiXmlAttribute* self) {
    const TiXmlAttribute* next = self->next;
    if (next->value.empty() && next->name.empty()) return nullptr;
    return next;
}

// @gow1 002f4a3c @gow2 003458f4
TiXmlAttribute* attribute_next(TiXmlAttribute* self) {
    TiXmlAttribute* next = self->next;
    if (next->value.empty() && next->name.empty()) return nullptr;
    return next;
}

// @gow1 002f4a08 @gow2 003458c0
const TiXmlAttribute* attribute_previous(const TiXmlAttribute* self) {
    const TiXmlAttribute* prev = self->prev;
    if (prev->value.empty() && prev->name.empty()) return nullptr;
    return prev;
}

// @gow1 002f49d4 @gow2 0034588c
TiXmlAttribute* attribute_previous(TiXmlAttribute* self) {
    TiXmlAttribute* prev = self->prev;
    if (prev->value.empty() && prev->name.empty()) return nullptr;
    return prev;
}

// @gow1 002f4298 @gow2 00345150
int attribute_query_int_value(const TiXmlAttribute* self, s32* ival) {
    if (std::sscanf(self->value.c_str(), "%d", ival) == 1) return TIXML_SUCCESS;
    return TIXML_WRONG_TYPE;
}

// @gow1 002f4238 @gow2 003450f0
int attribute_query_double_value(const TiXmlAttribute* self, double* dval) {
    if (std::sscanf(self->value.c_str(), "%lf", dval) == 1) return TIXML_SUCCESS;
    return TIXML_WRONG_TYPE;
}

// @gow1 002f3f34 @gow2 00344dec
void attribute_set_add(TiXmlAttributeSet* self, TiXmlAttribute* add_me) {
    TiXmlAttribute* sentinel = &self->sentinel;
    add_me->next = sentinel;
    add_me->prev = sentinel->prev;
    sentinel->prev->next = add_me;
    sentinel->prev = add_me;
}

// @gow1 002f3f50 @gow2 00344e08
void attribute_set_remove(TiXmlAttributeSet* self, TiXmlAttribute* remove_me) {
    TiXmlAttribute* sentinel = &self->sentinel;
    for (TiXmlAttribute* node = sentinel->next; node != sentinel; node = node->next) {
        if (node == remove_me) {
            TiXmlAttribute* prev = remove_me->prev;
            prev->next = remove_me->next;
            TiXmlAttribute* next = remove_me->next;
            remove_me->next = nullptr;
            next->prev = prev;
            remove_me->prev = nullptr;
            return;
        }
    }
}

// @gow1 002f4074 @gow2 00344f2c
const TiXmlAttribute* attribute_set_find(const TiXmlAttributeSet* self, const StdString* name) {
    const TiXmlAttribute* sentinel = &self->sentinel;
    for (const TiXmlAttribute* node = sentinel->next; node != sentinel; node = node->next) {
        if (str_compare(&node->name, name) == 0) return node;
    }
    return nullptr;
}

// ---------------------------------------------------------------------------------------------- TiXmlElement

// The value of the first child if that is a text node
// @gow1 002f4df8 @gow2 00345cb0
const char* element_get_text(const TiXmlElement* self) {
    const TiXmlNode* child = self->firstChild;
    if (child) {
        const TiXmlText* text = to_text(child);
        if (text) return node_value(text);
    }
    return nullptr;
}

// ---------------------------------------------------------------------------------------------- printing

// fprintf(cfile, "    ") per level; the compiler turned it into fwrite
static void print_indent(File* cfile, s32 depth) {
    for (s32 i = 0; i < depth; ++i) fn_0031bb88("    ", 1, 4, cfile);
}

// @gow1 002f475c @gow2 00345614
void unknown_print(const TiXmlBase* self, File* cfile, s32 depth) {
    print_indent(cfile, depth);
    fn_00324568(cfile, "<%s>", static_cast<const TiXmlNode*>(self)->value.c_str());
}

// @gow1 002f480c @gow2 003456c4
void comment_print(const TiXmlBase* self, File* cfile, s32 depth) {
    print_indent(cfile, depth);
    fn_00324568(cfile, "<!--%s-->", static_cast<const TiXmlNode*>(self)->value.c_str());
}

// @gow1 002f48bc @gow2 00345774
void declaration_print(const TiXmlBase* self, File* cfile, s32 /*depth*/) {
    auto* decl = static_cast<const TiXmlDeclaration*>(self);
    fn_0031bb88("<?xml ", 1, 6, cfile);
    if (!decl->version.empty()) fn_00324568(cfile, "version=\"%s\" ", decl->version.c_str());
    if (!decl->encoding.empty()) fn_00324568(cfile, "encoding=\"%s\" ", decl->encoding.c_str());
    if (!decl->standalone.empty()) fn_00324568(cfile, "standalone=\"%s\" ", decl->standalone.c_str());
    fn_0031bb88("?>", 1, 2, cfile);
}

// ---------------------------------------------------------------------------------------------- TiXmlDocument

// Each top-level node on its own line
// @gow1 002f4d60 @gow2 00345c18
void document_print(const TiXmlBase* self, File* cfile, s32 depth) {
    for (const TiXmlNode* node = static_cast<const TiXmlNode*>(self)->firstChild; node; node = node->next) {
        print(node, cfile, depth);
        fn_0031b5a4('\n', cfile);
    }
}

// Streams the nodes up to and including the root element (the stream input reads one element only)
// @gow1 002f4cbc @gow2 00345b74
void document_stream_out(const TiXmlBase* self, StdOStream* out) {
    for (const TiXmlNode* node = static_cast<const TiXmlNode*>(self)->firstChild; node; node = node->next) {
        stream_out(node, out);
        if (to_element(node)) break;
    }
}

// @gow1 002f42f8 @gow2 003451b0
bool document_save_file(const TiXmlDocument* self, File* fp) {
    if (self->useMicrosoftBOM) {
        fn_0031b5a4(0xef, fp);
        fn_0031b5a4(0xbb, fp);
        fn_0031b5a4(0xbf, fp);
    }
    print(self, fp, 0);
    return true;
}

// ---------------------------------------------------------------------------------------------- TiXmlHandle

// @gow1 002f4f90 @gow2 00345e48
TiXmlHandle* handle_first_child(TiXmlHandle* ret, const TiXmlHandle* self) {
    TiXmlNode* child = self->node ? self->node->firstChild.get() : nullptr;
    ret->node = child;
    return ret;
}

// The index-th child (0 = first)
// @gow1 002f4f2c @gow2 00345de4
TiXmlHandle* handle_child(TiXmlHandle* ret, const TiXmlHandle* self, s32 index) {
    if (self->node) {
        TiXmlNode* child = self->node->firstChild;
        for (s32 i = 0; child && i < index; ++i) child = child->next;
        if (child) {
            ret->node = child;
            return ret;
        }
    }
    ret->node = nullptr;
    return ret;
}

// ---------------------------------------------------------------------------------------------- static init

// @gow1 002f4fcc @gow2 00345e84
void static_init_and_destruction_small(int initialize, int priority) {
    if (initialize == 1) {
        if (priority == 0xffff) {
            ::gowc::sdk::ios_base_init_construct(&g_008106aa);
            ::gowc::sdk::winit_construct(&g_008106ab);
            g_00924bb0 = u64(g_00924bb0) + 1;
            if (u64(g_00924bb0) == 1) g_00924bc0 = 0;
            g_00924bb8 = u64(g_00924bb8) + 1;
            if (u64(g_00924bb8) == 1) g_00924bc4 = 0;
        }
    } else if (initialize == 0 && priority == 0xffff) {
        ::gowc::sdk::winit_destruct(&g_008106ab);
        ::gowc::sdk::ios_base_init_destruct(&g_008106aa);
    }
}

// @gow1 002f50d0 @gow2 00345f88
void xml_small_static_init() { static_init_and_destruction_small(1, 0xffff); }

// @gow1 002f50c0 @gow2 00345f78
void xml_small_static_term() { static_init_and_destruction_small(0, 0xffff); }

}  // namespace gowc::xml
