// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath following / child-element
// collectors used by execute_step.
#include <cstring>

#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::node_first_child_element;
using gowc::xml::node_next_sibling_element;
using gowc::xml::StdString;
using gowc::xml::TiXmlElement;
using gowc::xml::TiXmlNode;

static bool is_star(const StdString* name) {
    return !name || name->length() == 0 || (name->length() == 1 && name->c_str()[0] == '*');
}

static void add_named(NodeSet* self, TiXmlNode* n, const StdString* name) {
    if (!n) return;
    if (is_star(name) || std::strcmp(n->value.c_str(), name->c_str()) == 0) node_set_add(self, n, 0);
}

static void add_descendants_named(NodeSet* self, TiXmlNode* node, const StdString* name) {
    for (TiXmlElement* e = const_cast<TiXmlElement*>(node_first_child_element(node)); e;
         e = const_cast<TiXmlElement*>(node_next_sibling_element(e))) {
        add_named(self, e, name);
        add_descendants_named(self, e, name);
    }
}

// Add every element child of `node` (no name filter).
// @gow1 0031784c @gow2 00367d24
void node_set_add_child_elements(NodeSet* self, TiXmlNode* node) {
    for (TiXmlElement* e = const_cast<TiXmlElement*>(node_first_child_element(node)); e;
         e = const_cast<TiXmlElement*>(node_next_sibling_element(e))) {
        node_set_add(self, e, 0);
    }
}

// following:: axis - following siblings of `node` and all of their descendants (name-filtered).
// @gow1 00317584 @gow2 00367a5c
void node_set_add_following(NodeSet* self, TiXmlNode* node, const StdString* name) {
    if (!node) return;
    for (TiXmlElement* sib = const_cast<TiXmlElement*>(node_next_sibling_element(node)); sib;
         sib = const_cast<TiXmlElement*>(node_next_sibling_element(sib))) {
        add_named(self, sib, name);
        add_descendants_named(self, sib, name);
    }
    // Walk up: for each ancestor, take its following siblings + descendants.
    for (TiXmlNode* anc = node->parent.get(); anc; anc = anc->parent.get()) {
        for (TiXmlElement* sib = const_cast<TiXmlElement*>(node_next_sibling_element(anc)); sib;
             sib = const_cast<TiXmlElement*>(node_next_sibling_element(sib))) {
            add_named(self, sib, name);
            add_descendants_named(self, sib, name);
        }
    }
}

}  // namespace gowc::xpath
