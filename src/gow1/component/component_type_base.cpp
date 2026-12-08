// SuperMedo God of War Collection PC - decompiled GOW1: the component-type base class (vtable 0x4d85b8):
// a 16-byte type id at +0x08, the groups / props PropEntry vectors at +0x18 / +0x28 and the buffer size at
// +0x38.
#include "gow1/component/component_type_base.h"

#include "gow1/mem/heap.h"
#include "gow1/render/dinkum_vector.h"
#include "sdk/ps3std/exception.h"
#include "sdk/cxxrt.h"

namespace gowc::component {

namespace {

// ~vector<PropEntry>
void prop_vec_destruct(ps3std::vector<PropEntry>* v) {
    if (PropEntry* p = v->first.get()) {
        for (PropEntry* e = p; e != v->last.get(); ++e) prop_entry_destruct(e);
        mem::free_checked(v->first.get());
    }
    v->first = nullptr;
    v->end = nullptr;
    v->last = nullptr;
}

[[noreturn]] void pure(ComponentType*) { sdk::pure_virtual_called(); }
[[noreturn]] void pure_change(ComponentType*, const TypeChangeMessage*, void*) { sdk::pure_virtual_called(); }
[[noreturn]] s32 pure_s32(ComponentType*) { sdk::pure_virtual_called(); }
[[noreturn]] void* pure_ptr(ComponentType*) { sdk::pure_virtual_called(); }
[[noreturn]] const char* pure_name(ComponentType*) { sdk::pure_virtual_called(); }

}  // namespace

const ComponentTypeVt g_component_type_base_vt = {   // @gow1 004d85b8 @gow2 00514760
    component_type_base_destruct, component_type_base_destroy, pure_change, pure, pure_s32, pure_s32,
    pure_ptr, pure_name, pure_name,
};

// @gow1 0026b1dc @gow2 001f7314 @gow1 0026b198 @gow2 001f72d0  the type id copied, both vectors empty, no buffer
void component_type_base_construct(ComponentType* self, const be<u64>* id) {
    self->vt = &g_component_type_base_vt;
    auto* raw = reinterpret_cast<u8*>(self);
    auto* dst = reinterpret_cast<be<u64>*>(raw + 0x08);
    dst[0] = id[0];
    dst[1] = id[1];
    *type_buffer_size(self) = 0u;
    type_groups(self)->construct();
    type_props(self)->construct();
}

// the copy constructor (inline in its users): the type id, then copies of the groups and the props
// (vector(const vector&), _Xlen "vector<T> too long" inlined); the buffer size is the derived class's to copy
void component_type_base_copy(ComponentType* self, const ComponentType* from) {
    auto* raw = reinterpret_cast<u8*>(self);
    const auto* src = reinterpret_cast<const u8*>(from);
    auto* dst = reinterpret_cast<be<u64>*>(raw + 0x08);
    const auto* sid = reinterpret_cast<const be<u64>*>(src + 0x08);
    dst[0] = sid[0];
    self->vt = &g_component_type_base_vt;
    dst[1] = sid[1];
    auto xlen = [] { ps3std::throw_length_error("vector<T> too long"); };
    auto* c = const_cast<ComponentType*>(from);
    render::dinkum::copy_construct(type_groups(self), type_groups(c), xlen);
    render::dinkum::copy_construct(type_props(self), type_props(c), xlen);
}

// @gow1 0026afa8 @gow2 001f70e0  @gow1 0026b0a0 @gow2 001f71d8  the props, then the groups destroyed
void component_type_base_destruct(ComponentType* self) {
    self->vt = &g_component_type_base_vt;
    prop_vec_destruct(type_props(self));
    prop_vec_destruct(type_groups(self));
}

// @gow1 0026ae9c @gow2 001f6fd4
void component_type_base_destroy(ComponentType* self) {
    component_type_base_destruct(self);
    mem::free_checked(self);
}

// ---- the engine's component class over it (vtable 0x4d8270; the shader component derives from this)

const ComponentTypeVt g_component_engine_base_vt = {   // @gow1 004d8270 @gow2 005184e0
    component_engine_base_destruct, component_engine_base_destroy, pure_change, pure, pure_s32, pure_s32,
    pure_ptr, pure_name, pure_name,
};

// @gow1 003c8250 @gow2 00464de4
void component_engine_base_destruct(ComponentType* self) {
    self->vt = &g_component_engine_base_vt;
    component_type_base_destruct(self);
}

// @gow1 003c820c @gow2 00464da0
void component_engine_base_destroy(ComponentType* self) {
    self->vt = &g_component_engine_base_vt;
    component_type_base_destruct(self);
    mem::free_checked(self);
}

}  // namespace gowc::component
