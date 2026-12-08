// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath xpath_processor::v_execute_step
// (0x30d51c). Builds a source node-set, runs axis + node-test (+ predicates), pushes the result.
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::action_store_get;
using gowc::xml::attribute_next;
using gowc::xml::node_first_child_element;
using gowc::xml::node_next_sibling_element;
using gowc::xml::StdString;
using gowc::xml::str_construct;
using gowc::xml::str_destruct;
using gowc::xml::TiXmlAttribute;
using gowc::xml::TiXmlElement;
using gowc::xml::TiXmlNode;
using gowc::xml::to_element;

// Axis / node-test ids used as the int pushed by axis_specifier / node_test execution.
enum : s32 {
    kAxisChild = 0,
    kAxisAttribute = 1,
    kLexAncestor = 0x29,
    kLexAncestorOrSelf = 0x2a,
    kLexAttribute = 0x2b,
    kLexChild = 0x2c,
    kLexDescendant = 0x2d,
    kLexDescendantOrSelf = 0x2e,
    kLexFollowing = 0x2f,
    kLexFollowingSibling = 0x30,
    kLexParent = 0x32,
    kLexPreceding = 0x33,
    kLexPrecedingSibling = 0x34,
    kLexSelf = 0x35,
    kLexComment = 0x37,
    kLexNode = 0x38,
    kLexText = 0x39,
};

static void node_set_clear(NodeSet* ns) {
    if (u32(ns->count) != 0) {
        if (ns->nodes) mem::free_checked(ns->nodes.get());
        if (ns->is_attrib) mem::free_checked(ns->is_attrib.get());
    }
    ns->count = 0;
    ns->nodes = nullptr;
    ns->is_attrib = nullptr;
}

static bool is_star(const StdString* name) {
    return name && name->length() == 1 && name->c_str()[0] == '*';
}

static void add_node_named(NodeSet* dst, TiXmlNode* n, StdString* name) {
    if (!n) return;
    ps3std::node_set_add_if_named(dst, n, name);
}

static void apply_axis(XPathProcessor* self, NodeSet* target, TiXmlNode* father, s32 axis,
                       StdString* name) {
    if (!father) return;
    switch (axis) {
    case kAxisChild:
    case kLexChild: {
        for (TiXmlElement* c = const_cast<TiXmlElement*>(node_first_child_element(father)); c;
             c = const_cast<TiXmlElement*>(node_next_sibling_element(c))) {
            add_node_named(target, c, name);
        }
        break;
    }
    case kAxisAttribute:
    case kLexAttribute: {
        TiXmlElement* el = to_element(father);
        if (!el) break;
        TiXmlAttribute* sentinel = &el->attributeSet.sentinel;
        TiXmlAttribute* first = sentinel->next.get();
        if (!first || first == sentinel) break;
        for (TiXmlAttribute* a = first; a && a != sentinel; a = attribute_next(a)) {
            if (is_star(name) || std::strcmp(a->name.c_str(), name->c_str()) == 0)
                node_set_add(target, a, 1);
        }
        break;
    }
    case kLexParent: {
        TiXmlNode* p = father->parent.get();
        if (p && p != self->absolute_root.get()) add_node_named(target, p, name);
        break;
    }
    case kLexSelf:
        node_set_add_if_name_or_star(target, father, name);
        break;
    case kLexAncestor: {
        for (TiXmlNode* p = father->parent.get(); p && p != self->absolute_root.get();
             p = p->parent.get()) {
            if (s32(p->type) == xml::NODE_ELEMENT) add_node_named(target, p, name);
        }
        break;
    }
    case kLexAncestorOrSelf: {
        if (father != self->absolute_root.get() && s32(father->type) == xml::NODE_ELEMENT)
            add_node_named(target, father, name);
        for (TiXmlNode* p = father->parent.get(); p && p != self->absolute_root.get();
             p = p->parent.get()) {
            if (s32(p->type) == xml::NODE_ELEMENT) add_node_named(target, p, name);
        }
        break;
    }
    case kLexFollowingSibling: {
        for (TiXmlElement* n = const_cast<TiXmlElement*>(node_next_sibling_element(father)); n;
             n = const_cast<TiXmlElement*>(node_next_sibling_element(n))) {
            add_node_named(target, n, name);
        }
        break;
    }
    case kLexPrecedingSibling: {
        for (TiXmlNode* n = father->prev.get(); n; n = n->prev.get()) {
            if (s32(n->type) == xml::NODE_ELEMENT) add_node_named(target, n, name);
        }
        break;
    }
    case kLexDescendant:
        if (to_element(father)) {
            if (is_star(name)) node_set_add_recursive_all(target, father);
            else node_set_add_descendants(target, father, name->c_str());
        }
        break;
    case kLexDescendantOrSelf:
        if (to_element(father)) {
            if (father != self->absolute_root.get()) add_node_named(target, father, name);
            if (is_star(name)) node_set_add_recursive_all(target, father);
            else node_set_add_descendants(target, father, name->c_str());
        }
        break;
    case kLexFollowing:
        node_set_add_following(target, father, name);
        break;
    case kLexText:
        for (TiXmlNode* n = father->firstChild.get(); n; n = n->next.get()) {
            if (s32(n->type) == xml::NODE_TEXT) node_set_add(target, n, 0);
        }
        break;
    case kLexComment:
        for (TiXmlNode* n = father->firstChild.get(); n; n = n->next.get()) {
            if (s32(n->type) == xml::NODE_COMMENT) node_set_add(target, n, 0);
        }
        break;
    case kLexNode:
        for (TiXmlNode* n = father->firstChild.get(); n; n = n->next.get()) node_set_add(target, n, 0);
        break;
    default:
        // following / preceding / namespace: leave for a later pass
        break;
    }
}

// @gow1 0030d51c @gow2 0035e3d4
void processor_execute_step(XPathProcessor* self, s32* relative_action, u8 skip_only) {
    NodeSet source{};
    NodeSet target{};
    StdString lit_step;
    StdString name;
    str_construct(&lit_step);
    str_construct(&name);

    if (!skip_only) {
        s32 rel = relative_action ? *relative_action : 0;
        if (rel == -1) {
            node_set_add_recursive_all(&source, self->absolute_root.get());
            if (relative_action) *relative_action = 1;
        } else if (rel == 0) {
            node_set_add(&source, self->absolute_root.get(), 0);
            if (relative_action) *relative_action = 1;
        } else if (rel == -2) {
            node_set_add(&source, self->context_node.get(), 0);
            if (relative_action) *relative_action = 1;
        } else {
            Expression* top = expression_stack_top(&self->stack);
            node_set_copy(&source, &top->node_set);
            expression_stack_pop_n(&self->stack, 1);
        }
    }

    s32 action = 0, sub = 0, npred = 0;
    action_store_get(&self->actions, self->actions.position, &action, &sub, &npred, &lit_step);
    self->actions.position = s32(self->actions.position) - 1;
    s32 pred_store = self->actions.position;

    for (s32 i = 0; i < npred; ++i) processor_execute_one(self, kXcPredicate, true);
    s32 node_store = self->actions.position;

    processor_execute_one(self, kXcNodeTest, true);
    processor_execute_one(self, kXcAxisSpecifier, skip_only != 0);
    s32 end_store = self->actions.position;

    self->actions.position = node_store;
    processor_execute_one(self, kXcNodeTest, skip_only != 0);
    self->actions.position = pred_store;

    if (!skip_only) {
        expression_stack_pop_string(&name, &self->stack);
        s32 axis = expression_stack_pop_int(&self->stack);

        u32 n = source.count;
        for (u32 i = 0; i < n; ++i) {
            if (source.is_attrib.get()[i]) continue;
            auto* father = static_cast<TiXmlNode*>(source.nodes.get()[i].get());
            if (!father) continue;
            // ToElement check via vtable - only element-bearing axes need it inside apply_axis
            apply_axis(self, &target, father, axis, &name);
        }

        // Apply predicates against each candidate (restore action cursor per node).
        if (npred != 0) {
            NodeSet filtered{};
            for (u32 i = 0; i < u32(target.count); ++i) {
                if (target.is_attrib.get()[i]) continue;
                auto* node = static_cast<TiXmlNode*>(target.nodes.get()[i].get());
                self->actions.position = pred_store;
                if (processor_eval_predicate(self, node, 0)) node_set_add(&filtered, node, 0);
            }
            node_set_clear(&target);
            node_set_copy(&target, &filtered);
            node_set_clear(&filtered);
        }

        expression_stack_push_node_set(&self->stack, &target);
    }

    self->actions.position = end_store;
    node_set_clear(&source);
    node_set_clear(&target);
    str_destruct(&name);
    str_destruct(&lit_step);
}

}  // namespace gowc::xpath
