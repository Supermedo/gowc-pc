// SuperMedo God of War Collection PC - decompiled GOW2: the render server's sets (GOW2 classes 0xf, 0x11, 0x17,
// 0x1b, 0x20 = GOW1 0xf, 0x13, 0x1c, 0x21, 0x27; GOW1 level_sets.cpp). Their tables are GOW1's with the level
// base's GOW2 slots (see level_tables.cpp GOWC_LEVEL_VT2). GOW2 has no class 0x23 (GOW1 c35, the line levels).
// GOW2's c21 set also makes a view and puts it on the viewport list.
#include "gow2/engine/level_tables.h"
#include "gow1/engine/level_set.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"

extern "C" {
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
// not decompiled yet (GOW2)
// the c13 levels' alloc: c13_server_make2 (model_server2.cpp)
extern gowc::be<gowc::u32> g_0056ba44;                // the frame's buffer parity, as the frame began (GOW1 0x52b564)
extern gowc::be<gowc::u32> g_008226d0;                // the frame's buffer parity (GOW1 0x6d0a24)
extern gowc::u8 g_007f0e38[0x24];                     // the c21 state (GOW1 0x69e7e8): +0x1c cleared, +0x20 the view
extern gowc::u8 g_007f2e3c[8];                        // the viewport list {next, prev} (GOW1 0x6a0fe4)
extern gowc::be<gowc::f32> g_007f43b8[3];             // GOW1 0x6a24d4
}

namespace gowc::engine {

void level_set_construct2(LevelSet* w, const ObjDef* def, const ObjClassVt* vt);   // level_tables.cpp
ObjClass* make_default_level2(ObjClass* c, u32 id, const ObjClassVt* vt);
void level_base_destroy_self(ObjClass* c);
bool level_base_can_free(ObjClass* c, ObjHdr* o);
bool level_base_can_activate(ObjClass* c, ObjHdr* o);
ObjHdr* level_base_find_existing(ObjClass*, const ObjDef* def);
void render_set_frame_end(ObjClass* c);
void render_level_frame_begin(ObjClass* level);
void c13_set_frame_begin2(ObjClass* c);
ObjHdr* c0f_server_make2(ObjClass*, const ObjDef* def);   // model_server2.cpp
ObjHdr* c13_server_make2(ObjClass*, const ObjDef* def);   // model_server2.cpp
ObjHdr* c1c_server_make2(ObjClass*, const ObjDef* def);   // model_server2.cpp
ObjHdr* c27_server_make2(ObjClass*, const ObjDef* def);   // model_server2.cpp
ObjHdr* flash_server_make2(ObjClass*, const ObjDef* def);   // flash_server.cpp
bool c13_level_can_deactivate(ObjClass* c, ObjHdr* o);
void c0f_set_update_all(ObjClass* c);
// (the sets' slot 1, 0x425578 / 0x425704 / 0x435e44 / 0x421f1c / 0x296ea0, is a copy of
// set_destroy_self (class_set.cpp); the GOW1 names were link stubs)

namespace {
// a render level's table (GOW2 base slots 0x08 / 0x28 / 0x38 / 0x58 as in level_tables.cpp)
ObjClassVt render_level_vt2(ObjHdr* (*alloc)(ObjClass*, const ObjDef*),
                                      bool (*can_deactivate)(ObjClass*, ObjHdr*)) {
    return {level_base_dtor, level_base_destroy_self, obj_class_slot_2c, render_level_update_all, obj_class_shutdown,
            obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
            GOWC_LEVEL_MAKE_DEF2, obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38,
            obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, alloc,
            reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28), level_server_free, level_base_construct_obj,
            reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), can_deactivate, level_base_can_activate,
            level_base_find_existing};
}
}  // namespace

const ObjClassVt g_c0f_level_vt2 = render_level_vt2(c0f_server_make2, level_base_can_deactivate);   // (0x516950)
// GOW1's names for the c13 / c21 tables: the shared level_ctors_b.cpp constructors put them in (earlier the gow2
// link had zeroed stubs for both)
extern const ObjClassVt g_c13_level_vt;
extern const ObjClassVt g_c21_level_vt;
const ObjClassVt g_c13_level_vt = render_level_vt2(c13_server_make2, c13_level_can_deactivate);       // (0x516a38)
const ObjClassVt g_c1c_level_vt2 = render_level_vt2(c1c_server_make2, level_base_can_deactivate);   // (0x517fc8)
const ObjClassVt g_c21_level_vt = render_level_vt2(flash_server_make2, level_base_can_deactivate);       // (0x516100)
const ObjClassVt g_c27_level_vt2 = render_level_vt2(c27_server_make2, level_base_can_deactivate);   // (0x516c98)

// the default levels (GOW1 level_sets.cpp c0f / c13 / c1c / c21 / c27_make_default): a 0x3c-byte level from the
// set's fields (c0f / c1c / c27 inline the level base's constructor, c13 / c21 call their level's constructor)
static ObjClass* render_make_default2(ObjClass* c, const ObjClassVt* vt) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level2(c, (type << 16) | type | 0x40000000, vt);
}
// @gow2 00425164
ObjClass* c0f_make_default2(ObjClass* c) { return render_make_default2(c, &g_c0f_level_vt2); }
// @gow2 0028ec04  (through c13_level_construct 0x28eb20)
ObjClass* c13_make_default2(ObjClass* c) { return render_make_default2(c, &g_c13_level_vt); }
// @gow2 002d74a8
ObjClass* c1c_make_default2(ObjClass* c) { return render_make_default2(c, &g_c1c_level_vt2); }
// @gow2 00276f08  (through c21_level_construct 0x276e24) the c21 state keeps the default level (+0x1c)
ObjClass* c21_make_default2(ObjClass* c) {
    ObjClass* l = render_make_default2(c, &g_c21_level_vt);
    *reinterpret_cast<be<u32>*>(g_007f0e38 + 0x1c) = addr_of(l);
    return l;
}
// @gow2 00295068
ObjClass* c27_make_default2(ObjClass* c) { return render_make_default2(c, &g_c27_level_vt2); }

// @gow2 0028e0a8  each pool the default level's live servers use (their +0x54; up to 17 told apart) gives back its
// empty extra chunks once (pools that grow)
void c13_level_pools_trim2(ObjClass* level) {
    u32 seen[17] = {};   // (the PS3 code's 17th entry is a stack word just past its 16)
    for (ObjLink* l = level->active.get(); l; l = l->next.get()) {
        auto* sub = reinterpret_cast<u8*>(l) - 0xc;   // (the server: its header at +4)
        const u32 pool = *reinterpret_cast<be<u32>*>(sub + 0x54);
        if (!pool) continue;
        s32 at = -1;
        for (s32 i = 0; i < 16; ++i) {
            if (seen[i] == 0) {
                at = i;
                break;
            }
            if (seen[i] == pool) break;
        }
        if (at < 0) {
            bool found = false;
            for (s32 i = 0; i < 16; ++i) found = found || seen[i] == pool;
            if (found || seen[16] != 0) continue;
            at = 16;
        }
        seen[at] = pool;
        auto* p = ptr<mem::Pool>(pool);
        if (u16(p->grow) != 0) mem::pool_trim(p);
    }
}

// @gow2 002900a0  GOW1 c13_set_frame_begin 0x199448: the render frame's begin, the frame's parity noted, then the
// default level's pools trimmed
void c13_set_frame_begin2(ObjClass* c) {
    ObjClass* level = sub_at(set(c), lset(c)->base_slot);
    render_level_frame_begin(level);
    g_0056ba44 = u32(g_008226d0);
    c13_level_pools_trim2(sub_at(set(c), lset(c)->base_slot));
}

const ObjClassVt g_c0f_set_vt2 =   // (0x516860)
    GOWC_RENDER_SET_VT(set_dtor, set_destroy_self, c0f_set_update_all, c0f_make_default2);
// GOW2's c13 set keeps the sets' pause / resume (GOW1 has its own) and has its own frame begin
const ObjClassVt g_c13_set_vt2 = [] {   // (0x5169c8)
    ObjClassVt vt = GOWC_RENDER_SET_VT(set_dtor, set_destroy_self, world_update_all, c13_make_default2);
    vt.can_free = reinterpret_cast<bool (*)(ObjClass*)>(c13_set_frame_begin2);
    return vt;
}();
const ObjClassVt g_c1c_set_vt2 =   // (0x517f58)
    GOWC_RENDER_SET_VT(set_dtor, set_destroy_self, world_update_all, c1c_make_default2);
const ObjClassVt g_c21_set_vt2 =   // (0x516090)
    GOWC_RENDER_SET_VT(set_dtor, set_destroy_self, world_update_all, c21_make_default2);
const ObjClassVt g_c27_set_vt2 =   // (0x516ba8)
    GOWC_RENDER_SET_VT(set_dtor, set_destroy_self, world_update_all, c27_make_default2);

// @gow2 002875c8 @gow2 00287260  (class 0xf) GOW1 c0f_set_construct 0x190fe8
void c0f_set_construct2(void* obj, const ObjDef* def) {
    level_set_construct2(static_cast<LevelSet*>(obj), def, &g_c0f_set_vt2);
    child_slot_assign(0xf);
}
// @gow2 0028ec90 @gow2 0028ef10  (class 0x11) GOW1 c13_set_construct 0x197fd0
void c13_set_construct2(void* obj, const ObjDef* def) {
    level_set_construct2(static_cast<LevelSet*>(obj), def, &g_c13_set_vt2);
    child_slot_assign(0x11);
}
// @gow2 002d711c @gow2 002d76ac  (class 0x17) GOW1 c1c_set_construct 0x1de6a8
void c1c_set_construct2(void* obj, const ObjDef* def) {
    level_set_construct2(static_cast<LevelSet*>(obj), def, &g_c1c_set_vt2);
    child_slot_assign(0x17);
}
// @gow2 00295584 @gow2 0029581c  (class 0x20) GOW1 c27_set_construct 0x19de34
void c27_set_construct2(void* obj, const ObjDef* def) {
    level_set_construct2(static_cast<LevelSet*>(obj), def, &g_c27_set_vt2);
    child_slot_assign(0x20);
    g_007f43b8[0] = 0.0f;
    g_007f43b8[1] = 16.0f;
    g_007f43b8[2] = 30.0f;
}
// @gow2 00276fa8 @gow2 00277da0  (class 0x1b, also class 27 in 0x2b0dcc) GOW1 c21_set_construct 0x181620; GOW2 also makes a view
// (0x3c0 bytes, aspect 4/3) and pushes it at the front of the viewport list
void c21_set_construct2(void* obj, const ObjDef* def) {
    level_set_construct2(static_cast<LevelSet*>(obj), def, &g_c21_set_vt2);
    auto* st = reinterpret_cast<be<u32>*>(g_007f0e38);
    st[7] = 0u;   // +0x1c
    auto* view = static_cast<render::View*>(mem::heap_alloc(mem::heap_current(), 0x3c0, 0x10));
    render::view_construct(view);
    st[8] = addr_of(view);   // +0x20
    view->_3b0 = 0x40000000u;   // (GOW2 +0x3b4) the view's level bits
    render::View* v = ptr<render::View>(u32(st[8]));
    v->dirty = 1u;
    v->aspect = 4.0f / 3.0f;   // (0x3faaaaab)
    // a node {next, prev, view} at the front of the ring
    auto* node = static_cast<be<u32>*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    auto* head = reinterpret_cast<be<u32>*>(g_007f2e3c);
    node[2] = u32(st[8]);
    node[0] = 0u;
    node[1] = addr_of(head);
    const u32 old = head[0];
    head[0] = addr_of(node);
    node[0] = old;
    ptr<be<u32>>(old)[1] = addr_of(node);
}

}  // namespace gowc::engine
