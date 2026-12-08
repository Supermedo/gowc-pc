// SuperMedo God of War Collection PC - decompiled GOW2: SCR_SwitchNavBanks (registered in tmove2.cpp): the script
// creature's navigation (its slot-13 block) put on one bank.
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries from +8: handle, instance, object)
}

namespace gowc::game {

// @gow2 0012d900  SCR_SwitchNavBanks's run: the script creature (handle +0x64) living, its slot-13 block's bank list
// (+0xe2 bytes, top index +0xe6) emptied (top -1) and the template's bank (+0x6c +0x10, a float made a byte) pushed;
// every run sets +0x2a to 0xffff. Checked against the asm.
void scr_switch_nav_banks2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    const u32 h = u32(*reinterpret_cast<be<u32>*>(o + 0x64));
    if (!(h & 0xe0000000u)) {
        u8* e = ptr<u8>(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
        if (u32(*reinterpret_cast<be<u32>*>(e)) == h) {
            const f32 bank = *ptr<be<f32>>(u32(*reinterpret_cast<be<u32>*>(o + 0x6c)) + 0x10);
            if (u8* c = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(e + 8)))) {
                if (u8* nav = engine::vcall<u8*>(c, 13)) {
                    nav[0xe6] = 0xff;
                    nav[0xe6] = u8(nav[0xe6] + 1);
                    nav[0xe2 + s8(nav[0xe6])] = u8(s32(bank));
                }
            }
        }
    }
    *reinterpret_cast<be<u16>*>(o + 0x2a) = 0xffff;
}
}  // namespace gowc::game
