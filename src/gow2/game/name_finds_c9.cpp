// SuperMedo God of War Collection PC - decompiled GOW2: small lookups and releases near the Hermes and grapple
// systems. Each checked against the asm.
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::u8 g_0058d7cc[0x18];   // the golden arm's state: +8..+0x10 three instances (hero_stats2.cpp)
extern gowc::u8 g_0058d7e0[0x14];   // the grapple points' state: +0 every point's list, +0xc the points on
extern gowc::u8 g_0058da44[0x3c];   // the Hermes block: +8 its objects' list
}

namespace gowc::engine {
void instance_detach2(Instance* in, Instance* child, u32 keep);   // 0x24d574 (instance_put2.cpp)
void instance_def_release2(Instance* in);                          // 0x24ea98 (instance_put2.cpp)
}  // namespace gowc::engine

namespace gowc::game {

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the object (a list node's +8) whose definition's name (+0 +0x1c +8) is `name` (any case) in the ring at `head`;
// null if none
u8* ring_find_named(u8* head, const char* name) {
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
        u8* o = p8(w(n, 8));
        if (sdk::stricmp(ptr<const char>(u32(w(p8(w(o, 0)), 0x1c)) + 8), name) == 0) return o;
    }
    return nullptr;
}
}  // namespace

// @gow2 0010f514  the grapple point called `name` among all of them
u8* grapple_point_find_c9(const char* name) { return ring_find_named(g_0058d7e0, name); }

// @gow2 0010f8c0  the grapple point called `name` among those switched on
u8* grapple_point_on_find_c9(const char* name) { return ring_find_named(g_0058d7e0 + 0xc, name); }

// @gow2 00112ef8  the Hermes object called `name`
u8* hermes_obj_find_c9(const char* name) { return ring_find_named(g_0058da44 + 8, name); }

// @gow2 0010f0bc  the golden arm's three instances released (none when the first is already gone)
void golden_arm_instances_release_c9() {
    if (!w(g_0058d7cc, 8)) return;
    for (u32 off = 8; off < 0x14; off += 4) {
        if (const u32 in = w(g_0058d7cc, off)) {
            engine::instance_def_release2(ptr<engine::Instance>(in));
            w(g_0058d7cc, off) = 0u;
        }
    }
}

// @gow2 00112680  an attachment's child dropped: with flag 4 (+0x14) and a child (+8), the child is detached from
// the parent instance (+0) when it hangs on one (+0x18), switched off when its header's flag 4 (+4) is on, and the
// flag cleared
void attachment_drop_c9(u8* a) {
    if (!(w(a, 0x14) & 4)) return;
    u8* c = p8(w(a, 8));
    if (!c) return;
    if (w(c, 0x18)) engine::instance_detach2(ptr<engine::Instance>(u32(w(a, 0))), reinterpret_cast<engine::Instance*>(c), 0);
    c = p8(w(a, 8));
    if (*reinterpret_cast<be<u16>*>(c + 4) & 4) {
        auto* hd = reinterpret_cast<engine::ObjHdr*>(c);
        engine::ObjClass* m = engine::obj_class_of(hd);
        m->vt->deactivate(m, hd);
    }
    w(a, 0x14) = u32(w(a, 0x14)) & ~4u;
}

}  // namespace gowc::game
