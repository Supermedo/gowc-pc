// SuperMedo God of War Collection PC - gow2 build only: the parts of GOW2's set constructors
// (src/gow2/engine/level_tables.cpp) that touch globals still named by GOW1 placeholders (g_<gow1 address>,
// which src/gow2 code cannot name), and child_slot_assign (GOW1 0x15d558 = GOW2 0x252170, a closed pair) whose
// tagged C++ is in src/gow1/engine/world_class.cpp (not built for gow2; is changing it). When those
// globals get names and world_class.cpp / level_sets.cpp are split, this file goes away.
#include "gowc/game.h"
#if GOWC_GAME == 2
#include <cstring>
#include "gow1/engine/level_set.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/render/vif_packet.h"

extern "C" {
extern gowc::be<gowc::u32> g_00698644;                 // the next free child-list slot (GOW2 0x7eec70)
extern gowc::bep<gowc::engine::ObjClass> g_00563984;   // the default collision level (GOW2 0x6b9ce8)
extern gowc::bep<gowc::engine::ObjClass> g_006a0fc8;   // the lights' default level (GOW2 0x7f2e38)
extern gowc::u8 g_006d16c8[];                          // class 30's node pool, then its factories by type (GOW2 0x82324c)
}

namespace gowc::engine {

// @gow2 00252170  (GOW1 child_slot_assign 0x15d558, a closed pair; GOW1's C++ is world_class.cpp's) gives a class the next
// child-list slot of Instance
void child_slot_assign(u32 cls) {
    g_00698648[cls] = u32(g_00698644);
    g_00698644 = u32(g_00698644) + 1;
}

// the child-list slots' reset in the instances' set constructor (inlined there): every slot unassigned
void child_slots_reset() {
    for (int i = 0; i < 0x22; ++i) g_00698648[i] = 0xffffffffu;
}

// class 16's (GOW1 17's) default collision level (0x6b9ce8): its constructor clears it, the set's make_default sets it
void default_collision_level_set(ObjClass* l) { g_00563984 = l; }
// ... and read by the GOW2 collision records (src/gow2/engine/coll_record2.cpp)
void* default_collision_level() { return g_00563984.get(); }

// class 25's (GOW1 30's) factory for an object type (its table is filled by GOW1 init_001d6bd8 = GOW2 0x2cfd94)
void* c30_factory(u32 type) { return ptr<void>(u32(*reinterpret_cast<be<u32>*>(g_006d16c8 + type * 4 + 4))); }

// class 6's default level (0x7f2e38), set by the lights set's make_default
void lights_default_level_set(ObjClass* l) { g_006a0fc8 = l; }
// ... and read by GOW2's draws (src/gow2/engine/c1c_server2.cpp)
void* lights_default_level() { return g_006a0fc8.get(); }

// class 8's GS state packets (GOW2 0x28139c full, 0x281ee0 bare; tagged wrappers in src/gow2/render/gs_state.cpp):
// GOW1 level_sets.cpp build_template / gs_state_template(_bare), but the copy has no PacketTemplate header,
// only the packet (n + 4 bytes allocated, n rounded down to 16 copied)
u32 gs_template_build2(bool bare) {
    using render::vif::put32;
    alignas(16) static u8 scratch[0x1000];
    auto* a = static_cast<mem::Arena*>(mem::alloc(sizeof(mem::Arena)));
    a->vt = &mem::g_arena_vt;
    a->flags = 0;
    for (auto& m : a->marks) m = -1;
    a->_648 = 0;
    a->_650 = 0;
    a->hi = scratch + sizeof(scratch);
    a->base = scratch;
    a->lo_start = scratch;
    a->lo = scratch;
    render::vif::push_arena(a);
    render::vif::align16();
    if (!bare) {
        *g_0069e1d0.get() = 0u;
        put32(0x30000000);
        for (int i = 0; i < 4; ++i) put32(0);
        put32(0x01000101);   // STCYCL 1,1
        g_0069e1d0 = g_0069e1d0.get() + 1;
    } else {
        *g_0069e1d0.get() = 0x01000101u;
        g_0069e1d0 = g_0069e1d0.get() + 1;
    }
    render::vif::begin_unpack(0, 0x6c000000, 0);
    auto* tag = g_0069e1d0.get();
    g_0069e1e4 = 0x10;
    g_0069e1e0 = tag;
    tag[3] = 0u;
    tag[1] = 0x10000000u;   // NREG 1
    tag[2] = 0xeu;          // A+D
    tag[0] = 0x8000u;       // EOP
    auto* p = reinterpret_cast<be<u64>*>(tag) + 1;
    const u64 k_pairs[] = {0x1234, 0x18, 0x4567, 0x40, 0x3f80000080808080ull, 1, 0x8000008080ull,
                           0x3b, bare ? 0x50000ull : 0x5360bull, 0x47, 0, 0x42, 0, 0x4e};
    for (u64 v : k_pairs) *++p = v;
    if (!bare) {
        static const u64 k_rest[] = {0, 6, 0, 8, 0, 0x14, 0, 0x34, 0, 0x36};
        for (u64 v : k_rest) *++p = v;
    }
    g_0069e1d0 = reinterpret_cast<be<u32>*>(p + 1);
    render::vif::end_gif();
    render::vif::end_unpack();
    render::vif::align16();
    const u32 n = addr_of(g_0069e1d0.get()) - addr_of(g_0069e1d8.get());
    void* t = mem::alloc(n + 4);
    std::memcpy(t, g_0069e1d8.get(), n & ~0xfu);
    render::vif::pop_arena();
    return addr_of(t);
}

}  // namespace gowc::engine
#endif
