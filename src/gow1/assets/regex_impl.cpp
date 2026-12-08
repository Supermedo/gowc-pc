// SuperMedo God of War Collection PC - decompiled GOW1: the shared_ptr count blocks basic_regex keeps: the one
// for its traits object (regex_traits_wrapper<c_regex_traits<char>>, vtable 0x4d96a8) and the one for its
// implementation (basic_regex_implementation, vtable 0x4d96c8).
#include "gow1/assets/regex_compiler.h"

#include "gow1/mem/heap.h"

namespace gowc::assets {

using render::SharedCount;
using render::SharedCountPtr;

// sp_counted_impl_p<regex_traits_wrapper>: the traits object has nothing to destroy
// @gow1 0040a4b0 @gow2 003e6a40
void traits_count_dtor(SharedCount* c) { c->vt = &render::g_shared_count_base_vt; }
// @gow1 0040b4d0 @gow2 003e7aa0
void traits_count_destroy_self(SharedCount* c) {
    c->vt = &render::g_shared_count_base_vt;
    mem::free_checked(c);
}
// @gow1 0040a44c @gow2 003e69dc @gow1 004354bc @gow2 0047e0ec
void traits_count_dispose(SharedCount* c) { mem::free_checked(static_cast<SharedCountPtr*>(c)->px.get()); }
// @gow1 0040a434 @gow2 003e69cc @gow2 003e69d4 @gow2 003e69c4
void* traits_count_get_deleter(SharedCount*) { return nullptr; }
static void count_destroy(SharedCount* c) {   // sp_counted_base::destroy (0x3ae190)
    if (c) c->vt->destroy_self(c);
}
// @gow1 004d96a8 @gow2 005143a8
const render::SharedCountVt g_regex_traits_count_vt = {
    traits_count_dtor, traits_count_destroy_self, traits_count_dispose, count_destroy, traits_count_get_deleter,
};

// sp_counted_impl_p<basic_regex_implementation>: the states freed, the traits let go, the object freed
// @gow1 0040b4c4 @gow2 003e7a94
void impl_count_dtor(SharedCount* c) { c->vt = &render::g_shared_count_base_vt; }
// @gow1 0040b494 @gow2 003e7a64
void impl_count_destroy_self(SharedCount* c) {
    c->vt = &render::g_shared_count_base_vt;
    mem::free_checked(c);
}
// @gow1 0040b558 @gow2 003e7b28
void impl_count_dispose(SharedCount* c) {
    auto* impl = static_cast<RegexData*>(static_cast<SharedCountPtr*>(c)->px.get());
    if (!impl) return;
    mem::free_checked(impl->data.start.get());
    if (SharedCount* t = impl->traits_count.get()) render::shared_release_out(t);
    mem::free_checked(impl);
}
// @gow1 0040a43c
void* impl_count_get_deleter(SharedCount*) { return nullptr; }
// @gow1 004d96c8 @gow2 005143c8
const render::SharedCountVt g_regex_impl_count_vt = {
    impl_count_dtor, impl_count_destroy_self, impl_count_dispose, count_destroy, impl_count_get_deleter,
};

}  // namespace gowc::assets
