// SuperMedo God of War Collection PC - decompiled GOW2: class 0x1b's level object, the flash server (GOW1
// engine/pooled_server.cpp C21Server / c21_server_init 0x1875e8 / c13_server_make 0x198658's shape). GOW2's is
// 0x54 bytes over the class 33-style server: +0x48 is not a pool but the view bits 0x40000000, +0x4c 4, +0x50 0.
#include "gow1/engine/level_set.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {
void pooled_register(ObjClass*);
bool pooled_construct(ObjClass* c, ObjHdr* o, const ObjDef*);
struct RecordHeader;
ObjHdr* flp_record_load2(ObjClass* cls, RecordHeader* rec, u8* payload);   // 0x27788c (flp_load2.cpp)
ObjHdr* flash_inst_make2(ObjClass*, const ObjDef* def);   // 0x277c1c (flash_player2.cpp)
void flash_inst_free2(ObjClass*, ObjHdr* o);             // 0x276d28 (flash_player2.cpp)
void c21_server_update_all2(ObjClass* c);                  // 0x27c8d8 (below)
}  // namespace gowc::engine

extern "C" {
// not decompiled yet (GOW2): the flash server's slots
extern gowc::be<gowc::u32> g_007f2e4c;                              // the view being drawn (GOW1 0x6a0fe0)

extern gowc::be<gowc::u32> g_0056b9b0;                              // GOW1 0x52b4d8 (3)
}

namespace gowc::engine {

void flash_inst_update2(ObjClass* c, ObjHdr* o);   // 0x276c20 (flash_display2.cpp)

struct FlashServer2 : PooledServer {   // PooledServer::pool is here a value
    be<u32> _4c;    // 0x4c 4
    be<u32> _50;    // 0x50 0
};
GOWC_SIZE(FlashServer2, 0x54);

namespace {
PooledServer* ps(ObjClass* c) { return reinterpret_cast<PooledServer*>(c); }

// @gow2 00421e70
void flash_server_dtor(ObjClass* c) { pooled_server_release_nodes(ps(c)); }
// @gow2 00421fa0
void flash_server_destroy(ObjClass* c) {
    pooled_server_release_nodes(ps(c));
    mem::free_checked(c);
}
}  // namespace
// @gow2 00421c7c  GOW1 pooled_class_def 0x3894dc (also the c1c / c27 servers' slot 0x38)
u32 flash_server_class_def(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    const u32 w1c = c->_1c, max_active = c->max_active;
    auto* d = static_cast<be<u32>*>(mem::alloc(0x14));
    d[1] = 0;
    d[0] = (type << 16) | type;
    d[4] = 0;
    d[2] = w1c;
    d[3] = max_active;
    return addr_of(d);
}
namespace {
// @gow2 00421c04
void flash_server_frame_begin(ObjClass*) {}
}  // namespace
// @gow2 00421c08  (GOW1 c21_server_frame_end 0x389468; also the model server's)
void flash_server_frame_end(ObjClass*) {}

const RenderServerVt g_flash_server_vt2 = {{   // (GOW2 0x516178, GOW1 0x4d5400's slots)
    flash_server_dtor, flash_server_destroy, pooled_register, c21_server_update_all2, obj_class_shutdown, obj_class_create,
    obj_class_activate, flash_inst_update2, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(flp_record_load2), obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, flash_server_class_def, obj_class_slot_3c, obj_class_slot_40,
    obj_class_slot_44, obj_class_slot_48, flash_inst_make2, obj_class_slot_50, flash_inst_free2, pooled_construct,
    obj_class_can_free, obj_class_can_deactivate, obj_class_can_activate, obj_class_find_existing,},
    flash_server_frame_begin, flash_server_frame_end,
};

// @gow2 0027c8d8  GOW1 c21_server_update_all 0x1876fc (the view's level bits at +0x3b4 in GOW2): while the drawn view
// is one of the server's (+0x48), its objects seen by that view (their +0xd8) updated, dying ones deactivated, paused
// ones skipped
void c21_server_update_all2(ObjClass* c) {
    const u32 bits = *ptr<be<u32>>(u32(g_007f2e4c) + 0x3b4);
    if (!(bits & u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x48)))) return;
    for (ObjLink* l = c->active.get(); l;) {
        ObjHdr* h = obj_from_active_link(l);
        l = l->next.get();
        const u16 st = h->state;
        if (st & kObjStatePaused) continue;
        if (st & 3) {
            c->vt->deactivate(c, h);
            continue;
        }
        if (bits & u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(h) + 0xd8))) c->vt->update(c, h);
    }
}

// @gow2 0027cc84 @gow2 0027cb68  GOW1 c21_server_init 0x1875e8 (the base table 0x516438)
void c21_server_init2(FlashServer2* s, const ObjDef* def, const ObjClassVt* vt) {
    pooled_server_init(s, def, vt, 0);
    s->pool = ptr<mem::Pool>(u32(g_0056b9b0));
    s->_4c = 2;
}

// @gow2 00276690 @gow2 0027674c
void flash_server_construct2(FlashServer2* s, const ObjDef* def) {
    c21_server_init2(s, def, &g_flash_server_vt2);
    s->_4c = 4;
    s->pool = ptr<mem::Pool>(0x40000000u);
    s->_50 = 0;
}

// @gow2 002766ec  (class 0x1b's level alloc)
ObjHdr* flash_server_make2(ObjClass*, const ObjDef* def) {
    auto* s = static_cast<FlashServer2*>(mem::alloc(sizeof(FlashServer2)));
    flash_server_construct2(s, def);
    return &s->hdr;
}

}  // namespace gowc::engine
