// SuperMedo God of War Collection PC - decompiled GOW1: the TinyXML header code the compiler emitted next
// to the C++ library instantiations (0x43c040..0x43c0c4, 0x43c158..0x43c188, 0x43d980..0x43dafc).
//
// TiXmlNode's To*() conversions (the base versions return null, each node class overrides its own pair to
// return this), TiXmlBase's destructors and the destructors of the node classes that have no destructor
// of their own in tinyxml.cpp (Unknown, Text, Comment, Declaration).
#include "gow1/mem/heap.h"
#include "gow1/xml/tinyxml.h"

namespace gowc::xml {

// ---------------------------------------------------------------------------------------------- To*()

// TiXmlNode::ToDocument() const .. ToDeclaration(): not that kind of node
// @gow1 0043c040 @gow2 004813d8
const TiXmlDocument* node_to_document_c(const TiXmlNode*) { return nullptr; }
// @gow1 0043c048 @gow2 004813e0
const TiXmlElement* node_to_element_c(const TiXmlNode*) { return nullptr; }
// @gow1 0043c050 @gow2 004813e8
const TiXmlComment* node_to_comment_c(const TiXmlNode*) { return nullptr; }
// @gow1 0043c058 @gow2 004813f0
const TiXmlUnknown* node_to_unknown_c(const TiXmlNode*) { return nullptr; }
// @gow1 0043c060 @gow2 004813f8
const TiXmlText* node_to_text_c(const TiXmlNode*) { return nullptr; }
// @gow1 0043c068 @gow2 00481400
const TiXmlDeclaration* node_to_declaration_c(const TiXmlNode*) { return nullptr; }
// @gow1 0043c070 @gow2 00481408
TiXmlDocument* node_to_document(TiXmlNode*) { return nullptr; }
// @gow1 0043c078 @gow2 00481410
TiXmlElement* node_to_element(TiXmlNode*) { return nullptr; }
// @gow1 0043c080 @gow2 00481418
TiXmlComment* node_to_comment(TiXmlNode*) { return nullptr; }
// @gow1 0043c088 @gow2 00481420
TiXmlUnknown* node_to_unknown(TiXmlNode*) { return nullptr; }
// @gow1 0043c090 @gow2 00481428
TiXmlText* node_to_text(TiXmlNode*) { return nullptr; }
// @gow1 0043c098 @gow2 00481430
TiXmlDeclaration* node_to_declaration(TiXmlNode*) { return nullptr; }

// The overrides: the node itself
// @gow1 0043c0a0 @gow2 00481438
const TiXmlElement* element_to_element_c(const TiXmlNode* self) { return static_cast<const TiXmlElement*>(self); }
// @gow1 0043c0a4 @gow2 0048143c
TiXmlElement* element_to_element(TiXmlNode* self) { return static_cast<TiXmlElement*>(self); }
// @gow1 0043c0a8 @gow2 00481440
const TiXmlComment* comment_to_comment_c(const TiXmlNode* self) { return static_cast<const TiXmlComment*>(self); }
// @gow1 0043c0ac @gow2 00481444
TiXmlComment* comment_to_comment(TiXmlNode* self) { return static_cast<TiXmlComment*>(self); }
// @gow1 0043c0b0 @gow2 00481448
const TiXmlText* text_to_text_c(const TiXmlNode* self) { return static_cast<const TiXmlText*>(self); }
// @gow1 0043c0b4 @gow2 0048144c
TiXmlText* text_to_text(TiXmlNode* self) { return static_cast<TiXmlText*>(self); }
// @gow1 0043c0b8 @gow2 00481450
const TiXmlDeclaration* declaration_to_declaration_c(const TiXmlNode* self) {
    return static_cast<const TiXmlDeclaration*>(self);
}
// @gow1 0043c0bc @gow2 00481454
TiXmlDeclaration* declaration_to_declaration(TiXmlNode* self) { return static_cast<TiXmlDeclaration*>(self); }
// @gow1 0043c0c0 @gow2 00481458
const TiXmlUnknown* unknown_to_unknown_c(const TiXmlNode* self) { return static_cast<const TiXmlUnknown*>(self); }
// @gow1 0043c0c4 @gow2 0048145c
TiXmlUnknown* unknown_to_unknown(TiXmlNode* self) { return static_cast<TiXmlUnknown*>(self); }

// ---------------------------------------------------------------------------------------------- destructors

// ~TiXmlBase(): nothing but the vtable
// @gow1 0043c188 @gow2 00481520
void base_destruct(TiXmlBase* self) { self->vt = &g_base_vt; }

// @gow1 0043c158 @gow2 004814f0
void base_destroy(TiXmlBase* self) {
    self->vt = &g_base_vt;
    mem::free_checked(self);
}

// ~TiXmlUnknown()
// @gow1 0043d9c0 @gow2 00482d58
void unknown_destruct(TiXmlBase* self) {
    self->vt = &g_unknown_vt;
    node_destruct(self);
}

// @gow1 0043d980 @gow2 00482d18
void unknown_destroy(TiXmlBase* self) {
    self->vt = &g_unknown_vt;
    node_destruct(self);
    mem::free_checked(self);
}

// ~TiXmlText()
// @gow1 0043da10 @gow2 00482da8
void text_destruct(TiXmlBase* self) {
    self->vt = &g_text_vt;
    node_destruct(self);
}

// @gow1 0043d9d0 @gow2 00482d68
void text_destroy(TiXmlBase* self) {
    self->vt = &g_text_vt;
    node_destruct(self);
    mem::free_checked(self);
}

// ~TiXmlComment()
// @gow1 0043da60 @gow2 00482df8
void comment_destruct(TiXmlBase* self) {
    self->vt = &g_comment_vt;
    node_destruct(self);
}

// @gow1 0043da20 @gow2 00482db8
void comment_destroy(TiXmlBase* self) {
    self->vt = &g_comment_vt;
    node_destruct(self);
    mem::free_checked(self);
}

// ~TiXmlDeclaration(): the three strings in reverse order, then the node
// @gow1 0043da70 @gow2 00482e08
void declaration_destruct(TiXmlBase* self) {
    auto* d = static_cast<TiXmlDeclaration*>(self);
    d->vt = &g_declaration_vt;
    str_destruct(&d->standalone);
    str_destruct(&d->encoding);
    str_destruct(&d->version);
    node_destruct(d);
}

// @gow1 0043dafc @gow2 00482e94
void declaration_destroy(TiXmlBase* self) {
    auto* d = static_cast<TiXmlDeclaration*>(self);
    d->vt = &g_declaration_vt;
    str_destruct(&d->standalone);
    str_destruct(&d->encoding);
    str_destruct(&d->version);
    node_destruct(d);
    mem::free_checked(d);
}

}  // namespace gowc::xml
