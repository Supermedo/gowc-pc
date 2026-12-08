// SuperMedo God of War Collection PC - decompiled GOW1: the texture server (table 0x4d54f0 over the pooled
// manager 0x4d4380), the object manager class 12's default level allocates (0x389cd4). Its objects are
// 0x58-byte textures from a pool of its own; slot 0x28 loads one from level data (0x1843b4).
#include "gowc/game.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gs_texture.h"

extern "C" {
extern gowc::be<gowc::u32> g_006d03e4;          // the level stack's top index (counts down from 16)
extern gowc::be<gowc::u32> g_006d03e8;          // set: the next object made starts a level
extern gowc::bep<void> g_006d03f0[16];          // the level stack
extern gowc::bep<gowc::engine::ObjClass> g_006d003c;   // the world
extern gowc::bep<gowc::mem::Pool> g_006cffc0;   // the link pool in use
}

namespace gowc::engine {

// the pooled manager's slots (0x4d4380)
// @gow1 0037f770 @gow2 00410c9c
void pooled_register(ObjClass*) {}
// @gow1 0037f5c0 @gow2 0041ba48 @gow2 00410ca0 @gow2 0042e150 @gow2 0041dd94  a new object gets the manager's slot
bool pooled_construct(ObjClass* c, ObjHdr* o, const ObjDef*) {
    o->slot = u16(s32(c->_20));
    return true;
}

}  // namespace gowc::engine

namespace gowc::render {

using engine::ObjClass;
using engine::ObjDef;
using engine::ObjHdr;

// a level's object list (as class_loader.cpp): a ring whose head names the pool its links come from
struct LevelLink {
    bep<LevelLink> next;   // 0x00
    bep<LevelLink> prev;   // 0x04
    bep<void> object;      // 0x08 (the head: its pool)
};

struct TextureServer : ObjClass {
    be<u32> _30;               // 0x30 1
    be<u32> _34;               // 0x34 0
    u8 _38[4];
    bep<void> nodes_next;      // 0x3c list of 12-byte nodes (sentinel = &nodes_next)
    bep<void> nodes_prev;      // 0x40
    u8 _44[4];
    bep<mem::Pool> pool;       // 0x48 textures (0x58 bytes each)
    be<u32> _4c;               // 0x4c 0xc; from here a level (it goes on the level stack while loading)
    bep<LevelLink> objects;    // 0x50 the level's object list
    bep<GsTexture> last_loaded;   // 0x54 (0x1843b4)
};
GOWC_SIZE(TextureServer, 0x58);

namespace {
TextureServer* server(ObjClass* c) { return static_cast<TextureServer*>(c); }

// @gow1 0038a010 @gow2 004227c8  (back through 0x4d4380 to the root table)
void texture_server_dtor(ObjClass* c) {
    TextureServer* s = server(c);
    mem::pool_destroy(s->pool.get());
    void* head = &s->nodes_next;
    for (void* n = s->nodes_next; n != head;) {
        void* next = *static_cast<bep<void>*>(n);
        mem::pool_free(mem::g_heaps.pool_12, n);
        n = next;
    }
    s->nodes_prev = head;
    s->nodes_next = head;
    s->vt = &engine::g_obj_class_root_vt;
}
// @gow1 00389f48 @gow2 00422700
void texture_server_destroy(ObjClass* c) {
    texture_server_dtor(c);
    mem::free_checked(c);
}
// @gow1 003899bc @gow2 0042215c
void texture_server_slot_2c(ObjClass*) {}
// @gow1 00389c20 @gow2 004223dc
ObjHdr* texture_server_alloc(ObjClass* c, const ObjDef* def) {
    void* t = mem::pool_alloc(server(c)->pool.get());
    gs_texture_construct(static_cast<GsTexture*>(t), reinterpret_cast<const GsTextureDef*>(def));   // (+ name 0x483af0, unread)
    return static_cast<ObjHdr*>(t);
}
// @gow1 00389a68 @gow2 00422374  a texture named after the record (+8)
void* texture_server_slot_50(ObjClass* c, ObjHdr* rec, const void* def) {
    void* t = mem::pool_alloc(server(c)->pool.get());
    gs_texture_construct(static_cast<GsTexture*>(t), static_cast<const GsTextureDef*>(def));   // (+ name rec + 8, unread)
    return t;
}
// @gow1 00389a18 @gow2 00422324
void texture_server_free(ObjClass* c, ObjHdr* o) {
    gs_texture_dtor(reinterpret_cast<GsTexture*>(o));
    mem::pool_free(server(c)->pool.get(), o);
}

// a texture record: the def comes little-endian; make, construct and activate the texture. When it starts
// a level, the server itself (+0x4c) is that level: its old object list goes
// @gow1 001843b4 @gow2 00279b54
ObjHdr* texture_server_load(ObjClass* c, ObjHdr* rec, void* data) {
    auto* d = static_cast<be<u32>*>(data);
    for (int i = 1; i <= 5; ++i) d[i] = __builtin_bswap32(u32(d[i]));
    auto* flags = reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(rec) + 2);
    if (u16(*flags) & 0x2000) *flags = u16(u16(*flags) | 0x1000);
    using Make = ObjHdr* (*)(ObjClass*, ObjHdr*, void*);
    ObjHdr* t = reinterpret_cast<Make>(c->vt->slot_50)(c, rec, data);
    c->vt->construct(c, t, nullptr);
    c->vt->activate(c, t);
    if (u32(g_006d03e8)) {
        TextureServer* s = server(c);
        LevelLink* head = s->objects.get();
        s->last_loaded = reinterpret_cast<GsTexture*>(t);
        if (head) {
            engine::set_link_pool(static_cast<mem::Pool*>(head->object.get()));
            for (LevelLink* l = head->next; l != head;) {
                LevelLink* next = l->next;
                engine::link_free(l);
                l = next;
            }
            head->prev = head;
            head->next = head;
            mem::pool_free(engine::link_pool(), head);
            s->objects = nullptr;
        }
        g_006d03e8 = 0;
        g_006d03e4 = u32(g_006d03e4) - 1;
        g_006d03f0[u32(g_006d03e4)] = &s->_4c;
    }
    return t;
}
}  // namespace

const engine::ObjClassVt g_texture_server_vt = {   // @gow1 004d54f0 @gow2 00516268
    texture_server_dtor, texture_server_destroy, engine::pooled_register, engine::obj_class_update_all,
    engine::obj_class_shutdown, engine::obj_class_create, engine::obj_class_activate, engine::obj_class_update,
    engine::obj_class_deactivate, engine::obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(texture_server_load), texture_server_slot_2c,
    engine::obj_class_pause_all, engine::obj_class_resume_all, engine::obj_class_slot_38,
    engine::obj_class_slot_3c, engine::obj_class_slot_40, engine::obj_class_slot_44, engine::obj_class_slot_48,
    texture_server_alloc, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(texture_server_slot_50),
    texture_server_free, engine::pooled_construct, engine::obj_class_can_free, engine::obj_class_can_deactivate,
    engine::obj_class_can_activate, engine::obj_class_find_existing,
};

// @gow1 00389cd4 @gow2 004221b8  (the class 12 default level's alloc: tables 0x4d1770, 0x4d16f8, 0x4d4380, then 0x4d54f0)
ObjHdr* texture_server_make(ObjClass*, const ObjDef* def) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    auto* s = static_cast<TextureServer*>(mem::alloc(sizeof(TextureServer)));
    s->hdr.id = (u32(d[0]) & 0x0fffffff) | engine::kObjLive;
    s->hdr.state = engine::kObjStateNew;
    s->hdr.prev = nullptr;
    s->hdr.next = nullptr;
    s->hdr.guard = 0xdeadbeef;
    s->max_active = u32(d[3]);
    s->_1c = u32(d[2]);
    s->_20 = -1;
    s->active_tail = nullptr;
    s->active = nullptr;
    s->active_count = 0;
    s->hdr.guard = u32(d[4]);
    void* head = &s->nodes_next;
    s->nodes_prev = head;
    s->nodes_next = head;
#if GOWC_GAME == 2
    s->hdr.id = u32(s->hdr.id) | 0x80000000u;   // (GOW2 only)
#endif
    s->hdr.id = (u32(s->hdr.id) & 0xf000ffff) | (engine::obj_class(d[0]) << 16);   // type = own class index
    s->hdr.slot = 0xffff;
    s->_30 = 1;
    s->_34 = 0;
    s->_4c = 0xc;
    s->vt = &g_texture_server_vt;
    s->objects = nullptr;
    s->pool = mem::pool_create(mem::heap_current(), 0x58, 0, 0x20, 8);
    return &s->hdr;
}

}  // namespace gowc::render
