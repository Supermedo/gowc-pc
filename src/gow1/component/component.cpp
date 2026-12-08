// SuperMedo God of War Collection PC - decompiled GOW1: Component (vtable 0x4d9b50) and the early
// methods of the component unit (property-table queries, XML emit, construct/destruct).
#include "gow1/component/component.h"
#include "gow1/component/binder.h"
#include "gow1/assets/component_server.h"

#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/render/dinkum_vector.h"
#include "gow1/xml/tinyxml.h"
#include "sdk/libc.h"

namespace gowc::xml {
void element_construct(TiXmlElement* self, const char* value);
void element_set_attribute(TiXmlElement* self, const char* name, const char* value);
TiXmlNode* node_link_end_child(TiXmlNode* self, TiXmlNode* node);
}

// not decompiled yet
extern "C" {


extern gowc::u8 g_00563738[];
extern gowc::be<gowc::u64> g_008102f0;
extern gowc::be<gowc::u64> g_008102f8;
extern gowc::u8 g_008102e0[];
}

namespace gowc::component {

using render::SharedPtr;
using render::SharedCount;
using render::SharedCountPtr;
using render::shared_add_ref;
using render::shared_release;

// ---------------------------------------------------------------------------------------------- PropEntry

// @gow1 003ff378 @gow2 003ffec8  the copy constructor: the header words, both strings copy-constructed, the message
// shared_ptr copied with a strong reference added
PropEntry::PropEntry(const PropEntry& o)
    : id(o.id), key0(o.key0), key1(o.key1), delay(o.delay), flag(o.flag),
      condition(o.condition), condition_b(o.condition_b), tag(o.tag) {
    std::memcpy(origin, o.origin, sizeof(origin));
    if (SharedCount* pn = tag.pn.get()) shared_add_ref(pn);
}

// the assignment (inlined into 0x435620): the header, both strings assign(right, 0, npos), then the
// shared_ptr: px first; a different count block gets a reference before the old one is let go
PropEntry& PropEntry::operator=(const PropEntry& o) {
    id = o.id;
    key0 = o.key0;
    key1 = o.key1;
    std::memcpy(origin, o.origin, sizeof(origin));
    delay = o.delay;
    flag = o.flag;
    condition = o.condition;
    condition_b = o.condition_b;
    tag.px = o.tag.px;
    SharedCount* pn = tag.pn.get();
    SharedCount* npn = o.tag.pn.get();
    if (pn != npn) {
        if (npn) shared_add_ref(npn);
        if (pn) shared_release(pn);
        tag.pn = npn;
    }
    return *this;
}

// @gow1 0026c1e8 @gow2 001f8320 @gow1 0026c060 @gow2 001f8198  the destructor: the message released, then condition_b and condition (_Tidy(true))
PropEntry::~PropEntry() {
    if (SharedCount* pn = tag.pn.get()) shared_release(pn);
}
void prop_entry_destruct(PropEntry* self) { self->~PropEntry(); }

// @gow1 0026c370 @gow2 001f84a8 @gow1 0026c8ec @gow2 001f8a24
void prop_entry_construct(PropEntry* self, u32 id, const be<u64>* key, const SharedPtr<BinderTag>* msg,
                          f64 delay, s32 flag, const ps3std::string* condition,
                          const ps3std::string* condition_b) {
    self->id = id;
    self->key0 = key[0];
    self->key1 = key[1];
    std::memcpy(self->origin, key, sizeof(self->origin));
    self->flag = flag;
    self->delay = f32(delay);
    new (&self->condition) ps3std::string(*condition);
    new (&self->condition_b) ps3std::string(*condition_b);
    self->tag.px = msg->px;
    self->tag.pn = msg->pn;
    if (SharedCount* pn = self->tag.pn.get()) shared_add_ref(pn);
}

// @gow1 00435620 @gow2 0047e250  vector<PropEntry>::operator= (its _Xlen inlined)
ps3std::vector<PropEntry>* prop_vec_assign(ps3std::vector<PropEntry>* d, const ps3std::vector<PropEntry>* s) {
    return render::dinkum::assign(d, s, [] { ps3std::throw_length_error("vector<T> too long"); });
}

// ---------------------------------------------------------------------------------------------- helpers

static void release_prop_vector(ps3std::vector<PropEntry>* v) {
    PropEntry* first = v->first.get();
    if (!first) return;
    PropEntry* last = v->last.get();
    for (PropEntry* e = first; e != last; ++e) prop_entry_destruct(e);
    mem::free_checked(first);
    v->first = nullptr;
    v->last = nullptr;
    v->end = nullptr;
}

static void add_ref_copy(SharedPtr<ComponentType>* dst, const SharedPtr<ComponentType>* src) {
    dst->px = src->px;
    dst->pn = src->pn;
    if (SharedCount* pn = src->pn.get()) shared_add_ref(pn);
}

static void release_shared(SharedPtr<ComponentType>* p) {
    if (SharedCount* pn = p->pn.get()) {
        p->px = nullptr;
        p->pn = nullptr;
        shared_release(pn);
    }
}

static void* server_at(void* server_obj) {
    return reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(server_obj) + 0x90)->get();
}

// ---------------------------------------------------------------------------------------------- vector selects

// @gow1 002df094 @gow2 0033c674
ps3std::vector<PropEntry>* component_props(Component* c) {
    if (prop_vector_active(&c->props_local)) return &c->props_local;
    return type_props(c->type.px.get());
}

// @gow1 002df15c @gow2 0033c73c
ps3std::vector<PropEntry>* component_groups(Component* c) {
    if (prop_vector_active(&c->groups_local)) return &c->groups_local;
    return type_groups(c->type.px.get());
}

// ---------------------------------------------------------------------------------------------- holder (+8 → identifier)

struct ComponentHolder {
    u8 _00[8];
    bep<void> ident;   // 0x08
};

// @gow1 002dec0c @gow2 0033c1ec
char* holder_ident_name(ComponentHolder* h) { return assets::game_object_desc_name(static_cast<assets::GameObject*>(h->ident.get())); }

// @gow1 002dec38 @gow2 0033c218
void holder_ident_apply(ComponentHolder* h, void* ctx) { assets::game_object_post_tag(static_cast<assets::GameObject*>(h->ident.get()),
                                                                         static_cast<assets::ComponentServer*>(ctx)); }

// ---------------------------------------------------------------------------------------------- property queries

// @gow1 002dec60 @gow2 0033c240
void* component_find_prop_match(Component* c, u32 id, void* arg) {
    ps3std::vector<PropEntry>* v = component_props(c);
    u8 key_copy[16];
    for (PropEntry* e = v->first.get(); e != v->last.get(); ++e) {
        if (u32(e->id) != id) continue;
        std::memcpy(key_copy, &e->key0, 16);
        if (void* hit = assets::id_find_instance(reinterpret_cast<const assets::ComponentId*>(key_copy), static_cast<assets::ComponentServer*>(arg))) return hit;
    }
    return nullptr;
}

// @gow1 002ded74 @gow2 0033c354
void* component_find_prop_match2(Component* c, u32 id, void* a, void* b) {
    ps3std::vector<PropEntry>* v = component_props(c);
    for (PropEntry* e = v->first.get(); e != v->last.get(); ++e) {
        if (u32(e->id) != id) continue;
        if (void* hit = assets::id_find_filtered(reinterpret_cast<const assets::ComponentId*>(&e->key0), static_cast<assets::ComponentServer*>(a), static_cast<assets::ComponentFilter*>(b))) return hit;
    }
    return nullptr;
}

// @gow1 002dee88 @gow2 0033c468
void component_apply_prop(Component* self, void* server_obj, PropEntry* prop, void* ctx_a, void* ctx_b) {
    void* server;
    if (u32(prop->condition.mysize) == 0) {
        server = server_at(server_obj);
    } else {
        if (!self->vt->slot_20(self, &prop->condition)) return;
        server = server_at(server_obj);
    }
    void* buf = &self->buffer;
    if (!ctx_a) ctx_a = buf;
    if (!ctx_b) ctx_b = g_00563738;
    // PS3 ABI: r5=Component+0x10 (always), r6/r7 = caller ctxs (or defaults)
    binder_apply(static_cast<Binder*>(server), prop, buf, ctx_a, ctx_b);
}

// @gow1 002def98 @gow2 0033c578
char* component_type_name_field(Component* self) {
    return reinterpret_cast<char*>(self->type.px.get()) + 8;
}

// @gow1 002defa8 @gow2 0033c588
xml::TiXmlElement* component_to_xml(Component* self, void* /*unused*/, xml::TiXmlNode* parent) {
    auto* el = static_cast<xml::TiXmlElement*>(mem::alloc(sizeof(xml::TiXmlElement)));
    xml::element_construct(el, "Component");
    ComponentType* t = self->type.px.get();
    xml::element_set_attribute(el, "groupName", t->vt->group_name(t));
    xml::element_set_attribute(el, "typeName", t->vt->type_name(t));
    xml::node_link_end_child(parent, el);
    return el;
}

// @gow1 002df0cc @gow2 0033c6ac
u32 component_has_group_id(Component* c, u32 id) {
    ps3std::vector<PropEntry>* v = component_groups(c);
    for (PropEntry* e = v->first.get(); e != v->last.get(); ++e) {
        if (u32(e->id) == id) return 1;
    }
    return 0;
}

// @gow1 002df194 @gow2 0033c774
s32 component_sum_props_a(Component* c, void* a, u32 id, void* b) {
    ps3std::vector<PropEntry>* v = component_props(c);
    s32 sum = 0;
    for (PropEntry* e = v->first.get(); e != v->last.get(); ++e) {
        if (u32(e->id) == id) sum += s32(assets::server_collect(static_cast<assets::ComponentServer*>(a),
                                              reinterpret_cast<const assets::ComponentId*>(&e->key0),
                                              static_cast<ps3std::vector<bep<Component>>*>(b)));
    }
    return sum;
}

// @gow1 002df29c @gow2 0033c87c
s32 component_sum_props_b(Component* c, void* a, u32 id, void* b) {
    ps3std::vector<PropEntry>* v = component_props(c);
    s32 sum = 0;
    for (PropEntry* e = v->first.get(); e != v->last.get(); ++e) {
        if (u32(e->id) == id) sum += s32(assets::server_collect(static_cast<assets::ComponentServer*>(a),
                                              reinterpret_cast<const assets::ComponentId*>(&e->key0),
                                              static_cast<ps3std::vector<bep<Component>>*>(b)));
    }
    return sum;
}

// @gow1 002df3a4 @gow2 0033c984
void* component_find_prop_keys(Component* c, u32 id) {
    ps3std::vector<PropEntry>* v = component_props(c);
    for (PropEntry* e = v->first.get(); e != v->last.get(); ++e) {
        if (u32(e->id) == id) return &e->key0;
    }
    return g_008102e0;
}

// @gow1 002df434 @gow2 0033ca14
bool component_types_differ(Component* self) {
    u32 x = u32(self->type.px.addr) ^ u32(self->type_src.px.addr);
    s32 sign = s32(x) >> 31;
    return u32(sign - (sign ^ s32(x))) >> 31;
}

// @gow1 002df458 @gow2 0033ca38
BindState* bind_state_from_pair(BindState* out, Component* c, void* timed) {
    // r4+8 is loaded as a pointer to a record that holds a double at +0x10 (see ctor: _08 starts 0;
    // callers that reach this path have stored a pointer there).
    auto* p8 = reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(c) + 8);
    f64 d0 = *reinterpret_cast<be<f64>*>(reinterpret_cast<u8*>(timed) + 0x18);
    f64 d1 = *reinterpret_cast<be<f64>*>(reinterpret_cast<u8*>(p8->get()) + 0x10);
    out->value_ptr = reinterpret_cast<u8*>(timed) + 0x10;
    out->buffer = c->buffer;
    out->v0 = d0;
    out->v0f = f32(d0);
    out->v1 = d1;
    out->v1_copy = d1;
    out->v1f = f32(d1);
    out->v1f_b = f32(d1);
    out->src_c = timed;
    out->src_b = c;
    out->buf_owner.px = nullptr;
    out->buf_owner.pn = nullptr;
    return out;
}

// @gow1 002df4a8 @gow2 0033ca88
void component_ensure_buffer(Component* self) {
    if (self->buffer) return;
    u32 n = u32(*type_buffer_size(self->type.px.get()));
    if (n == 0) {
        self->buffer = nullptr;
        mem::free_checked(nullptr);
        return;
    }
    void* p = sdk::malloc(n);
    void* old = self->buffer.get();
    self->buffer = p;
    mem::free_checked(old);
}

// @gow1 002df530 @gow2 0033cb10
void component_apply_matching_groups(Component* self, void* server_obj, u32 id, void* ctx_a, void* ctx_b) {
    ps3std::vector<PropEntry>* v = component_groups(self);
    for (PropEntry* e = v->first.get(); e != v->last.get(); ++e) {
        if (u32(e->id) != id) continue;
        void* server;
        if (u32(e->condition.mysize) == 0) {
            server = server_at(server_obj);
        } else {
            if (!self->vt->slot_20(self, &e->condition)) continue;
            server = server_at(server_obj);
        }
        void* buf = &self->buffer;
        void* a = ctx_a ? ctx_a : buf;
        void* b = ctx_b ? ctx_b : static_cast<void*>(g_00563738);
        binder_apply(static_cast<Binder*>(server), e, buf, a, b);
    }
}

// @gow1 002df6e4 @gow2 0033ccc4
void* component_find_prop_match2_b(Component* c, u32 id, void* a, void* b) {
    ps3std::vector<PropEntry>* v = component_props(c);
    for (PropEntry* e = v->first.get(); e != v->last.get(); ++e) {
        if (u32(e->id) != id) continue;
        if (void* hit = assets::id_find_filtered(reinterpret_cast<const assets::ComponentId*>(&e->key0), static_cast<assets::ComponentServer*>(a), static_cast<assets::ComponentFilter*>(b))) return hit;
    }
    return nullptr;
}

// @gow1 002df7e4 @gow2 0033cdc4
void* component_find_prop_match_b(Component* c, u32 id, void* arg) {
    ps3std::vector<PropEntry>* v = component_props(c);
    u8 key_copy[16];
    for (PropEntry* e = v->first.get(); e != v->last.get(); ++e) {
        if (u32(e->id) != id) continue;
        std::memcpy(key_copy, &e->key0, 16);
        if (void* hit = assets::id_find_instance(reinterpret_cast<const assets::ComponentId*>(key_copy), static_cast<assets::ComponentServer*>(arg))) return hit;
    }
    return nullptr;
}

// @gow1 002dfa28 @gow2 0033d008
BindState* bind_state_from_pair_zero(BindState* out, Component* c, void* timed) {
    component_ensure_buffer(c);
    f64 d0 = *reinterpret_cast<be<f64>*>(reinterpret_cast<u8*>(timed) + 0x18);
    out->value_ptr = reinterpret_cast<u8*>(timed) + 0x10;
    out->buffer = c->buffer;
    out->src_c = timed;
    out->src_b = c;
    out->v0 = d0;
    out->v0f = f32(d0);
    out->v1 = 0.0;
    out->v1_copy = 0.0;
    out->v1f = 0.f;
    out->v1f_b = 0.f;
    out->buf_owner.px = nullptr;
    out->buf_owner.pn = nullptr;
    return out;
}


// @gow1 002dfb20 @gow2 0033d100
BindState* bind_state_from_pair_alloc(BindState* out, Component* c, void* timed, u32* size_slot) {
    void* buf = nullptr;
    if (u32(*reinterpret_cast<be<u32>*>(size_slot)) != 0)
        buf = sdk::malloc(u32(*reinterpret_cast<be<u32>*>(size_slot)));
    auto* p8 = reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(c) + 8);
    f64 d0 = *reinterpret_cast<be<f64>*>(reinterpret_cast<u8*>(timed) + 0x18);
    f64 d1 = *reinterpret_cast<be<f64>*>(reinterpret_cast<u8*>(p8->get()) + 0x10);
    out->value_ptr = reinterpret_cast<u8*>(timed) + 0x10;
    out->buffer = buf;
    out->src_c = timed;
    out->src_b = c;
    out->buf_owner.px = static_cast<u8*>(buf);
    out->v0 = d0;
    out->v0f = f32(d0);
    out->v1 = d1;
    out->v1_copy = d1;
    out->v1f = f32(d1);
    out->v1f_b = f32(d1);
    out->buf_owner.pn = nullptr;
    auto* pn = static_cast<SharedCountPtr*>(mem::alloc(sizeof(SharedCountPtr)));
    pn->vt = &render::g_shared_count_base_vt;
    pn->vt = &g_buffer_count_vt;
    pn->use_count = 1;
    pn->weak_count = 1;
    pn->px = buf;
    out->buf_owner.pn = pn;
    return out;
}

// @gow1 002df904 @gow2 0033cee4
void* component_owner_field20(void* holder) {
    // *(holder+8) + 0x50 is a SharedPtr; return px+0x20 (temporary add_ref/release is a no-op when live)
    auto* p8 = reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(holder) + 8);
    auto* sp = reinterpret_cast<SharedPtr<u8>*>(static_cast<u8*>(p8->get()) + 0x50);
    SharedCount* pn = sp->pn.get();
    u8* px = sp->px.get();
    if (pn) {
        shared_add_ref(pn);
        shared_release(pn);
    }
    return px + 0x20;
}

// @gow1 002dfda0 @gow2 0033d380
void component_post_prop_message(Component* self, void* server_obj, u32 msg_payload, void* key,
                                 void* ctx_a, f64 delay, s32 flag, void* extra_a, u32 extra_b,
                                 void* ctx_b) {
    auto* msg = static_cast<PropMessage*>(mem::alloc(sizeof(PropMessage)));
    binder_tag_construct(msg);
    msg->vt = &g_binder_tag_vt;
    msg->payload = msg_payload;

    auto* pn = static_cast<SharedCountPtr*>(mem::alloc(sizeof(SharedCountPtr)));
    pn->vt = &render::g_shared_count_base_vt;
    pn->vt = &g_binder_tag_count_vt;
    pn->use_count = 1;
    pn->weak_count = 1;
    pn->px = msg;

    SharedPtr<PropMessage> held;
    held.px = msg;
    held.pn = pn;

    alignas(8) u8 prop_buf[sizeof(PropEntry)];
    auto* prop = reinterpret_cast<PropEntry*>(prop_buf);
    prop_entry_construct(prop, 0, static_cast<const be<u64>*>(key), &held, delay, flag,
                         static_cast<const ps3std::string*>(extra_a),
                         reinterpret_cast<const ps3std::string*>(uintptr_t(extra_b)));

    void* server = server_at(server_obj);
    void* mid = reinterpret_cast<u8*>(self) + 0x10;   // PS3 passes Component+0x10 as the buf slot
    void* a = ctx_a ? ctx_a : mid;
    void* b = ctx_b ? ctx_b : static_cast<void*>(g_00563738);
    binder_apply(static_cast<Binder*>(server), prop, mid, a, b);
    prop_entry_destruct(prop);

    if (SharedCount* c = held.pn.get()) {
        held.px = nullptr;
        held.pn = nullptr;
        shared_release(c);
    }
}


// @gow1 002dfc3c @gow2 0033d21c
void component_rebind(Component* self) {
    ComponentType* src = self->type_src.px.get();
    void* cloned = src->vt->slot_18(src);
    auto* pn = static_cast<render::SharedCountPtr*>(mem::alloc(sizeof(render::SharedCountPtr)));
    pn->vt = &render::g_shared_count_base_vt;
    pn->vt = &render::g_shared_count_type_vt;
    pn->use_count = 1;
    pn->weak_count = 1;
    pn->px = cloned;
    SharedCount* old = self->type.pn.get();
    self->type.pn = pn;
    self->type.px = static_cast<ComponentType*>(cloned);
    if (old) shared_release(old);
}

// ---------------------------------------------------------------------------------------------- construct / destruct

static void component_construct_common(Component* self, const SharedPtr<ComponentType>* type) {
    self->vt = &g_component_vt;
    self->buffer = nullptr;
    self->_08 = 0;
    self->_10 = u64(g_008102f0);
    self->_18 = u64(g_008102f8);
    add_ref_copy(&self->type, type);
    add_ref_copy(&self->type_src, type);
}

// @gow1 004366d0 @gow2 0047f300  vector<PropEntry>::_Buy(n): empty, then storage for n (the constructors ask for none)
bool prop_vec_buy(ps3std::vector<PropEntry>* v, u32 n) {
    return render::dinkum::buy(v, n, [] { ps3std::throw_length_error("vector<T> too long"); });
}

// @gow1 002e0ab4 @gow2 0033e094
void component_construct(Component* self, const SharedPtr<ComponentType>* type) {
    component_construct_common(self, type);
    prop_vec_buy(&self->groups_local, 0);
    prop_vec_buy(&self->props_local, 0);
}

// @gow1 002e0b98 @gow2 0033e178
void component_construct_empty_props(Component* self, const SharedPtr<ComponentType>* type) {
    component_construct_common(self, type);
    prop_vec_buy(&self->groups_local, 0);
    self->props_local.first = nullptr;
    self->props_local.last = nullptr;
    self->props_local.end = nullptr;
}

static void component_destruct_body(Component* self) {
    self->vt = &g_component_vt;
    release_prop_vector(&self->props_local);
    release_prop_vector(&self->groups_local);
    release_shared(&self->type_src);
    release_shared(&self->type);
    mem::free_checked(self->buffer.get());
    self->buffer = nullptr;
}

// @gow1 002e0284 @gow2 0033d864 @gow1 002e04f0 @gow2 0033dad0
void component_destruct(Component* self) { component_destruct_body(self); }

// @gow1 002e0000 @gow2 0033d5e0
void component_destroy(Component* self) {
    component_destruct_body(self);
    mem::free_checked(self);
}

// @gow1 002e0758 @gow2 0033dd38
void component_pull_type_tables(Component* self) {
    if (!prop_vector_active(&self->groups_local))
        prop_vec_assign(&self->groups_local, type_groups(self->type.px.get()));
    if (!prop_vector_active(&self->props_local))
        prop_vec_assign(&self->props_local, type_props(self->type.px.get()));
}

// tag object on a PropEntry (+0x68): only slot 0x10 is used here
struct PropTag;
struct PropTagVt {
    void (*dtor)(PropTag*);       // 0x00
    void (*destroy)(PropTag*);    // 0x04
    void (*slot_08)(PropTag*);    // 0x08
    void (*slot_0c)(PropTag*);    // 0x0c
    u32 (*id)(PropTag*);          // 0x10
};
struct PropTag {
    bep<const PropTagVt> vt;
};

static void bind_keys_in(ps3std::vector<PropEntry>* v, void* a, void* b, void* c, u32* filter_id) {
    for (PropEntry* e = v->first.get(); e != v->last.get(); ++e) {
        if (filter_id) {
            auto* tag = reinterpret_cast<PropTag*>(e->tag.px.get());
            if (tag && tag->vt->id(tag) == *filter_id) continue;
        }
        void* hit = assets::game_object_find_component_deep(static_cast<assets::GameObject*>(b), a,
                                                            reinterpret_cast<const assets::ComponentId*>(e->origin));
        if (!hit && c)
            hit = assets::game_object_find_component(static_cast<assets::GameObject*>(c),
                                                     reinterpret_cast<const assets::ComponentId*>(e->origin));
        if (hit) {
            e->key0 = *reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(hit) + 0x10);
            e->key1 = *reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(hit) + 0x18);
        }
    }
}

// @gow1 002e0808 @gow2 0033dde8
void component_bind_prop_keys(Component* self, void* a, void* b, void* c, u32* filter_id) {
    if (!prop_vector_active(&self->groups_local))
        prop_vec_assign(&self->groups_local, type_groups(self->type.px.get()));
    if (!prop_vector_active(&self->props_local))
        prop_vec_assign(&self->props_local, type_props(self->type.px.get()));
    bind_keys_in(&self->groups_local, a, b, c, filter_id);
    bind_keys_in(&self->props_local, a, b, c, filter_id);
}

// ---------------------------------------------------------------------------------------------- vtable

static void component_dtor_slot(Component* self) { component_destruct(self); }
static void component_destroy_slot(Component* self) { component_destroy(self); }


const ComponentVt g_component_vt = {   // @gow1 004d9b50 @gow2 00518708
    component_dtor_slot,
    component_destroy_slot,
    component_attach,
    component_slot_0c,
    component_detach,
    component_slot_14,
    component_slot_18,
    component_slot_1c,
    component_slot_20,
    component_rebind,
    component_to_xml,
    component_group_name,
    component_type_name,
};

}  // namespace gowc::component
