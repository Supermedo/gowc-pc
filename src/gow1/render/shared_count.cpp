// SuperMedo God of War Collection PC - GOW1: boost::sp_counted_base and sp_counted_impl_p (see shared_count.h).
#include "gow1/render/shared_count.h"

#include "gow1/mem/heap.h"
#include "sdk/cxxrt.h"

namespace gowc::render {

namespace {

// any object with a virtual destructor: slot 1 is the deleting destructor
struct PolyVt {
    void (*dtor)(void* self);
    void (*destroy)(void* self);
};
struct Poly {
    bep<const PolyVt> vt;
};

}  // namespace

// ---- sp_counted_base (vtable 0x4d7de0)
// @gow1 003b60c0 @gow2 003c01b8  release() out of line
void shared_release_out(SharedCount* pn) { shared_release(pn); }
// @gow1 00408440 @gow2 003e3650  ~shared_count out of line
void shared_count_destruct(bep<SharedCount>* pn) {
    if (SharedCount* c = pn->get()) shared_release(c);
}
// @gow1 003ae218 @gow2 003b8fe0
static void base_dtor(SharedCount* c) { c->vt = &g_shared_count_base_vt; }
// @gow1 003ae1e8 @gow2 003b8fb0
static void base_destroy_self(SharedCount* c) {
    c->vt = &g_shared_count_base_vt;
    mem::free_checked(c);
}
static void base_dispose(SharedCount*) { sdk::pure_virtual_called(); }
// destroy(): delete this
// @gow1 003ae190 @gow2 003b8ea8 @gow1 00011d08  @gow1 0021f620 @gow2 00181018
static void base_destroy(SharedCount* c) {
    if (c) c->vt->destroy_self(c);
}
static void* base_get_deleter(SharedCount*) { sdk::pure_virtual_called(); }
const SharedCountVt g_shared_count_base_vt = {   // @gow1 004d7de0 @gow2 00512e48
    base_dtor, base_destroy_self, base_dispose, base_destroy, base_get_deleter};

// ---- sp_counted_impl_p<T> (vtable 0x4d9910)
// @gow1 00419a08 @gow2 003f6090
static void ptr_dtor(SharedCount* c) { c->vt = &g_shared_count_base_vt; }
// @gow1 004199d8 @gow2 003f6060
static void ptr_destroy_self(SharedCount* c) {
    c->vt = &g_shared_count_base_vt;
    mem::free_checked(c);
}
// delete px
// @gow1 00419988 @gow2 003f6010
static void ptr_dispose(SharedCount* c) {
    auto* o = static_cast<Poly*>(static_cast<SharedCountPtr*>(c)->px.get());
    if (o) o->vt->destroy(o);
}
// @gow1 004198e8 @gow2 003f5f70
static void* ptr_get_deleter(SharedCount*) { return nullptr; }
const SharedCountVt g_shared_count_ptr_vt = {   // @gow1 004d9910 @gow2 00514628
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};

// another instantiation of sp_counted_impl_p<T> (vtable 0x4d9958), the same code:
// @gow1 0041b0d8 @gow2 0046a010 dtor, @gow1 0041b0e4 @gow2 0046a01c destroy_self, @gow1 0041b114 @gow2 0046a04c dispose, @gow1 0041b0d0 @gow2 0046a008 get_deleter
const SharedCountVt g_shared_count_ptr_vt2 = {   // @gow1 004d9958 @gow2 00518618
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};

// and the font shader's (vtable 0x4d81f8):
// @gow1 003c6620 @gow2 003cfc90 dtor, @gow1 003c662c @gow2 003cfc9c destroy_self, @gow1 003c665c @gow2 003cfccc dispose, @gow1 003c6618 @gow2 003cfc88 get_deleter
const SharedCountVt g_shared_count_ptr_vt3 = {   // @gow1 004d81f8 @gow2 005130a0
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};

// and the effect values' (vtable 0x4d7fa0):
// @gow1 003b61e8 @gow2 003c0500 dtor, @gow1 003b61b8 @gow2 003c02b0 destroy_self, @gow1 003b61f4 @gow2 003c050c dispose, @gow1 003b61b0 @gow2 003c02a8 get_deleter
const SharedCountVt g_shared_count_ptr_vt4 = {   // @gow1 004d7fa0 @gow2 00512fb0
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};

// and a model file's material block's (vtable 0x4d81c8):
// @gow1 003c4a2c @gow2 003da148 @gow2 003da40c @gow2 003ce098 dtor, @gow1 003c4a38 @gow2 003da154 @gow2 003da3dc @gow2 003ce0a4 destroy_self, @gow1 003c4a68 @gow2 003da184 @gow2 003da418 @gow2 003ce0d4 dispose, @gow1 003c4a24 @gow2 003da140 @gow2 003da3d4 @gow2 003ce078 @gow2 003ce090 get_deleter
const SharedCountVt g_shared_count_ptr_vt5 = {   // @gow1 004d81c8 @gow2 00513070
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};

// and the materials' (vtable 0x4d8310):
// @gow1 003d07c8 dtor, @gow1 003d07d4 destroy_self, @gow1 003d0804 dispose, @gow1 003d07c0 get_deleter
const SharedCountVt g_shared_count_ptr_vt6 = {   // @gow1 004d8310 @gow2 00513138
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};
// and the draw context's held objects (vtable 0x4d7dc0):
// @gow1 003ae224 @gow2 003b8fec dtor, @gow1 003ae724 @gow2 003b94ec destroy_self, @gow1 003ae754 @gow2 003b951c dispose, @gow1 003ae1e0 @gow2 003b8ef8 get_deleter
const SharedCountVt g_shared_count_ptr_vt7 = {   // @gow1 004d7dc0 @gow2 00512e28
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};

// and the basic shaders' (vtable 0x4d82a0):
// @gow1 003c82b8 dtor, @gow1 003c8288 destroy_self, @gow1 003c82c4 dispose, @gow1 003c8280 get_deleter
const SharedCountVt g_shared_count_ptr_vt8 = {   // @gow1 004d82a0 @gow2 00513268
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};

// and the effects' render-target textures (vtable 0x4d82f0, fragment_sampler's ViewportRatio targets):
// @gow1 003c9994 @gow2 003d3328 dtor, @gow1 003c9ae8 @gow2 003d3478 destroy_self, @gow1 003c9b18 @gow2 003d34a8 dispose, @gow1 003c998c @gow2 003d3320 get_deleter
const SharedCountVt g_shared_count_ptr_vt9 = {   // @gow1 004d82f0
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};

// and the effect evaluators' child pointers (float 0x4d94b0, bool 0x4d9490, vector 0x4d8380, color 0x4d8360;
// bound by the fx/ property loaders):
// @gow1 004086e0 @gow2 003e39a0 @gow2 003e39dc @gow2 003e3a18 dtor, @gow1 004086b0 @gow2 003e3970 @gow2 003e39ac @gow2 003e39e8 destroy_self, @gow1 00408660 dispose, @gow1 00408548 get_deleter
const SharedCountVt g_shared_count_eval_float_vt = {   // @gow1 004d94b0 @gow2 00514190
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};
// @gow1 004085d4 @gow2 003e37f4 dtor, @gow1 004086ec @gow2 003e3a24 destroy_self, @gow1 00408610 @gow2 003e3830 @gow2 003e3880 @gow2 003e38d0 @gow2 003e3920 @gow1 00435558 dispose, @gow1 00408540 get_deleter
const SharedCountVt g_shared_count_eval_bool_vt = {   // @gow1 004d9490 @gow2 00514170
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};
// @gow1 003d08b4 dtor, @gow1 003d0998 destroy_self, @gow1 003d093c dispose, @gow1 003d0854 get_deleter
const SharedCountVt g_shared_count_eval_vector_vt = {   // @gow1 004d8380 @gow2 00514128
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};
// @gow1 003d098c dtor, @gow1 003d09c8 destroy_self, @gow1 003d085c dispose, @gow1 003d08ac get_deleter
const SharedCountVt g_shared_count_eval_color_vt = {   // @gow1 004d8360 @gow2 005141b0
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};

// the component-type reader's (component/type_reader.cpp): binder tags (0x4d85e8) and component types
// (0x4d8618)
// @gow1 00401378 dtor, @gow1 00401384 destroy_self, @gow1 00401320 dispose, @gow1 00401370 get_deleter
const SharedCountVt g_shared_count_tag_vt = {   // @gow1 004d85e8 @gow2 00514790
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};
// @gow1 0040143c @gow2 003e04e8 dtor, @gow1 0040140c @gow2 003e04b8 destroy_self, @gow1 004013bc @gow2 003e0468 dispose, @gow1 004013b4 @gow2 003e0460 get_deleter
const SharedCountVt g_shared_count_type_vt = {   // @gow1 004d8618 @gow2 00513380
    ptr_dtor, ptr_destroy_self, ptr_dispose, base_destroy, ptr_get_deleter};

// @gow1 0010aa8c @gow2 001f1c74  boost::throw_exception: the game is built without exceptions and its handler does nothing
// (a failed weak_ptr::lock calls it with a bad_weak_ptr and carries on)
void boost_throw_exception(const void*) {}

SharedCountPtr* shared_count_new(void* px, const SharedCountVt* vt) {
    auto* c = static_cast<SharedCountPtr*>(mem::alloc(sizeof(SharedCountPtr)));
    c->vt = &g_shared_count_base_vt;
    c->vt = vt;
    c->px = px;
    c->weak_count = 1;
    c->use_count = 1;
    return c;
}

}  // namespace gowc::render
