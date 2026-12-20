// SuperMedo God of War Collection PC - decompiled GOW2: the electric magic's cores (SCR_ElectricCore). Each checked against the asm.
//
// The electric state g_0058d5e8: four cores of 0x60, +0x180 the cores' command object, +0x184 kept (the magic stays);
// g_0058d770 the cores alive. A core: +0 its "goElectricCore" instance, +4 / +8 / +0xc the row's +0xc / +0x1c / +0x14,
// +0x10 the row's +0x18 byte, +0x14 five slots of 0xc (+0 an instance each), +0x50 one more instance, +0x5c a word.
// The magic's row: GBL +0xf4, 0x5c bytes by hero item 2 (+4 the cost, +8 the joint, +0x10 the burst's template, +0x58
// bit 0 a burst when a core ends).
#include "gowc/types.h"
#include <bit>
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block
extern gowc::u8 g_0058d5e8[0x188];       // the electric magic's state
extern gowc::be<gowc::s32> g_0058d770;   // the cores alive
}

namespace gowc::engine {
Instance* instance_from_name2(const char* name);          // 0x24ee58 (instance2.cpp)
void instance_set_time_group2(Instance* in, s16 group);   // 0x24c484 (instance2.cpp)
void instance_def_release2(Instance* in);                 // 0x24ea98 (instance_put2.cpp)
}  // namespace gowc::engine

namespace gowc::game {
u8 hero_item_byte2(u32 item);                          // 0x89a50 (hero_stats2.cpp)
engine::WorldLevel* level_electric2();                 // 0x10a484 (hero_stats2.cpp)
s32 magic_affordable2(u8* p, f32 cost);                // 0x8a270 (player_hud2.cpp)
void magic_spend2(u8* p, f32 v);                       // 0x8cc6c (hero_stats2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);     // 0x256c6c (creature2.cpp)
engine::ObjHdr* c4_handle_create2(u16 f1e, void* cb);  // (game_init.cpp)
engine::Instance* concussion_burst2(f32 damage, u32 owner_h, u8* inner, u8* level, const u8* t,
                                    const engine::Mat4* m);   // 0x104af8 (concussion2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
// a self-relative link (the word plus its own address; 0: none)
u8* rel(u8* at) {
    const u32 v = w(at, 0);
    return v ? ptr<u8>(addr_of(at) + v) : nullptr;   // (32-bit wrap: offsets may be negative)
}
// a packed table link: the top 20 bits (signed) an offset from the word itself
u8* rel12(u8* at) {
    const u32 v = w(at, 0);
    return v ? at + (s32(v) >> 12) : nullptr;
}
f32 half(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
u8* electric_row() { return rel12(p8(u32(g_00576790)) + 0xf4) + hero_item_byte2(2) * 0x5c; }
u8* core(u32 i) { return g_0058d5e8 + i * 0x60; }
void level_enter(u8* lvl) {
    engine::ObjClass* c = engine::obj_class_by_index(*reinterpret_cast<be<u16>*>(lvl + 6));
    c->vt->slot_40(c, reinterpret_cast<engine::ObjHdr*>(lvl + 4));
}
void class22_frame() {
    engine::ObjClass* c22 = engine::class_by_type(22);
    c22->vt->slot_44(c22);
}
}  // namespace

// @gow2 0010a59c  an instance slot given back (its instance released, the slot cleared)
void electric_slot_release_c10(u8* slot) {
    if (const u32 in = w(slot, 0)) {
        engine::instance_def_release2(ptr<engine::Instance>(in));
        w(slot, 0) = 0u;
    }
}

// @gow2 0010a5e4  a core ended (none: nothing): one core fewer; with the row's +0x58 bit 0 and a burst template
// (+0x10) a concussion burst at the core's matrix (the hero's first untagged handle the owner, the template's +0xc
// entry's half float +0x16 the damage, in the electric level); its instances released. NB the PS3 reads the player
// without a check; the PC makes no owner without one.
void electric_core_end_c10(u8* c) {
    if (!w(c, 0)) return;
    g_0058d770 = s32(g_0058d770) - 1;
    u8* row = electric_row();
    u8* t = rel(row + 0x10);
    if ((row[0x58] & 1) && t) {
        u32 h = 0;
        if (const u32 pl = g_00577968) {
            u8* node = p8(w(p8(w(p8(pl), 4)), 4));
            if (const u32 ring = w(node, 0xf4)) {
                for (u32 n = w(p8(ring), 0); n != ring; n = w(p8(n), 0)) {
                    if (!(u32(w(p8(n), 8)) & 0xe0000000u)) {
                        h = w(p8(n), 8);
                        break;
                    }
                }
            }
        }
        u8* lvl = reinterpret_cast<u8*>(level_electric2());
        u8* sub = rel(t + 0xc);
        concussion_burst2(half(*reinterpret_cast<be<u16>*>(sub + 0x16)), h, nullptr, lvl, t,
                          ptr<engine::Mat4>(u32(w(c, 0)) + 0x20));
    }
    engine::instance_def_release2(ptr<engine::Instance>(u32(w(c, 0))));
    w(c, 0) = 0u;
    for (u32 i = 0; i < 5; ++i) electric_slot_release_c10(c + 0x14 + i * 0xc);
    electric_slot_release_c10(c + 0x50);
}

void electric_core_frame_c11(u8* c);   // 0x10b7b0 (electric_bolts_c11.cpp)

// @gow2 0010a7e4  (C4Obj release) the cores' command object: every core ended, no command object
void electric_cores_release_c10(u8*) {
    for (u32 i = 0; i < 4; ++i) electric_core_end_c10(core(i));
    w(g_0058d5e8, 0x180) = 0u;
}

// @gow2 0010a8a0  a core started (no player: nothing): a "goElectricCore" instance (time group 2; none: the core
// stays free) at the hero's joint (the row's +8), its values from the row; one core more
void electric_core_start_c10(u8* c) {
    const u32 pl = g_00577968;
    if (!pl) return;
    u8* row = electric_row();
    auto* model = ptr<engine::Model>(u32(w(p8(w(p8(w(p8(pl), 4)), 4)), 0xfc)));
    const s32 j = model_find_joint2(model, w(row, 8));
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    u8* jm = reinterpret_cast<u8*>(model->world_joints.get()) + j * 64;
    engine::Instance* in = engine::instance_from_name2("goElectricCore");
    w(c, 0) = addr_of(in);
    if (!in) return;
    engine::instance_set_time_group2(in, 2);
    u8* ib = reinterpret_cast<u8*>(in);
    for (u32 i = 0; i < 16; ++i) f(ib, 0x20 + i * 4) = f32(f(jm, i * 4));
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    const bool own = s16(*reinterpret_cast<be<u16>*>(ib + 0x60)) == -1;
    *reinterpret_cast<be<u64>*>(ib + 0x68) = own ? u64(engine::g_xform_stamp) : u64(0);
    f(c, 4) = f32(f(row, 0xc));
    f(c, 8) = f32(f(row, 0x1c));
    f(c, 0xc) = f32(f(row, 0x14));
    w(c, 0x5c) = 0u;
    w(c, 0x10) = u32(s32(s8(row[0x18])));
    g_0058d770 = s32(g_0058d770) + 1;
}

// @gow2 0010bdc8  the cores' command object's frame: the first frame marks it (+0x2c 0x4000) and sets its release;
// later, with no core alive it is killed (+4 |= 3). The electric level entered, each core's frame (0x10b7b0), class
// 22's slot 0x44.
void electric_cores_frame_c10(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    auto& f2c = *reinterpret_cast<be<u16>*>(o + 0x2c);
    if (!(u16(f2c) & 0x4000)) {
        *reinterpret_cast<bfn<void(u8*)>*>(o + 0x48) = electric_cores_release_c10;
        f2c = u16(0x4000);
    } else {
        bool any = false;
        for (u32 i = 0; i < 4 && !any; ++i) any = w(core(i), 0) != 0u;
        if (!any) {
            auto& f4 = *reinterpret_cast<be<u16>*>(o + 4);
            f4 = u16(u16(f4) | 3);
        }
    }
    level_enter(reinterpret_cast<u8*>(level_electric2()));
    for (u32 i = 0; i < 4; ++i) electric_core_frame_c11(core(i));
    class22_frame();
}

// @gow2 0010aad4  SCR_ElectricCore's run (one shot: +0x2a -1; nothing while the magic is kept). The electric level
// entered; when the player can pay the row's cost (+4) the cores' command object is made (flags 0x1000, the frame
// above) and activated if missing, and the first free core is started and paid for. Then class 22's slot 0x44.
void scr_electric_core_c10(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (!w(g_0058d5e8, 0x184)) {
        u8* pl = p8(u32(g_00577968));
        u8* row = electric_row();
        level_enter(reinterpret_cast<u8*>(level_electric2()));
        if (magic_affordable2(pl, f(row, 4))) {
            if (!w(g_0058d5e8, 0x180)) {
                engine::ObjHdr* h = c4_handle_create2(0x1000, reinterpret_cast<void*>(electric_cores_frame_c10));
                w(g_0058d5e8, 0x180) = addr_of(h);
                engine::ObjClass* m = engine::obj_class_of(h);
                m->vt->activate(m, h);
            }
            for (u32 i = 0; i < 4; ++i) {
                if (w(core(i), 0)) continue;
                electric_core_start_c10(core(i));
                magic_spend2(pl, f(row, 4));
                break;
            }
        }
        class22_frame();
    }
    *reinterpret_cast<be<s16>*>(o + 0x2a) = s16(-1);
}

}  // namespace gowc::game
