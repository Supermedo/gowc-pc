// SuperMedo God of War Collection PC - decompiled GOW2: SCR_SeekRider / SCR_SeekMount (registered in tmove2.cpp; also
// the per-frame callbacks of Enemy1's handle kinds 2 / 1, enemy1_2.cpp) and the riders' wait list (0x58dd1c: a count
// and up to four rider handles). A mount (a creature) waits for a rider; a rider looks through the list for a mount
// of its kind, climbs on (its +0x168 low half 0x2000, the handles crossed: rider +0x1b4 the mount, mount +0x1b8 the
// rider) and is put right after the mount in their update group. Each checked against the asm.
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;     // the object handle table (12-byte entries from +8: handle, instance, object)
extern gowc::be<gowc::s32> g_0058dd1c;     // the wait list's count
extern gowc::u8 g_0058dd20[0x14];          // its handles (four, and a fifth word the removal clears)
extern gowc::be<gowc::u32> g_007eec74[];   // the instances' child-list slots by class
}

namespace gowc::engine {
struct Actor;
void actor_set_164(Actor* a, f32 v);   // 0x62228 (src/engine/game/actor_fields.cpp)
ObjClass* obj_class_by_index(u32 i);
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
void enemy_ai_seen2(u8* a, u32 h);                                    // 0x457a0 (enemy1_2.cpp)
}  // namespace gowc::engine

namespace gowc::game {
u8* hv_target2(u8* hv);                       // 0xe35a0 (hit_volume2.cpp)
void hit_volumes_clear2(u8* hv);              // 0xe56a0 (creature2.cpp)
void hv_anims_follow2(u32 hv);                // 0xe7cdc (hit_volume2.cpp)
void actor_wake_tree2(u8* a);                 // 0x65eac (creature2.cpp)
void anim_ctl_add_player2(u8* ctl, u8* player);   // 0xce2f0 (blades2.cpp)
void anim_ctl_reset2(u8* ac);                 // 0xcf5a4 (creature2.cpp)
void actor_sleep_tree2(u8* a);                // 0x65c4c (creature2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
be<u32>& slot(s32 i) { return *reinterpret_cast<be<u32>*>(g_0058dd20 + i * 4); }

// a handle's object (null when the handle is stale or a special one)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
// the first plain handle (top bits clear) on an actor's instance's handle list (+4 -> +0xf4), 0 if none
u32 first_handle(u8* a) {
    u8* list = p8(w(p8(w(a, 4)), 0xf4));
    if (!list) return 0;
    for (u8* n = p8(w(list, 0)); n != list; n = p8(w(n, 0)))
        if (!(u32(w(n, 8)) & 0xe0000000u)) return w(n, 8);
    return 0;
}
// the object's virtual slot at PS3 byte offset `off` (n1: through engine::vcall; the object's table is the port's
// host table of function pointers, not PS3 words)
template <class R, class... A> R vslot(u8* o, u32 off, A... a) { return engine::vcall<R>(o, off / 4, a...); }
}  // namespace

// @gow2 0012fcd0  entry i taken off the wait list: the count down, the entries after it moved up one, and the word
// after the new last one cleared
void rider_wait_remove2(s32 i) {
    const s32 n = s32(g_0058dd1c) - 1;
    g_0058dd1c = n;
    slot(i) = 0u;
    if (n > i) {
        const s32 moves = i + 1 > n ? 1 : n - i;
        for (s32 k = 0; k < moves; ++k) slot(i + k) = u32(slot(i + k + 1));
    }
    slot(n + 1) = 0u;
}

// @gow2 0012fd60  1 when the object is there and its slot 28 (+0x70) answers 0
u32 rider_slot28_zero2(u8* o) {
    if (!o) return 0;
    const s32 v = vslot<s32>(o, 0x70);
    const s32 s = v >> 31;
    return u32(((v ^ s) - s) - 1) >> 31;
}

// @gow2 0012ffac  the mount waits: its first handle put on the wait list unless it is there already (1); 0 when the
// list is full (four)
s32 rider_wait_add2(u8* mount) {
    const u32 h = first_handle(mount);
    for (s32 i = 0; i < 4; ++i)
        if (u32(slot(i)) == h) return 1;
    const s32 n = g_0058dd1c;
    if (n > 3) return 0;
    g_0058dd1c = n + 1;
    slot(n) = h;
    return 1;
}

// @gow2 0013008c  the rider climbs on the mount: rider +0x168's low half 0x2000; the handles crossed (rider +0x1b4 the
// mount's first, mount +0x1b8 the rider's); the rider's animation player (its slot 13 controller's +0x90) added to the
// mount's controller, the rider's hit volumes cleared and its controller reset, the mount's hit volumes' moves played
// on. Then in the class 20 level group that holds the rider's class 20 child, the mount's child and then the rider's
// are moved to the end (the mount updates just before the rider). The PS3 also looks up the group holding the
// mount's child and does not use it; with no rider child it writes to address 4 (left out here, as are its
// other null cases).
void rider_mount2(u8* rider, u8* mount) {
    w(rider, 0x168) = (u32(w(rider, 0x168)) & 0xffff0000u) | 0x2000u;
    w(rider, 0x1b4) = mount ? first_handle(mount) : 0u;
    w(mount, 0x1b8) = first_handle(rider);
    u8* mctl = vslot<u8*>(mount, 0x34);
    u8* rctl = vslot<u8*>(rider, 0x34);
    anim_ctl_add_player2(mctl, p8(w(rctl, 0x90)));
    hit_volumes_clear2(p8(w(rider, 0x1c0)));
    anim_ctl_reset2(vslot<u8*>(rider, 0x34));
    hv_anims_follow2(w(mount, 0x1c0));
    // the class 20 children (object = link - 0x18) of both
    const u32 slot20 = u32(g_007eec74[20]);
    const auto child20 = [&](u8* a) -> u8* {
        const u32 link = w(p8(w(a, 4)), 0xb8 + slot20 * 4);
        return link != 0 && link != 0x14 ? p8(link - 0x18) : nullptr;
    };
    u8* rc = child20(rider);
    u8* mc = child20(mount);
    // class 20's level class for the current level set (its +0x44th 12-byte entry at +0x24, slot +0xd4)
    const u32 cls = addr_of(engine::obj_class_by_index(20));
    const u32 set = u32(w(p8(u32(w(p8(cls), 0x24)) + u32(w(p8(cls), 0x44)) * 12), 0));
    const u32 lc_link = w(p8(set + u32(w(p8(cls), 0xd4)) * 4), 0);
    u8* lc = lc_link ? p8(lc_link - 4) : nullptr;
    // its groups (list +0x24, group = link - 0xc) each list their members (+0x24, member = link - 0xc)
    if (!lc) return;   // (the PS3 reads its list at address 0x20)
    u8* group = nullptr;
    for (u32 gl = w(lc, 0x24); gl != 0 && !group;) {
        u8* g = gl != 8 ? p8(gl - 0xc) : nullptr;
        gl = w(p8(gl), 0);
        if (!g) continue;   // (the PS3 reads address 0x24)
        for (u32 ml = w(g, 0x24); ml != 0; ml = w(p8(ml), 0))
            if ((ml != 8 ? p8(ml - 0xc) : nullptr) == rc) {
                group = g;
                break;
            }
    }
    if (!group) return;   // (the PS3 goes on with the group at address 0)
    // the members' links (+0xc), each {next, prev}; the group's list head +0x24, tail +0x28
    be<u32>& head = w(group, 0x24);
    be<u32>& tail = w(group, 0x28);
    const auto unlink = [&](u32 l) {
        if (u32(w(p8(l), 4))) w(p8(u32(w(p8(l), 4))), 0) = u32(w(p8(l), 0));
        else head = u32(w(p8(l), 0));
        if (u32(w(p8(l), 0))) w(p8(u32(w(p8(l), 0))), 4) = u32(w(p8(l), 4));
        else tail = u32(w(p8(l), 4));
        w(p8(l), 4) = 0u;
        w(p8(l), 0) = 0u;
    };
    const u32 ml = mc ? addr_of(mc) + 0xc : 0u;
    const u32 rl = rc ? addr_of(rc) + 0xc : 0u;
    if (!ml) return;   // (no mount child: the PS3 works on address 0)
    unlink(ml);
    if (rl) unlink(rl);
    if (u32(tail)) w(p8(tail), 0) = ml;
    else head = ml;
    w(p8(ml), 4) = u32(tail);
    tail = ml;
    if (!rl) return;
    w(p8(ml), 0) = rl;
    w(p8(rl), 4) = u32(tail);
    tail = rl;
}

// @gow2 00130e18  the rider (null: none, the found mount's rider cleared) looks for a mount: the wait list from its
// end, an entry whose object is gone, answers slot 28 non-zero or has no +0x1c4 is dropped; an entry whose template
// (+8, self-relative +8) kind byte +0xc is `kind` (-1: any) is taken off the list and, with `msg` (the script's
// data), the rider's AI is shown the mount and class 19 is told {0x401, 9, msg, the mount's handle, 0} for the AI's
// instance, and the mount's +0x1b8 becomes the rider's first handle; without `msg` the rider's tree is woken and it
// climbs on (rider_mount2). 1 found, 0 none
s32 rider_seek_mount2(u8* rider, u32 msg, s8 kind) {
    for (s32 i = s32(g_0058dd1c) - 1; i >= 0; --i) {
        const u32 h = slot(i);
        u8* m = handle_obj(h);
        if (!rider_slot28_zero2(m) || u32(w(m, 0x1c4)) == 0) {
            rider_wait_remove2(i);
            continue;
        }
        if (kind != -1) {
            u8* rec = p8(w(m, 8) + 8);
            const s32 rel = s32(u32(w(rec, 0)));
            u8* tmpl = rel ? rec + rel : nullptr;
            if (s8(tmpl[0xc]) != kind) continue;
        }
        rider_wait_remove2(i);
        if (msg == 0) {
            actor_wake_tree2(rider);
            rider_mount2(rider, m);
            return 1;
        }
        u8* ai = p8(w(rider, 0x1b0));
        engine::enemy_ai_seen2(ai, h);
        struct {
            be<u16> id;
            u8 _2[2];
            be<u32> kind, data, handle, zero;
        } note{};
        note.id = 0x401;
        note.kind = 9u;
        note.data = msg;
        note.handle = h;
        note.zero = 0u;
        engine::message_post2(engine::obj_class_by_index(19), p8(w(p8(w(ai, 4)), 4)), &note);
        w(m, 0x1b8) = rider ? first_handle(rider) : 0u;
        return 1;
    }
    return 0;
}

// @gow2 00130ca0  SCR_SeekRider's run (also Enemy1's handle kind 2): the mount (+0x64) keeps a rider that is on it
// (the rider's mount handle is this one and its +0x168 bit 0x2000) or that its hit volumes target; else its rider
// handle is cleared and it waits on the list. Done (+0x2a = 0xffff) while it has a rider or is on the list
void scr_seek_rider2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* mount = handle_obj(w(o, 0x64));
    if (u8* rider = handle_obj(w(mount, 0x1b8))) {
        const u8* rm = handle_obj(w(rider, 0x1b4));
        const u32 on = rm == mount ? (u32(w(rider, 0x168)) >> 13) & 1 : 0u;
        if (hv_target2(p8(w(rider, 0x1c0))) == mount || on) {
            *reinterpret_cast<be<u16>*>(o + 0x2a) = 0xffff;
            return;
        }
        w(mount, 0x1b8) = 0u;
    }
    if (rider_wait_add2(mount)) *reinterpret_cast<be<u16>*>(o + 0x2a) = 0xffff;
}

// @gow2 001305cc  SCR_AttachToMount's run: the rider (+0x64) climbs on what its hit volumes target, when that is there
// and its slot 28 answers 0 (rider_slot28_zero2). (A stale rider handle: the PS3 reads its hit volumes at address
// 0x1c0; left out here.)
void scr_attach_to_mount2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* rider = handle_obj(w(o, 0x64));
    if (!rider) return;
    u8* mount = hv_target2(p8(w(rider, 0x1c0)));
    if (rider_slot28_zero2(mount)) rider_mount2(rider, mount);
}

// @gow2 00131100  SCR_SeekMount's run (also Enemy1's handle kind 1): the rider (+0x64) looks for a mount of the kind
// at +0x7f (when +0x78 is set; else any) with the script data (+0x6c's self-relative +0xc). Done when there is no
// rider, it already has a mount, or one is found
void scr_seek_mount2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* rider = handle_obj(w(o, 0x64));
    u32 msg = 0;
    if (u32 t = w(o, 0x6c)) {
        u8* at = p8(t + 0xc);
        const s32 rel = s32(u32(w(at, 0)));
        msg = rel ? addr_of(at) + u32(rel) : 0u;
    }
    const s8 kind = u32(w(o, 0x78)) ? s8(o[0x7f]) : s8(-1);
    if (!rider || handle_obj(w(rider, 0x1b4)) || rider_seek_mount2(rider, msg, kind))
        *reinterpret_cast<be<u16>*>(o + 0x2a) = 0xffff;
}

// @gow2 0012fe7c  SCR_KillRider run: the rider (+0x1b8) of the object (+0x64) gets +0x164 0 and its instance tree
// put to sleep; one shot. (The PS3 goes on with a null object or rider; here nothing is done then.)
void scr_kill_rider2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* m = handle_obj(w(o, 0x64));
    u8* r = m ? handle_obj(w(m, 0x1b8)) : nullptr;
    if (r) {
        engine::actor_set_164(reinterpret_cast<engine::Actor*>(r), 0.0f);
        actor_sleep_tree2(r);
    }
    *reinterpret_cast<be<u16>*>(o + 0x2a) = 0xffff;
}

}  // namespace gowc::game
