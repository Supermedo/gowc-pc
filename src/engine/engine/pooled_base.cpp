// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the pooled manager's constructor and release
// (pooled_server.h) and class 4's server (GOW2 class 7: textures from memory and object definitions), split from
// src/gow1/engine/pooled_server.cpp. GOW2's pooled servers also set id bit 31; its world is class 0x16 and the
// world level's cleanup ring sits at +0xa4.
#include "gowc/game.h"
#include "gow1/engine/pooled_server.h"

#include "gow1/assets/asset_manager.h"
#include "gow1/assets/embedded_asset.h"
#include "gow1/game/std_string.h"
#include "gow1/render/gfx.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/record_types.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

extern "C" {
}

namespace gowc::engine {

void pooled_server_init(PooledServer* s, const ObjDef* def, const ObjClassVt* vt, u32 elem, u32 align, u16 grow) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    s->hdr.id = (u32(d[0]) & 0x0fffffff) | kObjLive;
    s->hdr.state = kObjStateNew;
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
    s->hdr.id = (u32(s->hdr.id) & 0xf000ffff) | (obj_class(d[0]) << 16);   // type = own class index
    s->hdr.slot = 0xffff;
    s->_30 = 1;
    s->vt = vt;
    s->_34 = 0;
    if (elem) s->pool = mem::pool_create(mem::heap_current(), elem, 0, grow, align);
}

void pooled_server_release(PooledServer* s) {
    mem::pool_destroy(s->pool.get());
    pooled_server_release_nodes(s);
}

void pooled_server_release_nodes(PooledServer* s) {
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

// ==== class 4's server (table 0x4d7b30): 0x78-byte objects

namespace {
PooledServer* ps(ObjClass* c) { return static_cast<PooledServer*>(c); }
// @gow1 001e790c @gow2 002e08f8 @gow1 001e79bc @gow2 002e0a70
void c4_server_dtor(ObjClass* c) { pooled_server_release(ps(c)); }
// @gow1 001e7a6c @gow2 002e09a8
void c4_server_destroy(ObjClass* c) {
    pooled_server_release(ps(c));
    mem::free_checked(c);
}
// class 4's objects (0x78 bytes): up to three objects of the frame named by the definition (a name
// starting '~' is optional and kept apart), and a 64-bit value twice
struct C4Def {
    be<u32> id;              // 0x00
    char a[0x18];            // 0x04
    char b[0x18];            // 0x1c
    char c[0x18];            // 0x34
    be<u32> _4c, _50;        // 0x4c (little-endian in the file)
    be<u32> value;           // 0x54
};
struct C4Object {
    be<u32> id;              // 0x00 the definition's, as class 4 (0x40000000)
    be<u16> _04;             // 0x04 0x20
    u8 _06[2];
    be<u32> _08, _0c;        // 0x08
    be<u32> a;               // 0x10 the frame's object named a (left as it was when a is empty)
    be<u32> b;               // 0x14 ... b (0: none)
    be<u32> c;               // 0x18 ... c (0: none, or c starts '~')
    u8 _1c[4];
    be<u64> value;           // 0x20
    be<u64> value_copy;      // 0x28
    u8 _30[0x28];
    be<u32> _58, _5c;        // 0x58 the definition's 0x4c, 0x50
    be<u32> _60;             // 0x60 0
    be<u32> a_50;            // 0x64 a's word at 0x50
    be<u32> b_50;            // 0x68 b's
    be<s32> _6c;             // 0x6c -1
    be<u32> tilde;           // 0x70 the frame's object named c when c starts '~' and it is there
    u8 _74[4];
};
GOWC_SIZE(C4Object, 0x78);

// @gow1 001a0330 @gow2 00297480 @gow1 001a0500 @gow2 00297c3c
void c4_object_construct(C4Object* o, const C4Def* d) {
    o->_04 = 0x20;
    o->id = (u32(d->id) & 0x0fffffff) | 0x40000000;
    o->_08 = 0;
    o->_0c = 0;
    o->value = u64(u32(d->value));
    o->value_copy = 0;
    o->_60 = 0;
    o->_6c = -1;
    o->tilde = 0;
    if (d->a[0]) {
        o->a = frame_get(current_frame(), d->a);
        o->a_50 = *ptr<be<u32>>(u32(o->a) + 0x50);
    }
    if (!d->b[0]) {
        o->b = 0;
    } else {
        o->b = frame_get(current_frame(), d->b);
        o->b_50 = *ptr<be<u32>>(u32(o->b) + 0x50);
    }
    o->c = 0;
    if (d->c[0] == '~') {
        if (frame_has(current_frame(), d->c)) o->tilde = frame_get(current_frame(), d->c);
    } else if (d->c[0]) {
        o->c = frame_get(current_frame(), d->c);
    }
    o->_58 = u32(d->_4c);
    o->_5c = u32(d->_50);
    o->value_copy = u64(o->value);
}

// @gow1 001a023c @gow2 0029781c
void c4_object_destruct(C4Object*) {}

// @gow1 001e774c @gow2 002e0334  only definitions of class 0, named after the record (+8)
void* c4_server_slot_50(ObjClass* c, ObjHdr* rec, const ObjDef* def) {
    if (obj_type(*reinterpret_cast<const be<u32>*>(def)) != 0) return nullptr;
    void* o = mem::pool_alloc(ps(c)->pool.get());
    c4_object_construct(static_cast<C4Object*>(o), reinterpret_cast<const C4Def*>(def));
    return o;
}
// @gow1 0021f838 @gow2 00181230  a texture made from a file in memory (the texture factory, without a name)
assets::AssetObject* texture_from_memory(u8* data, u32 size) {
    game::StdString name;
    game::construct(&name, "");
    assets::AssetFactoryParams p;
    p._0c = 0;
    p.loader = assets::g_package_loader;
    p.name = &name;
    p.data = data;
    p.size = size;
    game::destruct(&name);   // (before the factory runs, as on the PS3: it is empty)
    bep<assets::AssetObject> result = nullptr;
    render::texture_factory(&p, &result);
    return result;
}

// @gow1 0021f66c @gow2 00181064
void asset_release(assets::AssetObject* o) {
    if (o) o->vt->destroy(o);
}

// @gow1 001e7478 @gow2 002e01cc  (a level cleanup)
void texture_cleanup(assets::AssetObject* o) { asset_release(o); }

// a level's cleanup: {fn, arg}, on a ring at the level's +0x7c (12-byte nodes {next, prev, cleanup})
struct LevelCleanup {
    bfn<void(assets::AssetObject*)> fn;
    bep<assets::AssetObject> arg;
};
struct CleanupNode {
    bep<SelfRing> next, prev;
    bep<LevelCleanup> cleanup;
};

// @gow1 001e749c @gow2 002e03b0  slot 0x28: kind 7 a texture, named by the record in the current frame and freed with
// the level; else a definition (its three words at 0x4c little-endian) made, constructed and activated
ObjHdr* c4_server_load(ObjClass* c, ObjHdr* record, const void* data) {
    auto* rec = reinterpret_cast<RecordHeader*>(record);
    auto* words = static_cast<be<u32>*>(const_cast<void*>(data));
    if (((u32(words[0]) >> 16) & 0xfff) != 7) {
        for (int i = 0x13; i <= 0x15; ++i) words[i] = bswap(u32(words[i]));
        auto* def = reinterpret_cast<const ObjDef*>(data);
        auto* o = static_cast<ObjHdr*>(reinterpret_cast<void* (*)(ObjClass*, ObjHdr*, const ObjDef*)>(c->vt->slot_50)(
            c, record, def));
        c->vt->construct(c, o, def);
        c->vt->activate(c, o);
        return o;
    }
    mem::heap_push(mem::g_heaps.bp);
    assets::AssetObject* tex = texture_from_memory(reinterpret_cast<u8*>(words + 1), rec->size);
    mem::heap_pop();
    void* frame = current_frame();
    if (frame_has(frame, rec->name))
        frame_set(current_frame(), rec->name, addr_of(tex));
    else
        frame_register(current_frame(), rec->name, addr_of(tex));
    ObjClass* wc = world_class();
    auto* level = ptr<u8>(wc->vt->slot_48(wc));
    auto* cleanup = static_cast<LevelCleanup*>(mem::alloc(sizeof(LevelCleanup)));
    cleanup->arg = tex;
    cleanup->fn = texture_cleanup;
    auto* n = static_cast<CleanupNode*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    auto* head = reinterpret_cast<SelfRing*>(level + GOWC_PICK(0x7c, 0xa4));   // the world level's cleanup ring
    n->cleanup = cleanup;
    n->prev = nullptr;
    SelfRing* tail = head->prev;
    n->next = head;
    head->prev = reinterpret_cast<SelfRing*>(n);
    n->prev = tail;
    tail->next = reinterpret_cast<SelfRing*>(n);
    if (u16(rec->flags) & kRecordOwnBuffer) rec->flags = u16(u16(rec->flags) | kRecordHeld);
    return nullptr;
}

// @gow1 001e724c @gow2-open 002a7018 @gow2 002e017c
void c4_server_free(ObjClass* c, ObjHdr* o) {
    c4_object_destruct(reinterpret_cast<C4Object*>(o));
    mem::pool_free(ps(c)->pool.get(), o);
}
}  // namespace

const ObjClassVt g_c4_server_vt = {   // @gow1 004d7b30 @gow2 00518138
    c4_server_dtor, c4_server_destroy, pooled_register, obj_class_update_all, obj_class_shutdown,
    obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(c4_server_load), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, obj_class_slot_38,
    obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, obj_class_alloc,
    reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(c4_server_slot_50), c4_server_free, pooled_construct,
    obj_class_can_free, obj_class_can_deactivate, obj_class_can_activate, obj_class_find_existing,
};

// @gow1 003a6db8 @gow2 00436044  (class 4's default level alloc)  @gow1 001e77c8 @gow2 002e0660 @gow1 001e7334 @gow2 002e07ac (the constructor)
ObjHdr* c4_server_make(ObjClass*, const ObjDef* def) {
    auto* s = static_cast<PooledServer*>(mem::alloc(sizeof(PooledServer)));
    pooled_server_init(s, def, &g_c4_server_vt, 0x78);
    return &s->hdr;
}

// a default level's free when its objects are servers: the server destroys itself (one copy per class)
// @gow1 0034ff00 @gow2 0039cf50  @gow1 001d1744 @gow2 002bdbc0 @gow1 0038d4a4 @gow2 00426500 @gow1 0038c914 @gow2 00424fd8 @gow1 001de340 @gow2 002d70c4  @gow1 001d6b80 @gow2 002cfd3c  @gow1 0038b9b0 @gow2 00423cfc  @gow1 001b2954  @gow1 001975c4 @gow2 0028df34  @gow1 0017b734 @gow2 00270ba4  @gow1 003a6d60 @gow2 00435fec
// (identical copies: @gow1 00383040 @gow2 0041ada8  @gow1 0037f56c @gow2 00410c48  @gow1 003899c0 @gow2 00422160  @gow1 0038a558 @gow2 00422b18  @gow1 001e1f9c  @gow1 0013d150 @gow2 0022f5e0 @gow2 002a6648  @gow1 003809a4 @gow2 0041208c  @gow1 003855dc @gow2 0041db88)
void level_server_free(ObjClass*, ObjHdr* o) {
    if (o) {
        ObjClass* c = reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(o) - 4);
        c->vt->destroy_self(c);
    }
}

}  // namespace gowc::engine
