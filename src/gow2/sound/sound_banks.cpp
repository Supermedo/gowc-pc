// SuperMedo God of War Collection PC - decompiled GOW2: finishing sound bank loads between level file pumps (GOW1:
// src/gow1/engine/sound_bank_loader.cpp sound_banks_service 0x1b47d4). GOW2's bank load keeps its link at +8 and
// its fields 4 bytes further on; a bank SCREAM reports loaded with no handle (slot word 0) is done at once, and a
// finished bank moves to its server's level list (owner +0x44, then +0x1e4).
#include <cstdio>
#include <cstring>

#include "engine/engine/sound_bank_load.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/object.h"
#include "gow1/scream/plugin.h"
#include "gow1/sound/sound_init.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::u8 g_00821cd4[0x180];          // the sound settings (GOW1 0x6cfe0c): +0xa8 the pending list, +0x178 a word,
                                            // +0x17c the sound globals object
extern gowc::be<gowc::s32> g_0056ba4c[2];   // [1]: the entry being resolved, -1 none (GOW1 0x52b5e4)
extern const gowc::be<gowc::s32> g_0056b8b8[];   // per sound mode: the record kind's bit (+4) it needs, -1 any
}

namespace gowc::engine {

ObjHdr* c26_record_load2(ObjClass*, void* rec, void* payload);   // 0x2a70cc the emitter servers' own slot 0x28 (src/gow2/engine/c26_record2.cpp)

namespace {

struct ListLink2 {
    bep<ListLink2> next;
    bep<ListLink2> prev;
};

struct SoundBankLoad2 {
    u8 _00[8];
    ListLink2 link;          // 0x08
    u8 _10[0x18];
    be<s32> bank;            // 0x28 SCREAM bank handle (low 4 bits: the slot)
    be<s32> count;           // 0x2c
    bep<SoundEntry> entries; // 0x30
    bep<u8> owner;           // 0x34 its server: +0x44 -> a level block whose list is at +0x1e4
    be<u32> state;           // 0x38 2 waiting for SCREAM, 3 resolving, 4 loaded, 5 loaded without entries
};
GOWC_OFFSET(SoundBankLoad2, state, 0x38);

SoundBankLoad2* from_link(ListLink2* l) {
    return l ? reinterpret_cast<SoundBankLoad2*>(reinterpret_cast<u8*>(l) - 8) : nullptr;
}

// the bank leaves the pending list for its server's level list
void bank_move_to_owner(SoundBankLoad2* b) {
    ListLink2* l = &b->link;
    l->prev->next = l->next;
    l->next->prev = l->prev;
    l->next = nullptr;
    l->prev = nullptr;
    auto* list = reinterpret_cast<ListLink2*>(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(b->owner.get() + 0x44))) + 0x1e4);
    l->next = list;
    ListLink2* tail = list->prev;
    list->prev = l;
    l->prev = tail;
    tail->next = l;
}

// the bank load's table (GOW2 0x516f58: dtor, delete; over the base 0x516f68)
struct SoundObjVt2 {
    void (*dtor)(void*);
    void (*destroy)(void*);
};

// a sound object's end: SCREAM lets its handle (+0x28) go (SMPD `op`): a bank's when it has one (non-zero), a
// stream's when it is one (not negative). The table word then names the plain base (0x516f68) in the original,
// which nothing calls through here, so it is left.
void sound_obj_release2(void* o, u32 op, bool stream) {
    const s32 h = *reinterpret_cast<be<s32>*>(static_cast<u8*>(o) + 0x28);
    if (stream ? h >= 0 : h != 0) snd::plugin_call5(0x534d5044, op, u32(h), 0, 0, 0, 0);
}

// @gow2 002a85c0 @gow2 002a86cc  the bank load's dtor: SCREAM unloads the bank (SMPD 0xe)
void sound_bank_dtor2(void* o) { sound_obj_release2(o, 0xe, false); }

// @gow2 002a8754  the bank load's delete: the dtor, then freed
void sound_bank_delete2(void* o) {
    sound_bank_dtor2(o);
    mem::free_checked(o);
}

// @gow2 002a8804 @gow2 002a8870  the stream's dtor: SCREAM drops the stream (SMPD 4)
void sound_stream_dtor2(void* o) { sound_obj_release2(o, 4, true); }

// @gow2 002a8648  the stream's delete: the dtor, then freed
void sound_stream_delete2(void* o) {
    sound_stream_dtor2(o);
    mem::free_checked(o);
}

const SoundObjVt2 g_sound_bank_vt2 = {sound_bank_dtor2, sound_bank_delete2};

ListLink2* pending2() { return reinterpret_cast<ListLink2*>(g_00821cd4 + 0xa8); }

void list_add_tail2(ListLink2* list, ListLink2* l) {
    ListLink2* tail = list->prev;
    l->next = list;
    list->prev = l;
    l->prev = tail;
    tail->next = l;
}

// @gow2 002a7748  GOW1 bank_load_started 0x1b3774: SCREAM's answer; a bank loaded at once moves to its server's
// level list
void bank_load_started2(s32 handle, SoundBankLoad2* b) {
    b->bank = handle;
    if (handle != 0) {
        b->state = 2;
        return;
    }
    bank_move_to_owner(b);
    bank_load_done();
    b->state = 5;
    *reinterpret_cast<be<u32>*>(g_00821cd4 + 0x178) = u32(handle);
}

const SoundObjVt2 g_sound_stream_vt2 = {sound_stream_dtor2, sound_stream_delete2};   // GOW2 0x516f48

// @gow2 002a9ad0 @gow2 002a90e0  GOW1 stream_construct 0x1b575c: a streamed sound (0x2c bytes: table, header kind 4, link +8,
// name +0x10, handle +0x28); SCREAM takes it (SMPD 3), and its answer (@gow2 002a7740) is the handle
void stream_construct2(u8* s, const RecordHeader* rec, const void* data) {
    *reinterpret_cast<be<u32>*>(s) = addr_of(&g_sound_stream_vt2);
    *reinterpret_cast<be<u32>*>(s + 4) = (4u << 16) | 0x15;
    auto* link = reinterpret_cast<ListLink2*>(s + 8);
    link->next = nullptr;
    link->prev = nullptr;
    std::strcpy(reinterpret_cast<char*>(s + 0x10), rec->name);
    auto& handle = *reinterpret_cast<be<s32>*>(s + 0x28);
    handle = -1;
    handle = snd::plugin_call5(0x534d5044, 3, addr_of(s), addr_of(data), u32(rec->size), 0, 0);
    bank_load_done();
}

// @gow2 002a8b68 @gow2 002a741c  GOW1 bank_load_construct 0x1b454c: "SB_<name>" and each sound's name registered in the current
// frame, then SCREAM loads the bank (SMPD 0xd). GOW2's objects have a table at +0, the header (kind << 16 | 0x15)
// at +4 and the rest 4 bytes on
void bank_load_construct2(SoundBankLoad2* b, const char* name, BankFile* f, u8* owner, s32 size) {
    auto* raw = reinterpret_cast<u8*>(b);
    *reinterpret_cast<be<u32>*>(raw) = addr_of(&g_sound_bank_vt2);
    *reinterpret_cast<be<u32>*>(raw + 4) = 0x15u;
    b->link.next = nullptr;
    b->link.prev = nullptr;
    b->owner = owner;
    b->count = 0;
    b->entries = nullptr;
    b->bank = 0;
    if (std::strncmp(name, "SBK_", 4) == 0) name += 4;
    char n[0x18];
    std::strncpy(n, name, 0x18);
    n[0x17] = 0;
    std::memcpy(raw + 0x10, n, 0x18);
    char reg[0x108];
    std::snprintf(reg, sizeof reg, "SB_%s", name);
    frame_register(current_frame(), reg, addr_of(b));
    const u32 count = u32(f->count);
    b->count = s32(count);
    auto* e = static_cast<SoundEntry*>(mem::alloc(count * sizeof(SoundEntry)));
    for (u32 i = 0; i < count; ++i) {
        e[i].header = (1u << 16) | 0x15;
        e[i].sound = 0;
    }
    b->entries = e;
    b->bank = 0;
    for (s32 i = 0; i < s32(f->count); ++i) {
        SoundEntry* x = &b->entries[i];
        x->sound = 0;
        x->sound = (u32(f->sounds[i].index) & 0x7ff) << 5;
        frame_register(current_frame(), f->sounds[i].name, addr_of(x));
    }
    auto* data = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(g_00821cd4)));
    u8* bank = data + 8 + u32(reinterpret_cast<BankFile*>(data)->count) * sizeof(BankFileSound);
    list_add_tail2(pending2(), &b->link);
    b->state = 1;
    *reinterpret_cast<be<u32>*>(g_00821cd4 + 0x178) = addr_of(bank);
    struct {
        char name[0x14];
        be<u32> data;
        be<u32> size;
    } req;
    std::strncpy(req.name, reinterpret_cast<const char*>(raw + 0x10), sizeof req.name);
    req.data = addr_of(bank);
    req.size = u32(size);
    bank_load_started2(snd::plugin_call(0x534d5044, 0xd, 0x1c, addr_of(&req)), b);
}

}  // namespace

// @gow2 002a8e34 @gow2 002a90dc
void sound_banks_service2() {
    auto* head = reinterpret_cast<ListLink2*>(g_00821cd4 + 0xa8);
    auto& word_178 = *reinterpret_cast<be<u32>*>(g_00821cd4 + 0x178);
    be<s32>& resolving = g_0056ba4c[1];
    SoundBankLoad2* b = from_link(head->next);
    while (!b || &b->link != head) {   // (a null link is read through, as on the PS3)
        SoundBankLoad2* next = from_link(b->link.next);
        if (u32(b->state) == 2) {
            const u32 slot = u32(b->bank) & 0xf;
            // SMPD's mirrored state: its bank slots (0x24 bytes from +0xf4): +0 the handle, +0x20 flags
            u8* s = sound::g_smpd_shared.state_ptr.get() + 0xf4 + slot * 0x24;
            if (u32(*reinterpret_cast<be<u32>*>(s + 0x20)) & 0x40000) {
                if (u32(*reinterpret_cast<be<u32>*>(s)) != 0) {
                    b->state = 3;
                    resolving = 0;
                } else {
                    bank_load_done();
                    bank_move_to_owner(b);
                    b->state = 5;
                    resolving = -1;
                    word_178 = 0;
                }
            }
        } else if (u32(b->state) == 3) {
            bool more = false;
            for (s32 i = 0; s32(resolving) < s32(b->count); ++i) {
                SoundEntry* e = &b->entries[s32(resolving)];
                const s32 h = snd::plugin_call5(0x534d5044, 0x13, u32(s32(b->bank)), (u32(e->sound) >> 5) & 0x7ff,
                                                0, 0, 0);
                entry_set_handle(u32(h), e);
                resolving = s32(resolving) + 1;
                if (i == 7) {
                    more = true;   // the rest on the next call
                    break;
                }
            }
            if (!more) {
                bank_load_done();
                bank_move_to_owner(b);
                word_178 = 0;
                b->state = 4;
                resolving = -1;
            }
        }
        b = next;
    }
}


// @gow2 002a9b9c  the first emitter server's slot 0x28 (GOW1 sound_server_load 0x1b5818): kinds with sound-mode
// bits (4..) load only when the mode's bit is set (mode -1: any); a bank (kind 0 or 3) or a stream (kind 4); the
// other records are the emitter servers' own (0x2a70cc). A record in a buffer of its own keeps it while SCREAM reads
ObjHdr* sound_server_load2(ObjClass* c, void* record, void* data) {
    auto* rec = static_cast<RecordHeader*>(record);
    auto* f = static_cast<BankFile*>(data);
    const u32 kind = (u32(*static_cast<const be<u32>*>(data)) >> 16) & 0xfff;
    const s32 bit = s32(g_0056b8b8[u32(::gowc::sound::g_smpd_shared.callback)]);
    if ((kind & 0xff0) && bit >= 0 && !((kind >> (bit + 4)) & 1)) return nullptr;
    switch (kind & 0xf) {
    case 0:
    case 3: {
        if (u16(rec->flags) & kRecordOwnBuffer) rec->flags = u16(u16(rec->flags) | kRecordHeld);
        bank_file_swap(f);
        bank_load_begin(f, 0);
        const s32 size = s32(u32(rec->size));
        auto* b = static_cast<SoundBankLoad2*>(mem::alloc(0x3c));
        bank_load_construct2(b, rec->name, f, reinterpret_cast<u8*>(c), size);
        return reinterpret_cast<ObjHdr*>(b);
    }
    case 4: {
        if (u16(rec->flags) & kRecordOwnBuffer) rec->flags = u16(u16(rec->flags) | kRecordHeld);
        bank_file_swap(f);
        bank_load_begin(f, 0);
        auto* s = static_cast<u8*>(mem::alloc(0x2c));
        stream_construct2(s, rec, data);
        auto* link = reinterpret_cast<ListLink2*>(s ? s + 8 : nullptr);
        list_add_tail2(reinterpret_cast<ListLink2*>(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x44))) + 0x1e4), link);
        return reinterpret_cast<ObjHdr*>(s);
    }
    default:
        return c26_record_load2(c, record, data);
    }
}

}  // namespace gowc::engine

namespace gowc::engine {
void* find_named2(const char* name, u8* level);   // 0x23301c (src/gow2/engine/named_find.cpp)
bool named_exists2(const char* name, u8* level);  // 0x232fd0
}

namespace gowc::snd {

// @gow2 002a6404 @gow2 002a63d0  an empty sound globals object (0x28 bytes)
void sound_globals_construct(u8* o) {
    auto w = [o](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(o + off); };
    w(0x24) = 0;
    *reinterpret_cast<be<u16>*>(o + 0x14) = 0;
    w(0) = 0;
    w(4) = 0;
    w(8) = 0;
    w(0xc) = 0;
    w(0x10) = 0;
    w(0x18) = 0;
    w(0x1c) = 0;
    w(0x20) = 0;
}

// @gow2 002a7808  the sound globals: the named object when there is one, else an empty one
void sound_globals_set(const char* name) {
    auto& globals = *reinterpret_cast<be<u32>*>(g_00821cd4 + 0x17c);
    if (name && engine::named_exists2(name, nullptr)) {
        globals = addr_of(engine::find_named2(name, nullptr));
        return;
    }
    auto* o = static_cast<u8*>(mem::alloc(0x28));
    sound_globals_construct(o);
    globals = addr_of(o);
}

// @gow2 002a676c  the music player's sixteen volumes copied into the sound settings (+8; GOW1 music_frame copies them
// to 0x6cfe0c + 0x40 itself)
void music_volumes_set2(const be<f32>* volumes) { std::memcpy(g_00821cd4 + 8, volumes, 0x40); }

// @gow2 002a7b90  (GOW1 sound_groups_fade 0x1b40fc, which also fades the other groups the other way) the groups of
// `mask` fade in (in != 0) or out (in == 0); a group whose fade-in had finished starts its fade-out over at once (SMPD
// 0x10 told, its "faded" bit cleared). The fades: the settings' +0xc4, {state, t, duration} each; the times at 0x4be660
void sound_groups_fade2(s32 in, u32 mask) {
    static constexpr f32 kGroupFadeTime[15] = {0.5f, 0.5f, 0.03f, 0.5f, 0.5f, 0.5f, 0.5f, 0.03f,
                                               0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
    u32 restarted = 0;
    for (u32 i = 0; i < 15; ++i) {
        const u32 bit = 1u << i;
        if (!(mask & bit)) continue;
        const f32 t = kGroupFadeTime[i];
        auto* f = reinterpret_cast<be<u32>*>(g_00821cd4 + 0xc4 + 0xc * i);
        auto* ft = reinterpret_cast<be<f32>*>(f);
        if (in != 0) {
            if (u32(f[0]) - 1 > 1) {   // not fading in or done
                ft[2] = t;
                f[0] = 1;
            }
        } else if (u32(f[0]) == 1) {
            f[0] = 3;
        } else if (u32(f[0]) == 2) {
            restarted |= bit;
            ft[1] = t;
            f[0] = 3;
            ft[2] = t;
        }
    }
    if (restarted == 0) return;
    plugin_call5(0x534d5044, 0x10, 0, restarted, 0, 0, 0);
    auto& faded = *reinterpret_cast<be<u32>*>(g_00821cd4 + 0xa4);
    faded = u32(faded) & ~restarted;
}

// @gow2 002a6750  GOW1 sound_groups_faded 0x1b2a04: the groups of `mask` whose fade finished (the settings' +0xa4)
s32 sound_groups_faded2(u32 mask) { return s32(mask & u32(*reinterpret_cast<const be<u32>*>(g_00821cd4 + 0xa4))); }

}  // namespace gowc::snd
