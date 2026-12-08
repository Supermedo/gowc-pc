// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: pooled servers' destructors (moved from
// src/gow1/engine/pooled_server.cpp). Each is its own PS3 function in both games.
#include "gow1/engine/camera.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/mem/heap.h"


namespace gowc::engine {

namespace {
// class 15's server as these functions see it (GOW1 C0fServer, src/gow1/engine/pooled_server.cpp)
struct C0fServerD : PooledServer {
    be<u32> _4c;
    be<u32> _50, _54, _58, _5c, _60, _64;   // 0x50 (+0x50: the models' table by their slot)
    bep<mem::Pool> items;                   // 0x68
};
GOWC_SIZE(C0fServerD, 0x6c);
}  // namespace

// @gow1 003a6918 @gow2 00435ec8  the pooled server destructor: the node ring back to pool_12
void c1c_server_dtor(ObjClass* c) { pooled_server_release_nodes(static_cast<PooledServer*>(c)); }
// @gow1 003a6a48 @gow2 00435d64
void c1c_server_destroy_self(ObjClass* c) {
    pooled_server_release_nodes(static_cast<PooledServer*>(c));
    mem::free_checked(c);
}

// @gow1 0038d670 @gow2 00426684  (vtables 0x4d5f10, 0x4d56c0, 0x4d4380, 0x4d1770 on the way)
void c27_server_dtor(ObjClass* c) { pooled_server_release_nodes(static_cast<PooledServer*>(c)); }
// @gow1 0038e478 @gow2 004274d4
void c27_server_destroy(ObjClass* c) {
    pooled_server_release_nodes(static_cast<PooledServer*>(c));
    mem::free_checked(c);
}

// @gow1 0019ab38 @gow1 00199820 @gow2 00290320 @gow2 002903cc  the pooled server destructor: the node ring back to pool_12
void c13_server_dtor(ObjClass* c) { pooled_server_release_nodes(static_cast<PooledServer*>(c)); }

// @gow1 001998cc @gow2 002915ec
void c13_server_destroy_self(ObjClass* c) {
    pooled_server_release_nodes(static_cast<PooledServer*>(c));
    mem::free_checked(c);
}

// @gow1 0016fdd8 @gow2 00265b0c @gow2 00265bac @gow1 0016ff30
void camera_server_destruct(CameraServer* s) {
    // (vtable 0x4d5210, then 0x4d4380) free the node list
    void* head = &s->nodes_next;
    for (void* n = s->nodes_next; n != head;) {
        void* next = *static_cast<bep<void>*>(n);
        mem::pool_free(mem::g_heaps.pool_12, n);
        n = next;
    }
    s->nodes_prev = head;
    s->nodes_next = head;
    s->vt = &g_obj_class_root_vt;
}

// @gow1 0016fe78 @gow2 00265c4c
void camera_server_destroy(CameraServer* s) {
    camera_server_destruct(s);
    mem::free_checked(s);
}

// @gow1 00191adc @gow2 00287d54 @gow1 001922ec @gow2 00288298  class 15's server destructor: its +0x50 buffer, the item pool, then the class 33 / pooled
// server parts (vtables 0x4d5b90, 0x4d56c0, 0x4d4380, 0x4d1770 on the way)
void c0f_server_dtor(ObjClass* c) {
    auto* s = static_cast<C0fServerD*>(static_cast<PooledServer*>(c));
    if (s->_50 != 0u) mem::free(ptr<void>(u32(s->_50)));
    mem::pool_destroy(s->items.get());
    pooled_server_release_nodes(s);
}

// @gow1 00195438 @gow2 002891d0  ... and the object freed
void c0f_server_destroy_self(ObjClass* c) {
    c0f_server_dtor(c);
    mem::free_checked(c);
}

// @gow1 0038cbd4 @gow2 004252bc  a model leaves: its entry (+0x11a, if any) in the server's table cleared, the table to rebuild
bool c0f_model_can_deactivate(ObjClass* c, ObjHdr* o) {
    auto* s = static_cast<C0fServerD*>(c);
    const s16 slot = *reinterpret_cast<const be<s16>*>(reinterpret_cast<const u8*>(o) + 0x11a);
    if (slot >= 0) ptr<be<u32>>(u32(s->_50))[slot] = 0;
    s->_64 = 0;
    return true;
}

// @gow1 0038c8dc @gow2 00424fa0  a model comes in: it goes in its entry (+0x11a, if any) of the server's table
bool c0f_model_can_activate(ObjClass* c, ObjHdr* o) {
    auto* s = static_cast<C0fServerD*>(c);
    const s16 slot = *reinterpret_cast<const be<s16>*>(reinterpret_cast<const u8*>(o) + 0x11a);
    if (slot >= 0) ptr<be<u32>>(u32(s->_50))[slot] = addr_of(o);
    s->_64 = 0;
    return true;
}

// @gow1 0038a858 @gow2 00422ef4
void lights_server_dtor(ObjClass* c) { pooled_server_release(static_cast<PooledServer*>(c)); }

// @gow1 0038a908 @gow2 00422e2c
void lights_server_destroy(ObjClass* c) {
    pooled_server_release(static_cast<PooledServer*>(c));
    mem::free_checked(c);
}

}  // namespace gowc::engine
