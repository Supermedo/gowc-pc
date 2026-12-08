// SuperMedo GoW Collection decomp: GOW2's SCR_TurnToRock script run (0x1401d4, registered in tmove2.cpp) and the run
// it hands over to (0x13fe34). Each checked against the asm.
//
// A creature turning to stone: once its animation control's clip time (+0xac -> +0x20) is past the template's +0x10
// the stone effect named by its definition (+0x5c self-relative name) is put where the creature is (in the creature's
// level when it is held by the hero: +0x16c bit 0x200000, the holder +0x17c), and the run goes on as
// turn_to_rock_end2: at clip time 0.99 the creature's tint is reset and, when it has a stone object (slot 29), that
// object's first handle becomes the hero's held object (0x58dde0) when the creature is the hero's own; without one a
// creature that is not the hero is told 0x405.

#include <cstring>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"
#include "gow2/game/effect_handle2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the handle table
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::u8 g_0058dde0[4];           // the hero's held object's handle (hero_stats2.cpp)
}

namespace gowc::engine {
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
u32 level_find(u8* level, const char* name);                        // 0x2baed8 (class_loader.cpp)
}  // namespace gowc::engine

namespace gowc::orb {
void fx_handle_construct_named2(FxHandle2* h, const char* name, u32 flags);   // 0xc7dfc (effect_handle2.cpp)
}  // namespace gowc::orb

namespace gowc::game {
void actor_tint_tree2(u8* a, engine::Vec4 tint);   // 0x64340 (creature2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
// the object's virtual slot at PS3 byte offset `off` (n1: through engine::vcall; the object's table is the port's
// host table of function pointers, not PS3 words)
template <class R, class... A> R vslot(u8* o, u32 off, A... a) { return engine::vcall<R>(o, off / 4, a...); }
// the animation control's clip time (slot 13 -> +0xac -> +0x20), `none` without one
bool clip_time(u8* o, f32* t) {
    u8* ctl = vslot<u8*>(o, 0x34);
    if (!ctl) return false;
    *t = 0.0f;
    if (u8* c = p8(w(ctl, 0xac))) *t = at<be<f32>>(c, 0x20);
    return true;
}
constexpr u32 kHeld = 0x200000u;   // +0x16c: held by the hero
}  // namespace

// @gow2 0013fe34  SCR_TurnToRock's second run (see the file comment); one shot at clip time 0.99
void turn_to_rock_end2(engine::C4Obj* co) {
    u8* s = reinterpret_cast<u8*>(co);
    u8* o = handle_obj(w(s, 0x64));
    if (!o) return;   // (the PS3 goes on with a null object)
    if (u32(w(o, 0x16c)) & kHeld) w(p8(u32(g_00577968)), 0x18) = 0u;
    u8* ctl = vslot<u8*>(o, 0x34);
    if (!ctl || !w(ctl, 0xac) || !(f32(at<be<f32>>(p8(w(ctl, 0xac)), 0x20)) > 0.99f)) return;
    const u32 in = w(o, 4);
    const bool mine = in == u32(w(p8(w(p8(u32(g_00577968)), 4)), 4));
    u8* stone = vslot<u8*>(o, 0x74);
    actor_tint_tree2(o, engine::Vec4{1.0f, 1.0f, 1.0f, 1.0f});
    if (stone) {
        if (mine) {
            u8* list = p8(w(stone, 0xf4));
            w(g_0058dde0, 0) = (list && p8(w(list, 0)) != list) ? u32(w(p8(w(list, 0)), 8)) : 0u;
        }
    } else if (!mine) {
        struct {
            be<u16> id;
            u8 _2[2];
            be<u32> a, b, c, d;
        } msg{};
        msg.id = 0x405;
        engine::message_post2(engine::obj_class_by_index(19), p8(in), &msg);
    }
    at<be<u16>>(s, 0x2a) = 0xffff;
}

// @gow2 001401d4  SCR_TurnToRock run (see the file comment): the hero's held creature also clears the hero's +0x18
// and sets its +0x34 to the hit volumes' +0xb0 -> +0x68 each frame
void scr_turn_to_rock2(engine::C4Obj* co) {
    u8* s = reinterpret_cast<u8*>(co);
    u8* o = handle_obj(w(s, 0x64));
    if (!o) return;   // (the PS3 goes on with a null object)
    if (u32(w(o, 0x16c)) & kHeld) {
        u8* hero = p8(u32(g_00577968));
        w(hero, 0x18) = 0u;
        u8* x = p8(w(p8(w(o, 0x1c0)), 0xb0));
        w(hero, 0x34) = x ? u32(w(x, 0x68)) : 0u;
    }
    f32 t;
    if (!clip_time(o, &t)) return;
    if (!(f32(at<be<f32>>(p8(w(s, 0x6c)), 0x10)) < t)) return;
    u8* in = p8(w(o, 4));
    u8* def = vslot<u8*>(o, 0x84);
    const u32 rv = w(def, 0x5c);
    const char* name = rv ? reinterpret_cast<const char*>(def + 0x5c + rv) : "";
    if (name[0]) {
        orb::FxHandle2* fx;
        engine::ObjClass* c22 = engine::class_by_type(22);
        if (!(u32(w(o, 0x16c)) & kHeld)) {
            fx = orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
            if (fx) orb::fx_handle_construct_named2(fx, name, 0);   // (the PS3 does not check fx)
        } else {
            // the holder's instance (no check of the handle's top bits, as the PS3)
            const u32 h = w(o, 0x17c);
            u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
            u8* hi = u32(w(e, 0)) == h ? p8(w(e, 4)) : nullptr;
            if (!hi) {
                at<be<u16>>(s, 0x2a) = 0xffff;
                return;
            }
            engine::ObjClass* c1 = engine::obj_class_by_index(1);
            u8* lv = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(hi)));
            const u32 def2 = engine::level_find(p8(w(lv, 0x88)), rv ? name : nullptr);
            lv = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(hi)));
            u8* l88 = p8(w(lv, 0x88));
            engine::ObjClass* lc = engine::obj_class_by_index(at<be<u16>>(l88, 6));
            lc->vt->slot_40(lc, reinterpret_cast<engine::ObjHdr*>(l88 + 4));
            fx = orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
            if (fx) orb::fx_handle_construct_def2(fx, ptr<const engine::ObjDef>(def2), 0);
            c22->vt->slot_44(c22);
        }
        if (fx && s32(u32(fx->flags)) >= 0) {
            // the effect's local matrix = the creature's; its stamp touched
            u8* fi = reinterpret_cast<u8*>(fx->instance.get());
            std::memcpy(fi + 0x20, in + 0x20, 0x40);
            const u64 st = u64(engine::g_xform_stamp) + 1;
            engine::g_xform_stamp = st;
            at<be<u64>>(fi, 0x68) = s16(u16(at<be<u16>>(fi, 0x60))) == -1 ? st : 0;
        }
    }
    at<bep<void>>(s, 0x3c) = reinterpret_cast<void*>(turn_to_rock_end2);
}

}  // namespace gowc::game
