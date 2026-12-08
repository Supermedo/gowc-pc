// SuperMedo God of War Collection PC - decompiled GOW1: game objects (vtable 0x4d9b18, see
// component_server.h) and the base Component methods (0x2deaf0-0x2deb3c) next to them.
// Not decompiled yet: 0x2dc04c, 0x2dc6c0, the destructors 0x2dcc24 / 0x2dcf34,
// the constructors 0x2ddf68 / 0x2de684 and 0x2de9ac.
#include <cstring>
#include <memory>
#include <new>

#include "gow1/assets/component_server.h"
#include "gow1/mem/heap.h"
#include "gow1/xml/tinyxml.h"

namespace gowc::assets { gowc::assets::ComponentId* id_make_instance(gowc::assets::ComponentId* out); }   // 0x271458 (B)
extern "C" {
extern gowc::assets::ComponentId g_00810320;   // the no-owner id
// a new instance id: {a running counter, 0xfffffffffffffade} (0x271458, not decompiled yet)
}

namespace gowc::assets {

using component::Component;
using component::ComponentType;

// ------------------------------------------------------------------------------- the GameObject class id

// the class-id object vt slot 4 returns (a vtable and nothing else)
struct GameObjectTypeInfo;
struct GameObjectTypeInfoVt {
    void (*dtor)(GameObjectTypeInfo* self);      // 0x00 0x435060
    void (*destroy)(GameObjectTypeInfo* self);   // 0x04 0x435030
};
struct GameObjectTypeInfo {
    bep<const GameObjectTypeInfoVt> vt;
};

static void type_info_dtor(GameObjectTypeInfo* self);
static void type_info_destroy(GameObjectTypeInfo* self);
static const GameObjectTypeInfoVt g_game_object_type_info_vt = {   // @gow1 004d9b40 @gow2 005186f8
    type_info_dtor,
    type_info_destroy,
};
// @gow1 00435060 @gow2 0047dc90
static void type_info_dtor(GameObjectTypeInfo* self) { self->vt = &g_game_object_type_info_vt; }
// @gow1 00435030 @gow2 0047dc60
static void type_info_destroy(GameObjectTypeInfo* self) {
    self->vt = &g_game_object_type_info_vt;
    mem::free_checked(self);
}

static u8 g_type_info_guard;             // @gow1 00810690
static GameObjectTypeInfo g_type_info;   // @gow1 00810698

// @gow1 002dbed8 @gow2 003394b8  its exit-time destructor (registered with atexit on the PS3: not needed by the port)
[[maybe_unused]] static void type_info_at_exit() { g_type_info.vt = &g_game_object_type_info_vt; }

// @gow1 002db670 @gow2 00338c50  vt slot 4: the class id (a function-local static)
const void* game_object_type_info(GameObject* /*self*/) {
    if (!g_type_info_guard) {
        g_type_info.vt = &g_game_object_type_info_vt;
        g_type_info_guard = 1;
    }
    return &g_type_info;
}

// ----------------------------------------------------------------------------------- the object tree

// @gow1 002db388 @gow2 00338968  the id of the parent (g_00810320 without one)
const ComponentId* game_object_parent_id(GameObject* self) {
    if (GameObject* p = self->parent.get()) return &p->id;
    return &g_00810320;
}

// @gow1 002db3ac @gow2 0033898c
void game_object_set_parent(GameObject* self, GameObject* parent) { self->parent = parent; }

// @gow1 002ddedc @gow2 0033b4bc @gow1 002de5f8 @gow2 0033bbd8  GameObject(id)
void game_object_construct(GameObject* self, const ComponentId* id) {
    self->_10 = 0;
    self->vt = &g_game_object_vt;
    self->_08 = -1;
    self->children.end = nullptr;
    self->children.first = nullptr;
    self->children.last = nullptr;
    self->flags = 0;
    self->id = *id;
    self->parent = nullptr;
    self->owner = g_00810320;
    self->desc.pn = nullptr;
    self->components.end = nullptr;
    self->desc.px = nullptr;
    self->components.first = nullptr;
    self->components.last = nullptr;
    new (&self->name) ps3std::string();
}

// the factory a described object asks for its Components (vt slot 0x10: a Component of the type; the
// shared_ptr goes by value, the caller releases its copy)
struct ComponentFactory;
struct ComponentFactoryVt {
    void* _00[4];
    Component* (*create)(ComponentFactory* self, render::SharedPtr<component::ComponentType>* type);   // 0x10
};
struct ComponentFactory {
    bep<const ComponentFactoryVt> vt;
};

static void shared_add(render::SharedPtr<component::ComponentType>* p) {
    if (render::SharedCount* pn = p->pn.get()) render::shared_add_ref(pn);
}
static void shared_drop(render::SharedPtr<component::ComponentType>* p) {
    if (render::SharedCount* pn = p->pn.get()) render::shared_release(pn);
}

// @gow1 002ddf68 @gow2 0033b548 @gow1 002de684 @gow1 002de9ac @gow2 0033bc64  GameObject(desc, factory, id) (two copies; the table splits
// 0x2de9ac off the second one's loop). The description (+0x34: vector<shared_ptr<ComponentType>>) gives the
// Components: storage reserved for all, then one per type from the factory, pushed in order.
void game_object_construct_described(GameObject* self, const render::SharedPtr<void>* desc,
                                     ComponentFactory* factory, const ComponentId* id) {
    self->_10 = 0;
    self->vt = &g_game_object_vt;
    self->flags = 0;
    self->children.construct();
    self->_08 = -1;
    self->id = *id;
    self->parent = nullptr;
    self->owner = g_00810320;
    self->desc = *desc;
    if (render::SharedCount* pn = self->desc.pn.get()) render::shared_add_ref(pn);
    new (&self->name) ps3std::string();
    self->components.construct();
    using TypePtr = render::SharedPtr<component::ComponentType>;
    auto* types = reinterpret_cast<ps3std::vector<TypePtr>*>(static_cast<u8*>(desc->px.get()) + 0x34);
    // components.reserve(types.size())
    const u32 n = types->first ? u32(types->last.get() - types->first.get()) : 0u;
    if (n > 0x3fffffffu) {
        ps3std::throw_length_error("vector<T> too long");
    }
    const u32 cap = self->components.first ? u32(self->components.end.get() - self->components.first.get()) : 0u;
    if (cap < n) {
        auto* p = static_cast<bep<Component>*>(mem::alloc_aligned(n * 4, 4));
        bep<Component>* old = self->components.first.get();
        bep<Component>* old_last = self->components.last.get();
        bep<Component>* d = p;
        for (bep<Component>* q = old; q != old_last; ++q, ++d) *d = *q;
        u32 size = 0;
        if (old) {
            mem::free_checked(old);
            size = u32(old_last - old);
        }
        self->components.first = p;
        self->components.end = p + n;
        self->components.last = p + size;
    }
    for (TypePtr* t = types->first.get(); t != types->last.get(); ++t) {
        TypePtr held = *t;   // the loop's copy
        shared_add(&held);
        TypePtr arg = held;  // the by-value argument
        shared_add(&arg);
        bep<Component> c = factory->vt->create(factory, &arg);
        shared_drop(&arg);
        component_vec_push_back(&self->components, &c);
        shared_drop(&held);
    }
}

// @gow1 002dcf34 @gow2 0033a514  the identifier: name.assign(s, 0, npos)
void game_object_set_name(GameObject* self, const ps3std::string* s) { self->name.assign(*s, 0, ps3std::string::npos); }

// @gow1 002dc6c0 @gow2 00339ca0  the prop keys of every Component bound, then the same for the children, depth first
void game_object_bind_prop_keys(GameObject* self, void* a, void* b, void* c, u32* filter_id) {
    for (bep<Component>* p = self->components.first.get(); p != self->components.last.get(); ++p)
        component::component_bind_prop_keys(p->get(), a, b, c, filter_id);
    for (bep<GameObject>* p = self->children.first.get(); p != self->children.last.get(); ++p)
        game_object_bind_prop_keys(p->get(), a, b, c, filter_id);
}

// erase `child` from the children (a memmove over it, the last slot dropped)
static bool erase_child(GameObject* self, GameObject* child) {
    bep<GameObject>* last = self->children.last.get();
    for (bep<GameObject>* p = self->children.first.get(); p != last; ++p) {
        if (p->get() != child) continue;
        std::memmove(p, p + 1, u32(reinterpret_cast<u8*>(last) - reinterpret_cast<u8*>(p + 1)));   // @lib gow1 0031c5ec memmove @lib gow2 0036b3a4 memmove
        self->children.last = last - 1;
        return true;
    }
    return false;
}

// @gow1 002db4ec @gow2 00338acc  remove a child (its parent cleared)
void game_object_remove_child(GameObject* self, GameObject* child) {
    if (!erase_child(self, child)) return;
    if (child) child->parent = nullptr;
}

// @gow1 002dddc4 @gow2 0033b3a4  make `child` a child of self (out of its old parent's list first)
void game_object_add_child(GameObject* self, GameObject* child) {
    if (GameObject* old = child->parent.get()) {
        if (erase_child(old, child)) child->parent = nullptr;
    }
    child->parent = self;
    bep<GameObject> held = child;
    object_vec_push_back(&self->children, &held);
}

// @gow1 002db5bc @gow2 00338b9c  take every child out of the server's type map
void game_object_unregister_children(GameObject* self, ComponentServer* server) {
    for (u32 i = 0; self->children.first && i < self->children.size(); ++i)
        server_unregister_type(server, &self->children.first.get()[i]->id);
}

// --------------------------------------------------------------------------------- the Components

// @gow1 002dbb4c @gow2 0033912c @gow1 002db3b4 @gow2 00338994  the Component whose type has this id (null without one)
Component* game_object_find_component(GameObject* self, const ComponentId* type) {
    for (bep<Component>* p = self->components.first.get(); p != self->components.last.get(); ++p)
        if (*item_id((*p)->type.px.get()) == *type) return p->get();
    return nullptr;
}

// @gow1 002dc04c @gow2 0033962c  the same search through the object and then, depth first, its children (the middle
// argument is passed along unused)
Component* game_object_find_component_deep(GameObject* self, void* unused, const ComponentId* type) {
    if (Component* c = game_object_find_component(self, type)) return c;
    for (bep<GameObject>* p = self->children.first.get(); p != self->children.last.get(); ++p)
        if (Component* c = game_object_find_component_deep(p->get(), unused, type)) return c;
    return nullptr;
}

// @gow1 002dbbb0 @gow2 00339190 @gow1 002dbc94 @gow2 00339274  the Component whose type is of this kind (type vt slot 5)
Component* game_object_find_component_kind(GameObject* self, s32 kind) {
    for (bep<Component>* p = self->components.first.get(); p != self->components.last.get(); ++p) {
        ComponentType* t = (*p)->type.px.get();
        if (t->vt->kind(t) == kind) return p->get();
    }
    return nullptr;
}

// @gow1 002dbd64 @gow2 00339344 @gow1 002db804 @gow2 00338de4  the Component whose type is of this kind and sub-kind (vt slots 5 and 4)
Component* game_object_find_component_kinds(GameObject* self, s32 kind, s32 sub_kind) {
    for (bep<Component>* p = self->components.first.get(); p != self->components.last.get(); ++p) {
        ComponentType* t = (*p)->type.px.get();
        if (t->vt->kind(t) == kind && t->vt->sub_kind(t) == sub_kind) return p->get();
    }
    return nullptr;
}

// @gow1 002dbc84 @gow2 00339264  the description's name (desc + 4)
char* game_object_desc_name(GameObject* self) {
    return static_cast<char*>(self->desc.px.get()) + 4;
}

// @gow1 002dbe8c @gow2 0033946c  the binder's tag message for this object; flags bit 0 set
void game_object_post_tag(GameObject* self, ComponentServer* server) {
    component::binder_apply_tag_message(server->binder.get(), &self->id);
    self->flags = u32(self->flags) | 1;
}

// @gow1 002db918 @gow2 00338ef8  vt slot 2: join a server under `owner`: every Component gets a new instance id, is added
// to the server and attached (arg goes on to the Components)
void game_object_attach(GameObject* self, ComponentServer* server, const ComponentId* owner, void* arg) {
    self->owner = *owner;
    for (bep<Component>* p = self->components.first.get(); p != self->components.last.get(); ++p) {
        Component* c = p->get();
        ComponentId id;
        gowc::assets::id_make_instance(&id);
        server_add(server, &id, c);
        c->vt->attach(c, server, self, reinterpret_cast<const u64*>(&id), addr_of(arg));
    }
}

// @gow1 002db6cc @gow2 00338cac  every Component leaves the server (removed, then detached)
void game_object_remove_components(GameObject* self, ComponentServer* server) {
    for (bep<Component>* p = self->components.first.get(); p != self->components.last.get(); ++p) {
        Component* c = p->get();
        server_remove(server, reinterpret_cast<const ComponentId*>(&c->_10));
        c->vt->detach(c, server);
    }
}

// @gow1 002dbee8 @gow2 003394c8  vt slot 3: leave the server: the children's records go, then the Components; flags bit 1
void game_object_detach(GameObject* self, ComponentServer* server) {
    game_object_unregister_children(self, server);   // (inlined)
    game_object_remove_components(self, server);     // (inlined)
    self->flags = u32(self->flags) | 2;
}

// @gow1 002db774 @gow2 00338d54  Component vt slot 5 for every Component
void game_object_components_slot_14(GameObject* self, void* arg) {
    for (bep<Component>* p = self->components.first.get(); p != self->components.last.get(); ++p)
        (*p)->vt->slot_14(p->get(), arg);
}

// @gow1 002dba10 @gow2 00338ff0  vt slot 5: flush the children, then (the first time) Component vt slot 3 for every
// Component; flags bit 2
void game_object_flush(GameObject* self, void* arg) {
    for (bep<GameObject>* p = self->children.first.get(); p != self->children.last.get(); ++p)
        (*p)->vt->flush(p->get(), arg);
    if (!(u32(self->flags) & 4)) {
        for (bep<Component>* p = self->components.first.get(); p != self->components.last.get(); ++p)
            (*p)->vt->slot_0c(p->get(), arg);
    }
    self->flags = u32(self->flags) | 4;
}

// ------------------------------------------------------------------------------------ the destructors

namespace {

template <class T>
void vector_free(ps3std::vector<T>& v) {   // ~vector of trivially destructible elements
    if (v.first) mem::free_checked(v.first.get());
    v.end = nullptr;
    v.first = nullptr;
    v.last = nullptr;
}

}  // namespace

// @gow1 002dd568 @gow2 0033ab48 @gow1 002dcc24 @gow2 0033a204  (two copies) out of its parent's child list (the first match erased), its children orphaned, its
// Components destroyed (vt slot 4), then the members (name, component list, desc, child list)
void game_object_dtor(GameObject* self) {
    self->vt = &g_game_object_vt;
    if (GameObject* p = self->parent.get()) {
        auto& kids = p->children;
        for (bep<GameObject>* it = kids.first.get(); it != kids.last.get(); ++it) {
            if (it->get() != self) continue;
            bep<GameObject>* next = it + 1;
            std::memmove(it, next, u32(reinterpret_cast<u8*>(kids.last.get()) - reinterpret_cast<u8*>(next)) & ~3u);
            self->parent = nullptr;
            kids.last = kids.last.get() - 1;
            break;
        }
    }
    for (bep<GameObject>* it = self->children.first.get(); it != self->children.last.get(); ++it)
        it->get()->parent = nullptr;
    for (bep<Component>* it = self->components.first.get(); it != self->components.last.get(); ++it) {
        if (Component* c = it->get()) c->vt->destroy(c);
    }
    std::destroy_at(&self->name);
    vector_free(self->components);
    if (render::SharedCount* pn = self->desc.pn.get()) render::shared_release(pn);
    vector_free(self->children);
}

// @gow1 002dd24c @gow2 0033a82c  the destructor, then the object freed
void game_object_destroy(GameObject* self) {
    game_object_dtor(self);
    mem::free_checked(self);
}

// @gow1 002dd874 @gow2 0033ae54  vt slot 0x18: a <GameObject name="<desc name>" [identifier="<name>"]> element, its
// Components' and then its children's elements inside, linked under parent when given
void* game_object_to_xml(GameObject* self, void* a, void* parent) {
    auto* el = static_cast<xml::TiXmlElement*>(mem::alloc(0x98));
    xml::element_construct(el, "GameObject");
    {
        ps3std::string key;
        key.assign("name");
        xml::element_set_attribute(el, reinterpret_cast<const xml::StdString*>(&key),
                                   reinterpret_cast<const xml::StdString*>(static_cast<u8*>(self->desc.px.get()) + 4));
    }
    {
        ps3std::string unused;   // built and dropped on the PS3 as well
        if (self->name.size() != 0) {
            ps3std::string key;
            key.assign("identifier");
            xml::element_set_attribute(el, reinterpret_cast<const xml::StdString*>(&key),
                                       reinterpret_cast<const xml::StdString*>(&self->name));
        }
    }
    for (bep<Component>* it = self->components.first.get(); it != self->components.last.get(); ++it) {
        Component* c = it->get();
        c->vt->to_xml(c, a, el);
    }
    for (bep<GameObject>* it = self->children.first.get(); it != self->children.last.get(); ++it) {
        GameObject* ch = it->get();
        ch->vt->to_xml(ch, a, el);
    }
    if (parent) xml::node_link_end_child(static_cast<xml::TiXmlNode*>(parent), reinterpret_cast<xml::TiXmlNode*>(el));
    return el;
}

const GameObjectVt g_game_object_vt = {   // @gow1 004d9b18 @gow2 005186d0
    game_object_dtor,
    game_object_destroy,
    game_object_attach,
    game_object_detach,
    game_object_type_info,
    game_object_flush,
    game_object_to_xml,
};

}  // namespace gowc::assets

// ------------------------------------------------------------------------------ the base Component

namespace gowc::component {

// @gow1 002deaf0 @gow2 0033c0d0  the id of the Component's owner game object
assets::ComponentId* component_owner_id(Component* self) {
    return &ptr<assets::GameObject>(u32(self->_08))->id;
}

// @gow1 002deb00 @gow2 0033c0e0  vt slot 2: keep the owner and the instance id
void component_attach(Component* self, void* /*server*/, void* owner, const u64* id, u32 /*arg*/) {
    auto* words = reinterpret_cast<const be<u64>*>(id);   // the id as it lies in memory
    self->_10 = words[0];
    self->_08 = addr_of(owner);
    self->_18 = words[1];
}

// @gow1 002deb18 @gow2 0033c0f8
void component_slot_0c(Component*, void*) {}
// @gow1 002deb1c @gow2 0033c0fc
void component_detach(Component*, void*) {}
// @gow1 002deb20 @gow2 0033c100
void component_slot_14(Component*, void*) {}
// @gow1 002deb24 @gow2 0033c104
void component_slot_18(Component*) {}
// @gow1 002deb28 @gow2 0033c108
void component_slot_1c(Component*) {}
// @gow1 002deb2c @gow2 0033c10c
u32 component_slot_20(Component*, void*) { return 1; }
// @gow1 002deb34 @gow2 0033c114
const char* component_group_name(Component*) { return "Unknown"; }
// @gow1 002deb3c @gow2 0033c11c
const char* component_type_name(Component*) { return "Unknown"; }

}  // namespace gowc::component
