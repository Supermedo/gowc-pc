// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, banks (see bank.h).
#include "gow1/scream/bank.h"

#include <cstring>

#include "gow1/scream/handler.h"
#include "gow1/scream/os.h"
#include "gow1/scream/sound_api.h"
#include "gow1/scream/synth.h"
#include "gow1/scream/voice.h"
#include "sdk/ps3_api.h"

namespace gowc::snd {

namespace {
constexpr u32 kMidiDIMM = 0x44494d4d;   // 'MMID' exported little-endian
constexpr u32 kMidiDIM = 0x2044494d;    // 'MID ' exported little-endian
constexpr u32 kMidiEMA = 0x20454d41;    // 'AME ' exported little-endian

// relocates an offset field to a pointer
inline void reloc(be<u32>& field, u32 base) { field = u32(field) + base; }
template <class T>
inline void reloc(bep<T>& field, u32 base) { field.addr = u32(field.addr) + base; }

inline void call_bank_event(void* bank, s32 loaded) {
    if (g_sound_callbacks && g_sound_callbacks->bank_event) g_sound_callbacks->bank_event(bank, loaded);
}
}  // namespace

// @gow1 003d6ac8 @gow2 00440d98
void init_banks() {
    g_sound_banks = nullptr;
    g_midi_blocks = nullptr;
    g_blocks2 = nullptr;
    if (!g_mem_alloc) g_mem_alloc = default_mem_alloc;
    if (!g_mem_free) g_mem_free = default_mem_free;
}

// @gow1 003d6b30 @gow2 00440e00
void bank_shutdown() {}

// @gow1 003d6b38 @gow2 00440e08
void snd_RegisterMainMemAllocator(void* (*alloc)(u32 size, u32 use, u32 flags), void (*free)(void* p)) {
    g_mem_alloc = alloc ? alloc : default_mem_alloc;
    g_mem_free = free ? free : default_mem_free;
}

// @gow1 003d6b88 @gow2 00440e58
s32 get_load_error() { return g_load_error; }

// @gow1 003d6b98 @gow2 00440e68
void announce_loaded_blocks() {
    if (!g_sound_callbacks || !g_sound_callbacks->bank_event) return;
    for (SFXBlock* b = g_blocks2; b; b = b->next) g_sound_callbacks->bank_event(b, 1);
}

// @gow1 003d6c30 @gow2 00440f00
u32 get_block_sram_size(const SFXBlock* b) { return b->sram_size; }

// @gow1 003d6c38 @gow2 00440f08
s32 is_sound_bank_loaded(const void* bank) {
    u32 a = addr_of(bank);
    if (a - 1 >= 0xfffffffeu) return 0;   // null or -1
    for (SoundBank* b = g_sound_banks; b; b = b->next)
        if (b == bank) return 1;
    return 0;
}

// @gow1 003d6c98 @gow2 00440f68
s32 is_block_loaded(const void* block) {
    u32 a = addr_of(block);
    if (a - 1 >= 0xfffffffeu) return 0;
    for (SFXBlock* b = g_blocks2; b; b = b->next)
        if (b == block) return 1;
    return 0;
}

// compares the 8-character name as two words
// @gow1 003d6cf8 @gow2 00440fc8
SFXBlock* find_block_by_name8(const char name[8]) {
    for (SFXBlock* b = g_blocks2; b; b = b->next) {
        if (!(u32(b->flags) & kBlockHasNames)) continue;
        if (std::memcmp(b->names->name, name, 4) != 0) continue;
        if (std::memcmp(b->names->name + 4, name + 4, 4) == 0) return b;
    }
    return nullptr;
}

// @gow1 003d6d70 @gow2 00441040
SFXBlock* find_block_by_id(u32 bank_id) {
    for (SFXBlock* b = g_blocks2; b; b = b->next)
        if (u32(b->bank_id) == bank_id) return b;
    return nullptr;
}

// @gow1 003d6dc0 @gow2 00441090
SFXBlock* find_bank_by_id(u32 bank_id) {
    for (SoundBank* b = g_sound_banks; b; b = b->next)
        if (u32(b->bank_id) == bank_id) return reinterpret_cast<SFXBlock*>(b);
    return find_block_by_id(bank_id);
}

// @gow1 003d6e10 @gow2 004410e0
SFXBlock* find_block_by_num(s8 num) {
    for (SFXBlock* b = g_blocks2; b; b = b->next)
        if (b->block_num == num) return b;
    return nullptr;
}

// @gow1 003d6e68 @gow2 00441138
SFXBlock* find_bank_by_num(s8 num) {
    for (SoundBank* b = g_sound_banks; b; b = b->next)
        if (b->bank_num == num) return reinterpret_cast<SFXBlock*>(b);
    return find_block_by_num(num);
}

// @gow1 003d6ec0 @gow2 00441190
MidiBlock* find_midi_block(u32 id) {
    for (MidiBlock* m = g_midi_blocks; m; m = m->next)
        if (u32(m->id) == id) return m;
    return nullptr;
}

// Appends without clearing m->next (the callers do).
// @gow1 003d6f00 @gow2 004411d0
void add_midi_block(MidiBlock* m) {
    if (!g_midi_blocks) {
        g_midi_blocks = m;
        return;
    }
    MidiBlock* l = g_midi_blocks;
    while (l->next) l = l->next;
    l->next = m;
}

// @gow1 003d6f38 @gow2 00441208
void default_mem_free(void*) {
    print("SCREAM: ERROR! You must call snd_RegisterMainMemAllocator to provide SCREAM memory allocation routines!\n");
}

// @gow1 003d6f60 @gow2 00441230
void* default_mem_alloc(u32, u32, u32) {
    print("SCREAM: ERROR! You must call snd_RegisterMainMemAllocator to provide SCREAM memory allocation routines!\n");
    return nullptr;
}

// @gow1 003d6f90 @gow2 00441260
void detach_midi(MidiBlock* m) {
    for (SoundBank* b = g_sound_banks; b; b = b->next) {
        for (s32 i = 0; i < s16(b->num_sounds); i++) {   // the count is read again every time
            BankSound* s = &b->sounds[i];
            if (u32(s32(s->type)) - 4 > 1 || s->midi.get() != m) continue;   // MIDI and AME sounds
            tick_lock();
            stop_sounds_of(addr_of(&b->sounds[i]), 1, 0);
            tick_unlock();
            s->midi = nullptr;
        }
    }
}

// The search for the previous block has no null check: m must be in the list (or be its head).
// @gow1 003d70b0 @gow2 00441380 @gow1 003d71f8 @gow2 004414c8
void unload_midi(MidiBlock* m) {
    if (g_unloading_multi_midi == 0) detach_midi(m);
    if (u32(m->data_id) == kMidiDIMM) {   // an MMID: unload its blocks first
        g_unloading_multi_midi = 1;
        for (s32 i = 0; i < m->num_blocks; i++) unload_midi(m->blocks()[i]);
        g_unloading_multi_midi = 0;
    }
    MidiBlock* head = g_midi_blocks;
    if (!head) return;
    if (head == m) {
        g_midi_blocks = m->next;
        return;
    }
    MidiBlock* prev = head;
    while (prev->next.get() != m) prev = prev->next;
    prev->next = m->next;
}

// @gow1 003d7200 @gow2 004414d0
void unload_all_midi() {
    for (MidiBlock* m = g_midi_blocks; m;) {   // the MMIDs first
        if (u32(m->data_id) != kMidiDIMM) {
            m = m->next;
            continue;
        }
        unload_midi(m);
        m = m->next;
    }
    while (g_midi_blocks) unload_midi(g_midi_blocks);
}

// @gow1 003d72b0 @gow2 00441580
void append_block(SFXBlock* b, bep<SFXBlock>* list) {
    tick_lock();
    b->next = nullptr;
    if (!*list) {
        *list = b;
        tick_unlock();
        return;
    }
    SFXBlock* l = *list;
    while (l->next) l = l->next;
    l->next = b;
    tick_unlock();
}

// @gow1 003d7348 @gow2 00441618
void add_block_812400(SFXBlock* b) { append_block(b, &g_812400); }

// @gow1 003d7350 @gow2 00441620
void add_block(SFXBlock* b) { append_block(b, &g_blocks2); }

// Turns the offsets of a loaded bank header into pointers and links it in.
// @gow1 003d7358 @gow2 00441628
s32 relocate_bank(SFXBlock* b) {
    u32 base = addr_of(b);
    if (u32(b->data_id) == kBlockSBv2) {
        auto* sb = reinterpret_cast<SoundBank*>(b);
        u32 tones = u32(sb->tones.addr);
        reloc(sb->sounds, base);
        sb->flags = u32(sb->flags) | kBlockRelocated;
        reloc(sb->programs, base);
        reloc(sb->tones, base);
        for (s32 i = 0; i < s16(sb->num_tones); i++) {   // the samples: offsets into the sample data
            be<u32>* vag = ptr<be<u32>>(base + tones + u32(i) * 0x18 + 0x10);
            *vag = u32(*vag) + u32(sb->vag_data);
        }
        BankProgram* p = sb->programs;
        for (s32 i = 0; i < s16(sb->num_programs); i++) reloc(p[i].tones, base);
        tick_lock();
        sb->next = nullptr;
        if (!g_sound_banks) {
            g_sound_banks = sb;
        } else {
            SoundBank* l = g_sound_banks;
            while (l->next) l = l->next;
            l->next = sb;
        }
        tick_unlock();
        return 0;
    }

    u32 sounds = u32(b->sounds.addr);
    u32 flags = b->flags;
    u32 grains = base + u32(b->_20);
    reloc(b->sounds, base);
    reloc(b->grain_data, base);
    b->_20 = grains;
    b->flags = flags | kBlockRelocated;
    Grain* g = ptr<Grain>(grains);
    for (s32 i = 0; i < s16(b->num_grains); i++, g++) {
        if (g->type != kGrainTone && g->type != kGrainStream) continue;   // types 1 and 45 hold a Tone
        be<u32>* vag = ptr<be<u32>>(addr_of(b->grain_data.get()) + grain_data_offset(g) + 0x10);
        *vag = u32(*vag) + u32(b->vag_data);
    }
    for (s32 i = 0; i < s16(b->num_sounds); i++) {
        SFX* s = ptr<SFX>(base + sounds + u32(i) * 12);
        s->grains.addr = grains + u32(s->grains.addr);
        s->flags = u16(s->flags) & ~0x4000;   // not played yet
        grains = u32(b->_20);
    }
    if (flags & kBlockHasNames) {
        reloc(b->names, base);
        BlockNames* n = b->names;
        u32 nb = addr_of(n);
        reloc(n->sounds, nb);
        reloc(n->vag_exports, nb);
        reloc(n->vag_names, nb);
        reloc(n->vag_imports, nb);
    }
    if (flags & kBlockHasUserData) reloc(b->user_data, base);
    add_block(b);
    return 0;
}

// @gow1 003d7690 @gow2 00441960
s32 relocate_midi(MidiBlock* m) {
    u32 base = addr_of(m);
    u32 id = m->data_id;
    if (id == kMidiAME || id == kMidiEMA) {
        m->bank = addr_of(find_bank_by_id(m->bank_id));
        if (u32(m->bank) == 0) report_error(0x5b, m->bank_id, 0, 0, 0);
        reloc(m->data, base);
        m->parent = nullptr;
        reloc(m->ame_data[0], base);
        reloc(m->ame_data[1], base);
        m->next = nullptr;
        add_midi_block(m);
        return 1;
    }
    if (id == kMidiMID || id == kMidiDIM) {
        m->bank = addr_of(find_bank_by_id(m->bank_id));
        if (u32(m->bank) == 0) report_error(0x5b, m->bank_id, 0, 0, 0);
        m->parent = nullptr;
        reloc(m->data, base);
        m->next = nullptr;
        add_midi_block(m);
        return 1;
    }
    if (id == kMidiMMID || id == kMidiDIMM) {
        m->next = nullptr;
        if (s16(m->version) < 2) return 0;
        add_midi_block(m);
        for (s32 i = 0; i < m->num_blocks; i++) {
            MidiBlock* sub = ptr<MidiBlock>(base + u32(m->blocks()[i].addr));
            m->blocks()[i] = sub;
            relocate_midi(sub);
            sub->parent = m;
        }
    }
    return 1;   // other ids too
}

// Links every sound of the SoundBanks to its bank and its MIDI block.
// @gow1 003d78c8 @gow2 00441b98
void resolve_banks() {
    for (SoundBank* b = g_sound_banks; b; b = b->next) {
        for (s32 i = 0; i < s16(b->num_sounds); i++) {
            BankSound* s = &b->sounds[i];
            s->bank = b;
            if (u32(s32(s->type)) - 4 > 1) continue;
            s->midi = find_midi_block(s->midi_id);
            if (!s->midi) report_error(0x5a, s->midi_id, 0, 0, 0);
        }
        b->flags = u32(b->flags) | kBlockResolved;
    }
    for (SFXBlock* b = g_blocks2; b; b = b->next) b->flags = u32(b->flags) | kBlockResolved;
}

// @gow1 003d7a00 @gow2 00441cd0
MidiBlock* relocate_midi_chunk(u8* chunk) {
    MidiBlock* m = ptr<MidiBlock>(addr_of(chunk) + u32(*reinterpret_cast<be<u32>*>(chunk + 8)));
    if (relocate_midi(m) == 0) {
        report_error(0x79, 0, 0, 0, 0);
        m = nullptr;
        g_load_error = 0x107;
    }
    return m;
}

// @gow1 003d7a78 @gow2 00441d48
SFXBlock* setup_bank_file(u8* file) {
    auto* f = reinterpret_cast<be<u32>*>(file);
    u32 base = addr_of(file);
    if (u32(f[0]) != 1 && u32(f[0]) != 3) {
        report_error(0x54, 0, 0, 0, 0);
        g_load_error = 0x107;
        return nullptr;
    }
    SFXBlock* b = ptr<SFXBlock>(base + u32(f[2]));
    if (u32(b->flags) & kBlockRelocated) {   // loaded before: only link it in again
        add_block(b);
        return b;
    }
    b->flags = u32(b->flags) | kBlockUserMemory;
    if (u32(b->data_id) == kBlockSBv2) reinterpret_cast<SoundBank*>(b)->vag_data = base + u32(f[4]);
    else b->vag_data = base + u32(f[4]);
    relocate_bank(b);
    if (u32(f[1]) == 3) {
        b->flags = u32(b->flags) | kBlockHasMidi;
        relocate_midi_chunk(file + u32(f[6]));
    } else {
        b->flags = u32(b->flags) & ~kBlockHasMidi;
    }
    return b;
}

// @gow1 003d7bc0 @gow2 00441e90
SFXBlock* load_bank_from_memory(u8* file) {
    g_load_error = 0;
    SFXBlock* b = setup_bank_file(file);
    if (!b) return nullptr;
    call_bank_event(b, 1);
    return b;
}

// @gow1 003d7c50 @gow2 00441f20
void remove_block(SFXBlock* b, bep<SFXBlock>* list) {
    SFXBlock* l = *list;
    if (!b || !l) return;
    if (l == b) {
        stop_block_sounds(l, 1);
        tick_lock();
        *list = l->next;
    } else {
        SFXBlock* prev;
        do {
            prev = l;
            l = l->next;
            if (!l) return;
        } while (l != b);
        stop_block_sounds(b, 1);
        tick_lock();
        prev->next = b->next;
    }
    tick_unlock();
}

// @gow1 003d7d38 @gow2 00442008
void remove_block_812400(SFXBlock* b) { remove_block(b, &g_812400); }

// @gow1 003d7d40 @gow2 00442010
void remove_block2(SFXBlock* b) { remove_block(b, &g_blocks2); }

// @gow1 003d7d48 @gow2 00442018
void remove_bank(SFXBlock* bank) {
    if (u32(bank->data_id) == kBlockSBlk) {
        remove_block2(bank);
        return;
    }
    auto* b = reinterpret_cast<SoundBank*>(bank);
    SoundBank* l = g_sound_banks;
    if (!l) return;
    if (l == b) {
        stop_block_sounds(reinterpret_cast<SFXBlock*>(l), 1);
        kill_voices_of(l, 1);
        tick_lock();
        g_sound_banks = l->next;
    } else {
        SoundBank* prev;
        do {
            prev = l;
            l = l->next;
            if (!l) return;
        } while (l != b);
        stop_block_sounds(bank, 1);
        kill_voices_of(b, 1);
        tick_lock();
        prev->next = b->next;
    }
    tick_unlock();
}

// @gow1 003d7e90 @gow2 00442160
void unload_block(SFXBlock* b) {
    if (!is_block_loaded(b)) {
        report_error(0x16, 0, 0, 0, 0);
        return;
    }
    call_bank_event(b, 0);
    tick_lock();
    remove_block2(b);
    if (u32(b->flags) & kBlockUserMemory) {
        tick_unlock();
        return;
    }
    // the file was loaded by read_bank_file: its header word 0 is 3
    u32 a = addr_of(b) - u32(s32(s16(b->header_offset)));
    if (u32(*ptr<be<u32>>(a)) != 3) {
        a &= ~0xfu;
        if (u32(*ptr<be<u32>>(a)) != 3) print("Crap... can't find start of bank in memory\n");
    }
    tick_unlock();
    synth_wait_idle();
    g_mem_free(ptr<void>(a));
}

// @gow1 003d8010 @gow2 004422e0
void unload_bank(SFXBlock* b) {
    s32 err = 0x14;
    if (addr_of(b) - 1 <= 0xfffffffdu) {   // not null or -1
        if (u32(b->data_id) == kBlockSBlk) {
            unload_block(b);
            return;
        }
        if (is_sound_bank_loaded(b)) {
            call_bank_event(b, 0);
            tick_lock();
            if (u32(b->flags) & kBlockHasMidi) {
                // the bank header sits at 0x20 in its file; the MIDI chunk is the file's third chunk
                u8* file = reinterpret_cast<u8*>(b) - 0x20;
                u8* chunk = file + u32(*reinterpret_cast<be<u32>*>(file + 0x18));
                unload_midi(ptr<MidiBlock>(addr_of(chunk) + u32(*reinterpret_cast<be<u32>*>(chunk + 8))));
            }
            remove_bank(b);
            if (!(u32(b->flags) & kBlockUserMemory)) {
                s16 off = b->header_offset;
                tick_unlock();
                synth_wait_idle();
                tick_lock();
                g_mem_free(ptr<void>(addr_of(b) - u32(s32(off))));
            }
            tick_unlock();
            return;
        }
        err = 0x15;
    }
    report_error(err, 0, 0, 0, 0);
}

// @gow1 003d81e0 @gow2 004424b0
void unload_all_banks() {
    while (g_sound_banks) unload_bank(reinterpret_cast<SFXBlock*>(g_sound_banks.get()));
    while (g_blocks2) unload_block(g_blocks2);
}

// @gow1 003d8250 @gow2 00442520
s32 bank_file_read(void* buf, u32 size) {
    s32 n = 0;
    if (g_bank_fd >= 0) {
        n = file_read(g_bank_fd, buf, size);
        if (u32(n) != size) g_load_error = 0x101;
    }
    return n;
}

// @gow1 003d82c0 @gow2 00442590
void mark_chunk_base() {
    if (g_bank_fd >= 0) g_file_chunk_base = u32(file_seek(g_bank_fd, 0, 1));
}

// @gow1 003d8308 @gow2 004425d8
s32 bank_file_seek(s32 offset, s32 from_chunk) {
    if (g_bank_fd < 0) return 0;
    u32 base = from_chunk == 0 ? u32(g_file_base) : u32(g_file_chunk_base);
    file_seek(g_bank_fd, s32(u32(offset) + base), 0);
    return file_seek(g_bank_fd, 0, 1);
}

// Reads a MIDI chunk at the current position of the open file.
// @gow1 003d8398 @gow2 00442668
MidiBlock* read_midi_chunk() {
    be<u32> h[4];
    mark_chunk_base();
    if (bank_file_read(h, 0x10) != 0x10) return nullptr;
    bank_file_seek(s32(u32(h[2])), 1);
    u32 size = h[3];
    void* buf = g_mem_alloc(size, 3, 0);
    if (!buf) {
        report_error(0x17, size, 0, 0, 0);
        g_load_error = 0x102;
        return nullptr;
    }
    if (u32(bank_file_read(buf, size)) != size) {
        g_mem_free(buf);
        return nullptr;
    }
    if (relocate_midi(static_cast<MidiBlock*>(buf)) == 0) {
        g_mem_free(buf);
        report_error(0x79, 0, 0, 0, 0);
        g_load_error = 0x107;
        return nullptr;
    }
    return static_cast<MidiBlock*>(buf);
}

// The size of the file: the end of the chunk with the largest offset.
// @gow1 003d8518 @gow2 004427e8
u32 bank_file_size() {
    if (g_bank_fd < 0) return 0;
    struct {
        be<u32> version;
        be<s32> num_chunks;
        be<u32> chunk[3][2];   // offset, size (more than 3 chunks would read past the header)
    } h;
    bank_file_seek(0, 0);
    if (bank_file_read(&h, 0x20) != 0x20) return 0;
    if (u32(h.version) - 1 > 2) {
        print("ERROR: invalid bnk format; was it exported for a different platform?\n");
        return 0;
    }
    s32 best = 0;
    for (s32 i = 1; i < s32(h.num_chunks); i++)
        if (u32(h.chunk[best][0]) < u32(h.chunk[i][0])) best = i;
    u32 end = u32(h.chunk[best][0]) + u32(h.chunk[best][1]);
    bank_file_seek(0, 0);
    return end;
}

// setup_bank_file returning null (a bad header) is not checked: the stores below then write near 0.
// @gow1 003d8650 @gow2 00442920
SFXBlock* read_bank_file() {
    u32 size = bank_file_size();
    if (size == 0) return nullptr;
    u8* buf = static_cast<u8*>(g_mem_alloc(size, 0xb, 0));
    if (!buf) {
        report_error(0xe, g_load_error, 0, 0, 0);
        return nullptr;
    }
    if (u32(bank_file_read(buf, size)) != size) {
        g_mem_free(buf);
        report_error(0xf, g_load_error, 0, 0, 0);
        return nullptr;
    }
    SFXBlock* b = setup_bank_file(buf);
    b->header_offset = s16(addr_of(b) - addr_of(buf));
    b->flags = u32(b->flags) & ~kBlockUserMemory;   // SCREAM owns this memory
    return b;
}

// @gow1 003d87e0 @gow2 00442ab0
void close_bank_file() {
    if (g_bank_fd >= 0) {
        cellFsClose(g_bank_fd);
        g_bank_fd = -1;
    }
}

// @gow1 003d8828 @gow2 00442af8
s32 open_bank_file(const char* path, s32 offset) {
    s32 fd = file_open(path, 0);
    g_bank_fd = fd;
    if (fd < 0) return 0;
    g_file_base = u32(offset);
    file_seek(fd, offset, 0);
    return 1;
}

// @gow1 003d88a0 @gow2 00442b70
MidiBlock* load_midi_file(const char* path, s32 offset) {
    if (!open_bank_file(path, offset)) return nullptr;
    MidiBlock* m = read_midi_chunk();
    close_bank_file();
    return m;
}

// @gow1 003d88e8 @gow2 00442bb8
SFXBlock* load_bank_file(const char* path, s32 offset) {
    if (!open_bank_file(path, offset)) {
        g_load_error = 0x100;
        return nullptr;
    }
    g_load_error = 0;
    SFXBlock* b = read_bank_file();
    close_bank_file();
    if (!b) return nullptr;
    call_bank_event(b, 1);
    return b;
}

// @gow1 00531e64 @gow2 0056d114
fnp<void*(u32 size, u32 use, u32 flags)> g_mem_alloc = default_mem_alloc;
// @gow1 00531e68 @gow2 0056d118
fnp<void(void* p)> g_mem_free = default_mem_free;

}  // namespace gowc::snd
