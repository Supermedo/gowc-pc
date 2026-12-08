// SuperMedo God of War Collection PC - decompiled GOW1: node_set → string (concat text-node values).
#include <cstring>

#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::StdString;
using gowc::xml::str_append;
using gowc::xml::str_construct;
using gowc::xml::TiXmlNode;

// Build a string by concatenating every TEXT node in the set (XPath string-value of a text-only set).
// @gow1 00316b80 @gow2 00367058
StdString* node_set_to_string(StdString* out, const NodeSet* self) {
    str_construct(out);
    if (!self) return out;
    u32 n = self->count;
    for (u32 i = 0; i < n; ++i) {
        if (self->is_attrib.get() && self->is_attrib.get()[i]) continue;
        auto* node = static_cast<TiXmlNode*>(self->nodes.get()[i].get());
        if (!node || s32(node->type) != xml::NODE_TEXT) continue;
        str_append(out, node->value.c_str());
    }
    return out;
}

}  // namespace gowc::xpath
