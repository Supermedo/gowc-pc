// SuperMedo God of War Collection PC - decompiled GOW1: the component server's lookups (0x2d4388-0x2d5a74):
// the id -> Component maps (the multimap at +0x50 and the hash_map of instance ids at +0x5c), the binding
// map, type change notification, and the (id, shared_ptr, word) record vectors.
#include "gow1/assets/component_server.h"

#include "gow1/mem/heap.h"

extern "C" {
extern gowc::assets::ComponentId g_00810320;    // the id server_refresh looks bindings up with
}

namespace gowc::assets {

using component::Component;
using component::ComponentType;
using component::TypeChangeMessage;

// @gow1 002d4388 @gow2 00331968  find(id) over a vector of (id, ptr, word) records: the record, or null
IdSlot* id_slot_find(ps3std::vector<IdSlot>* v, s32 id) {
    for (IdSlot* p = v->first.get(); p != v->last.get(); ++p)
        if (s32(p->id) == id) return p;
    return nullptr;
}

// @gow1 002d43dc @gow2 003319bc  tell a type that its components changed: {arg, the host's stamp, 1} to its vt slot 2
// with its body at +0x38, then vt slot 3
void server_post_type_change(ComponentServer* self, ComponentType* type, u32 arg) {
    ServerHost* host = self->host.get();
    TypeChangeMessage msg;
    msg.stamp = host->vt->stamp(host);
    msg.arg = arg;
    msg.one = 1;
    type->vt->on_change(type, &msg, reinterpret_cast<u8*>(type) + 0x38);
    type->vt->after_change(type);
}

// @gow1 002d44b0 @gow2 00331a90 @gow1 002d4c98 @gow2 00332278  the Component with this instance id (hash_map at +0x5c), or null
Component* server_find_instance(ComponentServer* self, const ComponentId* id) {
    HashNode* n = hash_find(&self->instances, id);
    return n ? n->comp.get() : nullptr;
}

// @gow1 002d45a8 @gow2 00331b88  the binding of id whose type is `type` (or, walking the owner chain of the game object
// `type` names in the type map, one whose owner id equals `type`); else the first binding of id; null
// without one
Binding* server_find_binding(ComponentServer* self, const ComponentId* id, const ComponentId* type) {
    BindingMap& m = self->bindings;
    BindingMap::Node* last = m.upper_bound(*id);
    for (BindingMap::Node* n = m.lower_bound(*id); n != last; n = BindingMap::next(n)) {
        Binding* b = &n->value.binding;
        if (b->type == *type) return b;
        auto* key = reinterpret_cast<u64*>(const_cast<ComponentId*>(type));
        for (auto* g = reinterpret_cast<GameObject*>(component::keymap_find(&self->types, key)); g;) {
            if (g->owner == *type) return b;
            g = reinterpret_cast<GameObject*>(component::keymap_find(&self->types, reinterpret_cast<u64*>(&g->owner)));
        }
    }
    BindingMap::Node* n = m.find(*id);
    return n == m.head.get() ? nullptr : &n->value.binding;
}

// @gow1 002d4900 @gow2 00331ee0 @gow1 002d49fc @gow2 00331fdc  vt slot 2: delete every retired type record, then empty the vector
void server_delete_retired(ComponentServer* self) {
    ps3std::vector<bep<GameObject>>& v = self->retired;
    for (bep<GameObject>* p = v.first.get(); p != v.last.get(); ++p)
        if (GameObject* o = p->get()) o->vt->destroy(o);
    if (v.last.get() != v.first.get()) v.last = v.first;
}

// @gow1 002d4a00 @gow2 00331fe0 @gow1 002d5a74 @gow2 00333054  the Component with this id: an instance id from the hash_map, a type id
// from the first entry of the multimap at +0x50; null without one
Component* server_find(ComponentServer* self, const ComponentId* id) {
    if (id_is_instance(id)) {
        ComponentId key = *id;
        return server_find_instance(self, &key);
    }
    ComponentMap& m = self->components;
    ComponentMap::Node* first = m.lower_bound(*id);
    if (first == m.upper_bound(*id)) return nullptr;
    return first->value.comp.get();
}

// @gow1 002d4b9c @gow2 0033217c  add a type record to the type map (component::keymap_insert_if on +0x34)
void server_register_type(ComponentServer* self, void* type_record) {
    component::keymap_insert_if(&self->types, type_record);
}

// @gow1 002d4bc8 @gow2 003321a8 @gow1 002d4d64 @gow2 00332344  the word at +8 of the Component with this instance id (0 without one)
u32 server_find_instance_08(ComponentServer* self, const ComponentId* id) {
    HashNode* n = hash_find(&self->instances, id);
    return n ? u32(n->comp->_08) : 0;
}

// @gow1 002d4e58 @gow2 00332438  a copy of the shared_ptr of the record with this id (empty without one)
render::SharedPtr<void>* id_slot_get_ptr(render::SharedPtr<void>* out, ps3std::vector<IdSlot>* v, s32 id) {
    IdSlot* p = id_slot_find(v, id);
    if (!p) {
        out->pn = nullptr;
        out->px = nullptr;
        return out;
    }
    render::SharedCount* pn = p->ptr.pn.get();
    out->px = p->ptr.px;
    out->pn = pn;
    if (pn) render::shared_add_ref(pn);
    return out;
}

// @gow1 002d4eec @gow2 003324cc  the word of the record with this id (0 without one)
s32 id_slot_get_value(ps3std::vector<IdSlot>* v, s32 id) {
    IdSlot* p = id_slot_find(v, id);
    return p ? s32(p->value) : 0;
}

// @gow1 002d4f44 @gow2 00332524  refresh the Components with this id. An id without a binding goes to its instance
// Component (false is returned). A bound id: with `notify`, the first Component is rebound when its types
// are the same, its type is told (server_post_type_change) and it is updated (vt slot 6); without, the
// binding found for g_00810320's type is told first, then every Component whose types are the same is
// updated. Returns true for a bound id.
bool server_refresh(ComponentServer* self, const ComponentId* id, u32 arg, u32 notify) {
    BindingMap& bindings = self->bindings;
    BindingMap::Node* b = bindings.lower_bound(*id);
    if (b == bindings.head.get() || *id < b->value.id) {
        ComponentId key = *id;
        Component* c = server_find_instance(self, &key);
        if (c) {
            if (notify == 0) {
                if (component::component_types_differ(c)) return false;
            } else {
                if (!component::component_types_differ(c)) c->vt->rebind(c);
                server_post_type_change(self, c->type.px.get(), arg);
            }
            c->vt->slot_18(c);
        }
        return false;
    }
    if (u8(notify) == 0) {
        ComponentId key = *id;
        if (Binding* found = server_find_binding(self, &key, &g_00810320))
            server_post_type_change(self, found->item.px.get(), arg);
    }
    ComponentMap& m = self->components;
    ComponentMap::Node* last = m.upper_bound(*id);
    for (ComponentMap::Node* n = m.lower_bound(*id); n != last; n = ComponentMap::next(n)) {
        Component* c = n->value.comp.get();
        if (u8(notify) != 0) {
            if (!component::component_types_differ(c)) c->vt->rebind(c);
            server_post_type_change(self, c->type.px.get(), arg);
            c->vt->slot_18(c);
            return true;
        }
        if (!component::component_types_differ(c)) c->vt->slot_18(c);
    }
    return true;
}

// @gow1 002d5480 @gow2 00332a60 @gow1 002d5928 @gow2 00332f08 @gow1 00430250 @gow2 00478e80  ~vector<(id, shared_ptr, word)>: release every pointer, free the buffer
void id_slot_vector_destruct(ps3std::vector<IdSlot>* v) {
    if (IdSlot* first = v->first.get()) {
        for (IdSlot* p = first; p != v->last.get(); ++p)
            if (render::SharedCount* pn = p->ptr.pn.get()) render::shared_release(pn);
        mem::free_checked(v->first.get());
    }
    v->end = nullptr;
    v->first = nullptr;
    v->last = nullptr;
}

// @gow1 002d55cc @gow2 00332bac @gow1 002d5924 @gow2 00332f04  the first Component with this id that passes `filter` (vt slot 8 of the
// Component, asked only when the filter is set); null without one
Component* server_find_filtered(ComponentServer* self, const ComponentId* id, ComponentFilter* filter) {
    if (id_is_instance(id)) {
        ComponentId key = *id;
        Component* c = server_find_instance(self, &key);
        if (!c || u32(filter->active) == 0 || c->vt->slot_20(c, filter)) return c;
        return nullptr;
    }
    ComponentMap& m = self->components;
    ComponentMap::Node* last = m.upper_bound(*id);
    for (ComponentMap::Node* n = m.lower_bound(*id); n != last; n = ComponentMap::next(n)) {
        Component* c = n->value.comp.get();
        if (u32(filter->active) == 0 || c->vt->slot_20(c, filter)) return c;
    }
    return nullptr;
}

}  // namespace gowc::assets
