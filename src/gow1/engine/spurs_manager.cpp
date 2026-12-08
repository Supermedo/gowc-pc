// SuperMedo God of War Collection PC - decompiled GOW1 (P18): the SPURS manager main creates at boot
// (0x38 bytes at g_00810340): three SPURS instances, "BP_Misc" on 3 SPUs, "BP_RenFrag" and
// "BP_RenParticle" on one SPU each, with the PPU handler threads two steps above the caller's priority.
#include "gowc/types.h"
#include "sdk/libc.h"
#include "sdk/ps3_api.h"
#include "sdk/spurs.h"

extern "C" gowc::bep<void> g_00810340;

namespace gowc::engine {

using namespace ps3;

struct SpursManager {
    be<u32> count;                 // 0x00 4
    bep<CellSpurs> misc;           // 0x04 "BP_Misc"
    bep<CellSpurs> ren_frag;       // 0x08 "BP_RenFrag"
    bep<CellSpurs> ren_particle;   // 0x0c "BP_RenParticle"
    be<u32> _10[10];               // 0x10 cleared (task queues attached later)
};
GOWC_SIZE(SpursManager, 0x38);

static void init_instance(CellSpurs* spurs, u32 n_spus, s32 spu_priority, s32 ppu_priority, const char* name,
                          u32 name_size) {
    CellSpursAttribute attr;
    char prefix[16];
    _cellSpursAttributeInitialize(&attr, 2, 0x280001, n_spus, spu_priority, ppu_priority, false);
    cellSpursAttributeSetSpuThreadGroupType(&attr, 0x18);
    for (u32 i = 0; i < name_size; ++i) prefix[i] = name[i];
    cellSpursAttributeSetNamePrefix(&attr, prefix, name_size);
    cellSpursAttributeEnableSpuPrintfIfAvailable(&attr);
    cellSpursInitializeWithAttribute(spurs, &attr);
}

// @gow1 002728a4 @gow2 00193d1c @gow1 00272b5c @gow2 00193fd4  (an identical copy at 0x272b5c)
void spurs_manager_construct(void* self) {
    auto* m = static_cast<SpursManager*>(self);
    m->count = 4;
    m->misc = static_cast<CellSpurs*>(sdk::memalign(0x80, 0x1000));
    m->ren_frag = static_cast<CellSpurs*>(sdk::memalign(0x80, 0x1000));
    m->ren_particle = static_cast<CellSpurs*>(sdk::memalign(0x80, 0x1000));
    g_00810340 = m;
    sys_spu_initialize(6, 0);
    be<u64> thread;
    be<s32> prio;
    sys_ppu_thread_get_id(&thread);
    sys_ppu_thread_get_priority(thread, &prio);
    const s32 ppu_priority = s32(prio) - 2;
    spu_printf_initialize(ppu_priority, nullptr);
    init_instance(m->misc, 3, 0xfb, ppu_priority, "BP_Misc", 8);
    init_instance(m->ren_frag, 1, 0xfa, ppu_priority, "BP_RenFrag", 11);
    init_instance(m->ren_particle, 1, 0xfa, ppu_priority, "BP_RenParticle", 15);
    for (auto& w : m->_10) w = 0;
}

}  // namespace gowc::engine
