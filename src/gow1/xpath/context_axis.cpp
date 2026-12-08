// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath position()/last() helpers
// (unit 140 start).
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::node_first_child_element;
using gowc::xml::node_next_sibling_element;

// last(): number of element siblings under the context node's parent.
// @gow1 00317ed8 @gow2 003683b0
s32 context_last(TiXmlNode* node) {
    if (!node || !node->parent.get()) return 0;
    s32 n = 0;
    for (TiXmlElement* e = const_cast<TiXmlElement*>(node_first_child_element(node->parent.get()));
         e; e = const_cast<TiXmlElement*>(node_next_sibling_element(e))) {
        ++n;
    }
    return n;
}

// position(): 1-based index among element siblings of the parent.
// When `is_attrib` is set the binary walks same-named element siblings (node->value as the name),
// matching TinyXPath's attribute-flagged context path that still uses first/next_child_element.
// @gow1 00317f30 @gow2 00368408
s32 context_position(TiXmlNode* node, u8 is_attrib) {
    if (!node) return -1;
    TiXmlNode* parent = node->parent.get();
    if (!parent) return -1;

    if (!is_attrib) {
        s32 pos = 1;
        for (TiXmlElement* e = const_cast<TiXmlElement*>(node_first_child_element(parent)); e;
             e = const_cast<TiXmlElement*>(node_next_sibling_element(e))) {
            if (e == node) return pos;
            ++pos;
        }
        return -1;
    }

    const char* name = node->value.c_str();
    s32 pos = 1;
    for (TiXmlElement* e = const_cast<TiXmlElement*>(node_first_child_element(parent, name)); e;
         e = const_cast<TiXmlElement*>(node_next_sibling_element(e, name))) {
        if (e == node) return pos;
        ++pos;
    }
    return -1;
}

}  // namespace gowc::xpath
