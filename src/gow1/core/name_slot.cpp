// SuperMedo God of War Collection PC - decompiled GOW1 (P02): an object made of a word, four zeroed words
// and a std::string copied from the global string at 0x5626dc, and the unit (with <iostream>) that
// constructs one at 0x5626fc and counts it in its +4 word.
#include <memory>
#include <new>

#include "gowc/types.h"
#include "sdk/cxxrt.h"
#include "sdk/ps3std/string.h"

extern "C" gowc::u8 g_005626dc[], g_005626f8[];

namespace gowc::core {

using string = ps3std::basic_string<char>;

struct NameSlot {
    be<u32> value;    // 0x00
    be<u32> count;    // 0x04
    be<u32> w08, w0c, w10;
    string name;      // 0x14
};
GOWC_SIZE(NameSlot, 0x30);

// @gow1 00107230 @gow2 001e8048
void name_slot_construct(NameSlot* s, u32 value) {
    s->count = 0;
    s->w08 = 0;
    s->w10 = 0;
    s->value = value;
    s->w0c = 0;
    new (&s->name) string(*reinterpret_cast<const string*>(g_005626dc));
}

// @gow1 001074d0 @gow2 001e82e8
static void name_slot_init_and_destruction(int initialize, int priority) {
    u8* g = g_005626f8;
    auto* slot = reinterpret_cast<NameSlot*>(g + 4);
    if (initialize == 1) {
        if (priority != 0xffff) return;
        sdk::ios_base_init_construct(g);
        sdk::winit_construct(g + 1);
        name_slot_construct(slot, 0);
        slot->count = u32(slot->count) + 1;
    } else if (initialize == 0 && priority == 0xffff) {
        std::destroy_at(&slot->name);   // 0x103db8 string::_Tidy(true)
        sdk::winit_destruct(g + 1);
        sdk::ios_base_init_destruct(g);
    }
}
// @gow1 001075ac @gow2 001e83c4
void name_slot_static_init() { name_slot_init_and_destruction(1, 0xffff); }
// @gow1 0010759c @gow2 001e83b4
void name_slot_static_term() { name_slot_init_and_destruction(0, 0xffff); }

}  // namespace gowc::core
