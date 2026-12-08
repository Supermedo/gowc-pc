// SuperMedo God of War Collection PC - decompiled GOW1: node_set add-if-name helpers.
#include <cstring>

#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::StdString;
using gowc::xml::TiXmlNode;

// Add `node` when the name test is empty, "*", or equals the node's value.
// @gow1 003172cc @gow2 003677a4
void node_set_add_if_name_or_star(NodeSet* self, TiXmlNode* node, StdString* name) {
    if (!self || !node) return;
    if (!name || name->empty()) {
        node_set_add(self, node, 0);
        return;
    }
    const char* want = name->c_str();
    if (name->length() == 1 && want[0] == '*') {
        node_set_add(self, node, 0);
        return;
    }
    if (std::strcmp(node->value.c_str(), want) == 0) node_set_add(self, node, 0);
}

}  // namespace gowc::xpath
