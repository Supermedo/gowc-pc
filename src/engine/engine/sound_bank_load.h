// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the sound bank load helpers both games share,
// split from src/gow1/engine/sound_bank_loader.cpp (GOW2's bank service: src/gow2/sound/sound_banks.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

struct SoundEntry {
    be<u32> header;  // 0x00 kind 1
    be<u32> sound;   // 0x04 the sound's index in the bank (bits 5-15), then its handle
};
GOWC_SIZE(SoundEntry, 8);

// a bank file's payload: its sounds' names and indices, then the bank itself
struct BankFileSound {
    char name[0x18];         // 0x00
    be<u32> index;           // 0x18 bits 0-10
};
struct BankFile {
    u8 _00[4];
    be<s32> count;           // 0x04 (little-endian in the file)
    BankFileSound sounds[1]; // 0x08 count of them, then the bank
};

void entry_set_handle(u32 handle, SoundEntry* e);   // 0x1b26ac
void bank_load_done();                              // 0x1b3714
void bank_load_begin(void* data, u8 owned);         // 0x1b268c
void bank_file_swap(BankFile* f);                   // 0x1b26b4
// the level loader's count of loads holding it (GOW1 g_types.stop 0x6d0afc, GOW2 0x8228b8)
be<u32>& record_loader_stop();

}  // namespace gowc::engine
