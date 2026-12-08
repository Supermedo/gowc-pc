// SuperMedo God of War Collection PC - decompiled GOW1: xpath_stream / xpath_processor constructors.
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xpath/xpath.h"

namespace gowc::component {
void component_clear_quad(u32* p);   // 0x2f2d00 / 0x2f2d18 (component/ios_static_init.cpp): the action store construct
}

namespace gowc::xpath {

using gowc::xml::str_construct;

struct TokenListHead {
    bep<const void> vt;
    bep<void> first;
    u8 _pad08[4];
    bep<void> current;
    be<u32> recurs;
    bep<void> owner;
};

// xpath_stream base construct: copy xpath text, allocate empty token list.
// @gow1 003114f0 @gow2 003623a8 @gow1 00311654 @gow2 0036250c
void stream_construct(XPathStream* self, const char* xpath) {
    u32 len = xpath ? u32(std::strlen(xpath)) : 0;
    self->xpath_len = len + 1;
    auto* buf = static_cast<char*>(mem::alloc(len + 1));
    if (xpath) std::memcpy(buf, xpath, len + 1);
    else buf[0] = 0;
    self->xpath_buf = buf;
    self->xpath_cur = buf;
    self->xpath_end = buf + len;
    // overflow flag when end < start (wrap) - keep simple
    self->xpath_ok = 1;
    self->vt = nullptr;  // filled by processor ctor with stream vtable

    auto* list = static_cast<TokenListHead*>(mem::alloc(0x18));
    std::memset(list, 0, 0x18);
    auto* sentinel = static_cast<u8*>(mem::alloc(0x10));
    std::memset(sentinel, 0, 0x10);
    auto* empty = static_cast<char*>(mem::alloc(1));
    empty[0] = 0;
    // token list layout approximated: first/current point at empty sentinel token
    list->first = sentinel;
    list->current = sentinel;
    list->recurs = 0;
    list->owner = self;
    self->token_tree = list;
}

// xpath_processor construct(root, xpath).
// @gow1 00308738 @gow2 003595f0 @gow1 00309cd4 @gow2 0035ab8c
void processor_construct(XPathProcessor* self, TiXmlNode* root, const char* xpath) {
    stream_construct(&self->stream, xpath);
    // vtable slot filled from TOC in the binary; leave null on PC
    expression_stack_construct(&self->stack);
    component::component_clear_quad(reinterpret_cast<u32*>(&self->actions));
    str_construct(&self->result.string_value);
    self->result.double_value = 0;
    self->result.node_set.count = 0;
    self->result.node_set.nodes = nullptr;
    self->result.node_set.is_attrib = nullptr;
    self->result.content_type = kContentEmpty;
    self->result.next = nullptr;
    self->result.bool_value = 0;
    self->result.int_value = 0;
    self->absolute_root = nullptr;
    processor_context_is_attrib(self) = 0;
    if (root && xpath) {
        self->root_node = root;
    } else {
        self->root_node = nullptr;
    }
    self->context_node = nullptr;
}

}  // namespace gowc::xpath
