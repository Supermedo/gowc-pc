// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2 (same code): the post office's (GOW1 class 21, GOW2
// class 19) message delivery and the listeners' calls. Moved from gow1/engine/system_class.cpp
// so gow2 builds them. GOW2's System21 has its own layout (system21.h); its listeners are class 20 (GOW1 23).
#include <cstdio>
#include <cstdlib>
#include "gowc/types.h"
#include "gowc/game.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/system21.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/statics.h"

namespace gowc::engine {

// the HFSMs' class, whose objects listen to the post office's messages
static constexpr u32 kListenerClass = GOWC_PICK(23, 20);

// @gow1 00141a90 @gow2 00234944  the queued messages: each to its instance's class-23 listeners (inside the instance's
// level; consecutive ones in the same level share the enter) and to the instance's callback
void system21_deliver(System21* s) {
    ObjClass* wc = world_class();
    u32 cur = wc->vt->slot_48(wc);
    if (u16(s->queued)) {
        bool entered = false;
        for (s32 i = 0; i < s32(u16(s->queued)); ++i) {
            Queued21& q = s->queue[i];
            Instance* in = q.target.get();
            if (!in) continue;
            const u32 slot = child_slot(kListenerClass);
            if ((u16(in->state) & 4) && in->children[slot]) {
                ObjClass* c1 = g_006cffd0[1].get();
                const u32 parent = *reinterpret_cast<be<u32>*>(static_cast<u8*>(c1->vt->slot_50(c1, in)) + 0x88);
                if (parent != cur) {
                    if (entered) wc->vt->slot_44(wc);
                    entered = true;
                    ObjHdr* ph = &ptr<ObjClass>(parent)->hdr;
                    ObjClass* pm = obj_class_of(ph);
                    pm->vt->slot_40(pm, ph);
                }
                cur = parent;
                for (auto* l = static_cast<bep<u8>*>(in->children[child_slot(kListenerClass)].get()); l;) {
                    // the listener's link is its +0x14 base's +4: null for a link of 0x14, else link - 0x18
                    u8* node = reinterpret_cast<u8*>(l) != reinterpret_cast<u8*>(0x14) ? reinterpret_cast<u8*>(l) - 0x18 : nullptr;
                    l = reinterpret_cast<bep<u8>*>(l->get());
                    vcall<void>(node, 2, q.msg);
                }
            }
            instance_notify(in, addr_of(q.msg));
        }
        if (entered) wc->vt->slot_44(wc);
    }
    s->queued = 0;
}

// @gow1 0013bb50 @gow2 0022e000  a level's listeners (links at +0xc) get the message, each as the current listener
// (0x563774, put back after each)
void level_listeners_call(ObjClass* lvl, void* msg) {
    auto* l = lvl->active.get();
    if (!l || addr_of(l) == 8) return;
    auto& current = game::current_hfsm_word();   // GOW1 0x563774, GOW2 0x6b9ad8: the listener being called
    const u32 saved = current;
    // (PC test aid: GOWC_LISTENLOG prints a level's listener count whenever it changes)
    static const bool ll = std::getenv("GOWC_LISTENLOG") != nullptr;
    u32 count = 0, last_node = 0;
    for (u8* node = reinterpret_cast<u8*>(l) - 0xc; node;) {
        ObjLink* next = l->next.get();
        current = addr_of(node);
        ++count; last_node = addr_of(node);
        vcall<void>(node, 2, msg);
        current = saved;
        l = next;
        if (!l || addr_of(l) == 8 || addr_of(l) == 0xc) break;
        node = reinterpret_cast<u8*>(l) - 0xc;
    }
    if (ll) {
        static u32 lv[32] = {}, lc[32] = {};
        const u32 a = addr_of(lvl);
        for (u32 i = 0; i < 32; ++i) {
            if (lv[i] == a || lv[i] == 0) {
                if (lv[i] == 0 || lc[i] != count) std::fprintf(stderr, "listeners level %08x count %u (was %u) last %08x end %08x\n", a, count, lc[i], last_node, addr_of(l));
                lv[i] = a; lc[i] = count;
                break;
            }
        }
    }
}

// @gow1 0013c2c4 @gow2 0022ee6c  every level of a manager that has objects: its listeners get the message, inside the
// level's parent unless that is the current one
s32 g_listen_dbg = 0;   // (PC test aid) levels_listeners_call calls left to print (set by gow2's grab log)
void levels_listeners_call(ObjClass* c, void* msg) {
    ObjClass* wc = world_class();
    const u32 cur = wc->vt->slot_48(wc);
    const bool dbg = g_listen_dbg > 0 && u16(*static_cast<be<u16>*>(msg)) == 0x64;
    if (dbg) { --g_listen_dbg; std::fprintf(stderr, "levels cur %08x:", cur); }
    for (ObjLink* l = c->active.get(); l; l = l->next.get()) {
        auto* lvl = addr_of(l) != 8 ? reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(l) - 0xc) : nullptr;
        auto* words = reinterpret_cast<be<u32>*>(lvl);
        if (dbg) std::fprintf(stderr, " %08x/%x/%08x", addr_of(lvl), u32(words[0x2c / 4]), u32(words[0x44 / 4]));
        if (!u32(words[0x2c / 4])) continue;
        const u32 parent = words[0x44 / 4];
        if (cur == parent) {
            level_listeners_call(lvl, msg);
        } else {
            ObjHdr* ph = &ptr<ObjClass>(parent)->hdr;
            ObjClass* pm = obj_class_of(ph);
            pm->vt->slot_40(pm, ph);
            level_listeners_call(lvl, msg);
            wc->vt->slot_44(wc);
        }
    }
    if (dbg) std::fprintf(stderr, "\n");
}

// @gow1 0013c408 @gow2 0022efb0  the message to the listeners of the set's default level (in the bank in use)
void set_listeners_call(LevelSet* set, void* msg) {
    ObjHdr* h = set->banks[u32(set->bank)].items[u32(set->base_slot)].get();
    levels_listeners_call(h ? reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(h) - 4) : nullptr, msg);
}

}  // namespace gowc::engine
