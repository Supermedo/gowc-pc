// SuperMedo God of War Collection PC - decompiled GOW1: the Flash player (see flash_player.h).
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "gow1/engine/flash_player.h"

#include "gow1/core/ps2clock.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/flash_movie.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::u8 g_0069e7e8[0x40];   // +0x18: the flash parts' class 8 array (data_static_init.cpp)
}

namespace gowc::engine {

void c13_part_base(C13Part* o, const ObjDef* def, void* class8);   // 0x1872fc (c13_record.cpp)

FlashPoolSlot g_flash_pools[5] = {   // @gow1 0052b498
    {0x20, 500, nullptr}, {0x40, 100, nullptr}, {0x90, 0xdc, nullptr}, {0x120, 0x14, nullptr}, {0x200, 6, nullptr},
};

// the PS2 clock in 512-cycle units, carried past 32 bits into total_a (the carry is 0x10000; as in
// system_class.cpp)
u32 flash_clock() {
    const u32 t = u32(ps2clock::cycles() >> 9);
    auto& c = ps2clock::g_clock;
    if (u32(c.counters.a) > t) c.total_a = u64(c.total_a) + 0x10000;
    c.counters.a = t;
    return t;
}

// @gow1 0017b9d8
void* flash_alloc(u32 size) {
    for (FlashPoolSlot& s : g_flash_pools) {
        if (u32(s.elem_size) >= size && s.pool->free.get()) return mem::pool_alloc(s.pool.get());
    }
    return nullptr;
}

// @gow1 0017b878  (a pointer outside every pool is left alone)
void flash_free(void* p) {
    const u32 a = addr_of(p);
    for (FlashPoolSlot& s : g_flash_pools) {
        const u32 first = addr_of(s.pool.get()) + 0x18;
        if (first <= a && a <= u32(s.elem_size) * u32(s.count) + first) {
            mem::pool_free(s.pool.get(), p);
            return;
        }
    }
}

// @gow1 00174524  src: added at the front of the list under `prefix`; null: the source named `prefix` unlinked
void flash_player_set_source(FlashPlayer* p, const char* prefix, FlashVarSource* src) {
    if (src) {
        src->prefix = prefix;
        src->prefix_len = u32(std::strlen(prefix));
        src->_0c = 0;
        src->next = p->sources;
        p->sources = src;
        return;
    }
    FlashVarSource* prev = nullptr;
    for (FlashVarSource* s = p->sources.get(); s; prev = s, s = s->next.get()) {
        if (std::strcmp(s->prefix.get(), prefix) != 0) continue;
        if (prev) prev->next = s->next;
        else p->sources = s->next;
        return;
    }
}

// @gow1 00180acc  a sprite placed (by instance name) in one of `sprite`'s frames: the placed character's
// sprite definition (kind 7), else null
u8* flash_sprite_find_in(FlashPlayer* p, u8* sprite, const char* name) {
    const u16 frames = u16(*reinterpret_cast<be<u16>*>(sprite + 2));
    if (!frames) return nullptr;
    u8* frame_list = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(sprite + 0x10)));
    for (u16 f = 0; f != frames; ++f) {
        u8* frame = frame_list + u32(f) * 8;
        const u16 n = u16(*reinterpret_cast<be<u16>*>(frame + 2));
        if (!n) continue;
        u8* places = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(frame + 4)));
        for (u16 i = 0; i != n; ++i) {
            u8* place = places + u32(i) * 10;
            const u16 name_off = u16(*reinterpret_cast<be<u16>*>(place + 8));
            if (name_off == 0xffff) continue;
            FlpMovie* m = p->movie.get();
            const u32 s = name_off + addr_of(m->p10.get());
            if (!s || std::strcmp(ptr<char>(s), name) != 0) continue;
            u8* ch = m->p0.get() + u32(u16(*reinterpret_cast<be<u16>*>(place + 2))) * 4;
            if (u16(*reinterpret_cast<be<u16>*>(ch)) == 7)
                return m->p6.get() + u32(u16(*reinterpret_cast<be<u16>*>(ch + 2))) * 0x18;
        }
    }
    return nullptr;
}

// @gow1 00180c78  a named sprite: placed in the root, else in any sprite definition (first found)
u8* flash_sprite_find(FlashPlayer* p, const char* name) {
    if (u8* s = flash_sprite_find_in(p, p->movie->p7.get(), name)) return s;
    FlpMovie* m = p->movie.get();
    for (u32 i = 0; i < u32(m->n0); ++i) {
        u8* ch = m->p0.get() + i * 4;
        if (u16(*reinterpret_cast<be<u16>*>(ch)) != 7) continue;
        u8* s = flash_sprite_find_in(p, m->p6.get() + u32(u16(*reinterpret_cast<be<u16>*>(ch + 2))) * 0x18, name);
        if (s) return s;
        m = p->movie.get();
    }
    return nullptr;
}

// @gow1 00180d74  the first button (character kind 1) placed in the named sprite that has a resolved name
u8* flash_button_find(FlashPlayer* p, const char* sprite_name) {
    u8* sprite = flash_sprite_find(p, sprite_name);
    if (!sprite) return nullptr;
    const u16 frames = u16(*reinterpret_cast<be<u16>*>(sprite + 2));
    if (!frames) return nullptr;
    u8* frame_list = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(sprite + 0x10)));
    for (u16 f = 0; f != frames; ++f) {
        u8* frame = frame_list + u32(f) * 8;
        const u16 n = u16(*reinterpret_cast<be<u16>*>(frame + 2));
        if (!n) continue;
        FlpMovie* m = p->movie.get();
        u8* places = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(frame + 4)));
        for (u16 i = 0; i != n; ++i) {
            u8* ch = m->p0.get() + u32(u16(*reinterpret_cast<be<u16>*>(places + u32(i) * 10 + 2))) * 4;
            if (u16(*reinterpret_cast<be<u16>*>(ch)) != 1) continue;
            u8* button = m->p1.get() + u32(u16(*reinterpret_cast<be<u16>*>(ch + 2))) * 8;
            const u16 names = u16(*reinterpret_cast<be<u16>*>(button + 2));
            if (!names) continue;
            u8* list = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(button + 4)));
            for (u16 k = 0; k != names; ++k) {
                if (u32(*reinterpret_cast<be<u32>*>(list + u32(k) * 8 + 4))) return button;
            }
        }
    }
    return nullptr;
}

// @gow1 0017b244  the name of the instance the player's model belongs to (its definition +0xc)
const char* flash_inst_model_name(FlashInst* f) {
    Obj* model = f->player->model.get();
    const u8* def = reinterpret_cast<const u8*>(model->owner->def.get());
    return reinterpret_cast<const char*>(def) + 0xc;
}

// @gow1 0017b22c
void flash_inst_set_model(FlashInst* f, Obj* model) { f->player->model = model; }

// @gow1 00181390
void flash_inst_set_source(FlashInst* f, const char* prefix, FlashVarSource* src) {
    flash_player_set_source(f->player.get(), prefix, src);
}

// @gow1 0017b238
Obj* flash_inst_model(FlashInst* f) { return f->player->model.get(); }

// @gow1 00181e50  the model's instance destroyed, the flash instance deactivated and destroyed
void flash_inst_stop(FlashInst* f) {
    if (!f) return;
    Instance* owner = flash_inst_model(f)->owner.get();
    ObjClass* oc = obj_class_of(owner);
    oc->vt->destroy(oc, owner);
    ObjClass* fc = obj_class_of(f);
    fc->vt->deactivate(fc, f);
    fc = obj_class_of(f);
    fc->vt->destroy(fc, f);
}

// @gow1 00181c9c  the named instance's movie "FLP_<name>" started on it: a new flash instance drawn on the
// instance's first model, activated (null: no such instance or movie)
FlashInst* flash_inst_start(const char* name) {
    char buf[64];
    std::strcpy(buf, name);
    auto* inst_def = static_cast<ObjHdr*>(find_named(buf));
    if (!inst_def) return nullptr;
    std::sprintf(buf, "FLP_%s", name);
    auto* movie = static_cast<ObjHdr*>(find_named(buf));
    if (!movie) return nullptr;
    ObjClass* ic = g_006cffd0[u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(inst_def) + 2))].get();
    auto* inst = reinterpret_cast<Instance*>(ic->vt->create(ic, reinterpret_cast<const ObjDef*>(inst_def)));
    Obj* model = nullptr;
    if (void* link = inst->children[child_slot(15)].get()) model = obj_from_link(link);
    ObjClass* mc = g_006cffd0[u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(movie) + 2))].get();
    auto* f = reinterpret_cast<FlashInst*>(mc->vt->create(mc, reinterpret_cast<const ObjDef*>(movie)));
    flash_inst_set_model(f, model);
    ObjClass* fc = g_006cffd0[obj_class(f->id)].get();
    fc->vt->activate(fc, f);
    return f;
}

// @gow1 00182db0
void flash_inst_construct(FlashInst* f, const ObjDef* def) {
    c13_part_base(reinterpret_cast<C13Part*>(f), def, g_0069e7e8 + 0x18);
    auto* p = static_cast<FlashPlayer*>(mem::heap_alloc(mem::heap_current(), 0xd38, 0x10));
    Mat4* const mats[3] = {&p->m0, &p->m1, &p->m2};
    for (Mat4* m : mats) {
        for (u32 i = 0; i < 16; ++i) m->m[i] = (i % 5) == 0 ? 1.0f : 0.0f;   // identity
    }
    for (auto& c : p->cx) c = 0x100;
    p->movie = reinterpret_cast<FlpMovie*>(const_cast<ObjDef*>(def));
    p->frame = -1;
    p->root = nullptr;
    p->actions = nullptr;
    p->actions_tail = nullptr;
    p->sources = nullptr;
    p->model = nullptr;
    p->view = nullptr;
    p->packet = 0;
    p->start_ms = 0;
    p->_cf4 = 0;
    p->_cf8 = 0;
    p->same_frame = 0;
    p->redraw = 0;
    p->ticks = 0;
    p->_d34 = 2;
    p->start = -1;
    for (auto* w : {&p->pad[0], &p->pad[1], &p->pressed0, &p->released0, &p->pressed1, &p->released1}) *w = 0;
    p->_d30 = 0;
    f->player = p;
    const u32 t = flash_clock();
    p->start_ms = u32((u64(t) + u64(ps2clock::g_clock.total_a)) / 0x24a);
    for (auto& o : f->objs) o = nullptr;
}

// @gow1 00183080 @gow2-open 00277c1c  (class 33's server: alloc)
ObjHdr* flash_inst_make(ObjClass*, const ObjDef* def) {
    auto* f = static_cast<FlashInst*>(mem::heap_alloc(mem::heap_current(), 0xf0, 0x10));
    flash_inst_construct(f, def);
    return f;
}

// @gow1 00182024 @gow1 00181430  the player's buffer, root and the instance's display objects destroyed, the player freed,
// the instance detached
void flash_inst_release(FlashInst* f) {
    FlashPlayer* p = f->player.get();
    if (p->view) mem::free(p->view.get());
    if (void* r = p->root.get()) {
        vcall<void>(r, 0);
        flash_free(p->root.get());
    }
    mem::free(f->player.get());
    for (auto& o : f->objs) {
        if (void* d = o.get()) {
            vcall<void>(d, 0);
            flash_free(o.get());
        }
    }
    obj_detach(f);
}

// @gow1 00182124 @gow2-open 00276d28  (class 33's server: free)
void flash_inst_free(ObjClass*, ObjHdr* o) {
    if (!o) return;
    flash_inst_release(static_cast<FlashInst*>(o));
    mem::free(o);
}

}  // namespace gowc::engine
