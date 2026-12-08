// SuperMedo God of War Collection PC - decompiled GOW1: the binary component-type reader. See type_reader.h. Only version 4 model files reach it.
#include "gow1/component/type_reader.h"

#include "gow1/assets/std_error.h"
#include "gow1/component/binder.h"
#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"
#include "gow1/render/dinkum_vector.h"

namespace gowc::component {

using render::SharedCount;

namespace {

// one byte; the PS3 zeroes it first (an exhausted reader leaves it 0)
u8 read_byte(core::Reader* r) {
    u8 b = 0;
    core::reader_read(r, &b, 1);
    return b;
}

// a 7-bit varint length, then that many bytes, into s (string(n, ' ') filled byte by byte; inlined at
// every use)
void read_string(ps3std::string* s, core::Reader* r) {
    u32 length = 0;
    u32 shift = 0;
    for (;;) {
        const u8 b = read_byte(r);
        length |= u32(b & 0x7f) << (shift & 31);
        shift += 7;
        if (!(b & 0x80)) break;
    }
    s->assign(length, ' ');
    char* p = s->myptr();
    for (u32 i = 0; i < length; ++i) p[i] = char(read_byte(r));
}

[[noreturn]] void xlen() { assets::vector_xlen(); }

// push_back with the type's out-of-line insert when full
void push_type(ps3std::vector<CountedPtr<ComponentType>>* v, const CountedPtr<ComponentType>& p) {
    render::dinkum::push_back(v, p, [](auto* vec, auto* where, u32, const auto* val) {
        bep<CountedPtr<ComponentType>> it;
        type_vec_insert(&it, vec, where, val);
    });
}
void push_node(ps3std::vector<CountedPtr<TypeNode>>* v, const CountedPtr<TypeNode>& p) {
    render::dinkum::push_back(v, p, [](auto* vec, auto* where, u32, const auto* val) {
        bep<CountedPtr<TypeNode>> it;
        node_vec_insert(&it, vec, where, val);
    });
}
void push_prop(ps3std::vector<PropEntry>* v, const PropEntry& e) {
    render::dinkum::push_back(v, e, [](auto* vec, auto* where, u32 n, const auto* val) {
        prop_vec_insert_n(vec, where, n, val);
    });
}

// insert(where, val) over _Insert_n(where, 1, val)
template <class T>
bep<T>* vec_insert(bep<T>* out, ps3std::vector<T>* v, T* where, const T* val) {
    const u32 off = v->size() == 0 ? 0 : u32(where - v->first.get());
    render::dinkum::insert_n(v, where, 1, *val, xlen);
    *out = v->first.get() + off;
    return out;
}

}  // namespace

// ---------------------------------------------------------------------------------------------- type node

const TypeNodeVt g_type_node_vt = {   // @gow1 004d8608 @gow2 00513370
    type_node_destruct, type_node_destroy,
};

// @gow1 0026e760 @gow2 0018c958 @gow1 0026e34c @gow2 0018c544
void type_node_construct(TypeNode* self, const be<u64>* id, const ps3std::string* name, u32 kind,
                         const ps3std::vector<CountedPtr<ComponentType>>* types) {
    self->vt = &g_type_node_vt;
    new (&self->name) ps3std::string(*name);
    self->id[0] = id[0];
    self->kind = kind;
    self->id[1] = id[1];
    render::dinkum::copy_construct(&self->types, types, xlen);
    self->children.construct();
}

// @gow1 0026dddc @gow2 0018bfd4 @gow1 0026db10 @gow2 0018bd08  the children, the types, then the name
void type_node_destruct(TypeNode* self) {
    self->vt = &g_type_node_vt;
    render::dinkum::tidy(&self->children);
    render::dinkum::tidy(&self->types);
    self->name.~basic_string();
}

// @gow1 0026e0a8 @gow2 0018c2a0
void type_node_destroy(TypeNode* self) {
    type_node_destruct(self);
    mem::free_checked(self);
}

// @gow1 0026eb70 @gow2 0018cd68  a node: a word (skipped), the id, the name, the kind, the types (each made by the
// source, its tables read, held by a shared_ptr), then the children
TypeNode* type_node_read(core::Reader* r, TypeSource* src) {
    core::read_be<be<u32>>(r);
    alignas(8) be<u64> id[2];
    core::read_16(reinterpret_cast<u8*>(id), r);
    ps3std::string name;
    read_string(&name, r);
    const u32 kind = core::read_be<be<u32>>(r);

    auto* node = static_cast<TypeNode*>(mem::alloc(sizeof(TypeNode)));
    {
        ps3std::vector<CountedPtr<ComponentType>> none;
        none.construct();
        type_node_construct(node, id, &name, kind, &none);
        render::dinkum::tidy(&none);
    }

    const u32 count = core::read_be<be<u32>>(r);
    node->types.reserve(count);
    for (s32 i = 0; i < s32(count); ++i) {
        auto* t = ptr<ComponentType>(src->vt->make_type(src, r));
        if (!t) continue;
        type_tables_read(t, r, src);
        CountedPtr<ComponentType> p;
        p.px = t;
        p.pn = nullptr;
        p.pn = render::shared_count_new(t, &render::g_shared_count_type_vt);
        push_type(&node->types, p);
    }

    ps3std::vector<CountedPtr<TypeNode>> children;
    type_nodes_read(&children, r, src);
    render::dinkum::assign(&node->children, &children, xlen);
    render::dinkum::tidy(&children);
    return node;
}

// @gow1 0026fcf0 @gow2 0018dee8  a count, then that many nodes (each held by a shared_ptr)
ps3std::vector<CountedPtr<TypeNode>>* type_nodes_read(ps3std::vector<CountedPtr<TypeNode>>* out,
                                                      core::Reader* r, TypeSource* src) {
    out->construct();
    const u32 count = core::read_be<be<u32>>(r);
    out->reserve(count);
    for (s32 i = 0; i < s32(count); ++i) {
        TypeNode* n = type_node_read(r, src);
        CountedPtr<TypeNode> p;
        p.px = n;
        p.pn = render::shared_count_new(n, &render::g_shared_count_ptr_vt5);
        push_node(out, p);
    }
    return out;
}

// ---------------------------------------------------------------------------------------------- tables

// @gow1 0026b220 @gow2 001f7358  the groups (entries without a message are dropped), then the properties
void type_tables_read(ComponentType* t, core::Reader* r, TypeSource* src) {
    ps3std::vector<PropEntry>* groups = type_groups(t);
    const u32 ngroups = core::read_be<be<u32>>(r);
    groups->reserve(ngroups);
    for (s32 i = 0; i < s32(ngroups); ++i) {
        alignas(8) u8 raw[sizeof(PropEntry)];
        PropEntry* e = prop_entry_read(reinterpret_cast<PropEntry*>(raw), r, src);
        if (e->tag.px) push_prop(groups, *e);
        prop_entry_destruct(e);
    }
    ps3std::vector<PropEntry>* props = type_props(t);
    const u32 nprops = core::read_be<be<u32>>(r);
    props->reserve(nprops);
    for (s32 i = 0; i < s32(nprops); ++i) {
        alignas(8) u8 raw[sizeof(PropEntry)];
        PropEntry* e = prop_entry_read(reinterpret_cast<PropEntry*>(raw), r, src);
        push_prop(props, *e);
        prop_entry_destruct(e);
    }
}

// @gow1 0026ce64 @gow2 001f8f9c  id, the target key, delay, flag, the two conditions, then the message the source makes
// (held by a shared_ptr); built at out (the 0x26c370 constructor inlined)
PropEntry* prop_entry_read(PropEntry* out, core::Reader* r, TypeSource* src) {
    const u32 id = core::read_be<be<u32>>(r);
    alignas(8) be<u64> key[2];
    core::read_16(reinterpret_cast<u8*>(key), r);
    const f32 delay = core::read_be<be<f32>>(r);
    const s32 flag = core::read_be<be<s32>>(r);
    ps3std::string condition;
    read_string(&condition, r);
    ps3std::string condition_b;
    read_string(&condition_b, r);

    auto* tag = ptr<BinderTag>(src->vt->make_tag(src, r));
    render::SharedPtr<BinderTag> msg;
    msg.px = tag;
    msg.pn = render::shared_count_new(tag, &render::g_shared_count_tag_vt);
    prop_entry_construct(out, id, key, &msg, delay, flag, &condition, &condition_b);
    if (SharedCount* c = msg.pn.get()) render::shared_release(c);
    return out;
}

// @gow1 0026acf0 @gow2 001f6e28
s32 type_read_chunk(ComponentType* t, void* args, void* body) {
    core::Reader* r = static_cast<bep<core::Reader>*>(args)->get();   // the chunk args' reader (+0)
    const u32 id = core::read_be<be<u32>>(r);
    const u16 size = core::read_be<be<u16>>(r);
    if (!t || u32(id) != u32(t->vt->sub_kind(t))) {
        core::reader_read(static_cast<bep<core::Reader>*>(args)->get(), nullptr, size);
        return 0;
    }
    if (!body) body = reinterpret_cast<u8*>(t) + 0x38;
    // slot 0x08 reads the body (the args stand where a server message goes)
    t->vt->on_change(t, static_cast<const TypeChangeMessage*>(args), body);
    return 1;
}

// ---------------------------------------------------------------------------------------------- vectors

// @gow1 003ffc28 @gow2 00400778  vector<PropEntry>::_Insert_n
void prop_vec_insert_n(ps3std::vector<PropEntry>* v, PropEntry* where, u32 n, const PropEntry* val) {
    render::dinkum::insert_n(v, where, n, *val, xlen);
}

// @gow1 00401878 @gow2 003e0928
bep<CountedPtr<TypeNode>>* node_vec_insert(bep<CountedPtr<TypeNode>>* out, ps3std::vector<CountedPtr<TypeNode>>* v,
                                           CountedPtr<TypeNode>* where, const CountedPtr<TypeNode>* val) {
    return vec_insert(out, v, where, val);
}

// @gow1 00402520 @gow2 003e15d0
bep<CountedPtr<ComponentType>>* type_vec_insert(bep<CountedPtr<ComponentType>>* out,
                                                ps3std::vector<CountedPtr<ComponentType>>* v,
                                                CountedPtr<ComponentType>* where,
                                                const CountedPtr<ComponentType>* val) {
    return vec_insert(out, v, where, val);
}

}  // namespace gowc::component
