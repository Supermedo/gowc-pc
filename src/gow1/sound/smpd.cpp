// SuperMedo God of War Collection PC - decompiled GOW1: "SMPD", the game's SCREAM plugin (0x1d942c..0x1dcd94):
// the game's sound requests (streams, bank loads, VAG banks) go through its 35 functions, and it mirrors its
// state into the two buffers of SmpdShared (sound_init.cpp).
//
// SMPD keeps four pools of objects, each with a 3-slot vtable (update / pause / stop) and an id at +4:
//   kind 0  request (8): one per SCREAM voice the game started with function 10; its id is that voice's
//           handle and it lists the ids of the SMPD objects the voice's Plugin grains made
//   kind 1  stream (6):  a disc stream (/wad/_Sound/dvd_streams/NAME.VAG|VPK or NAME.wad_ps3), shared by
//           every request that plays the same name (users), with fades and averaged parameters
//   kind 2  loader (2):  a VAG bank entry played from memory (a bank held with function 3)
//   kind 3  item (4):    a value the game reads back in the mirrored state (+0x514)
// Ids are kind << 28 | serial << 8 | index (index < 256).
#include "gowc/game.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/assets/c_ctype.h"
#include "gow1/mem/heap.h"
#include "gow1/scream/bank.h"
#include "gow1/scream/handler.h"
#include "gow1/scream/play.h"
#include "gow1/scream/scream.h"
#include "gow1/scream/sound_api.h"
#include "gow1/scream/stream.h"
#include "gow1/scream/system.h"
#include "gow1/sound/sound_init.h"
#include "gowc/arena.h"
#include "sdk/libc.h"

namespace gowc::sound {

using snd::Plugin;

namespace {

// the class 24 voice's start / change request (8 words); the streams keep a copy of words 1..5 at +0x48
struct PlayRequest {
    be<u32> voice;             // 0x00 -1
    s8 regs[4];                // 0x04 the voice's grain registers
    be<s16> vol, vol_r;        // 0x08
    be<s16> pan, pan_r;        // 0x0c
    be<s16> pitch_mod;         // 0x10
    be<s16> pitch_bend;        // 0x12
    be<u32> dirty;             // 0x14 0xf000 regs, 0x800 vol/pan, 4 pitch bend, 2 pitch mod
    be<u32> handle;            // 0x18 bits 5-15 the sound, 16-27 the bank's serial, 28-31 the bank slot
    be<u32> mode;              // 0x1c bit 0, bit 1
};
GOWC_SIZE(PlayRequest, 0x20);

// ---- SMPD's objects: a vtable of three functions and an id, then each kind's fields
struct SmpdObject;
struct SmpdVt {
    u32 (*update)(SmpdObject*, const PlayRequest*);   // 0x00 the object's id (0: it ended)
    void (*pause)(SmpdObject*, s32 pause);            // 0x04
    void (*stop)(SmpdObject*);                        // 0x08
};
struct SmpdObject {
    bep<const SmpdVt> vt;      // 0x00
    be<u32> id;                // 0x04 0: free (a request: its voice's handle)
};
struct SmpdRequest : SmpdObject {     // 0x28, 8 of them
    be<u32> objs[8];           // 0x08 ids of the objects the voice made (0: none)
};
struct SmpdLoader : SmpdObject {      // 0x18, 2 of them
    be<u32> voice;             // 0x08 the stream started from the VAG bank
    be<s32> prio;              // 0x0c
    be<s32> sound_vol;         // 0x10
    be<s32> vol_base;          // 0x14
};
struct SmpdItem : SmpdObject {};      // 0x08, 4 of them
struct SmpdStream : SmpdObject {      // 0x98, 6 of them
    be<u32> _08;
    be<u32> handle;            // 0x0c the started (paused) stream
    be<u32> flags;             // 0x10 0xf type (0 wad, 1 VAG, else VPK; 3 two-track), 0x20 wad, 0x100 looping,
                               //      0x800 fx send on, 0x1000 held, 0x04000000, 0x08000000 open; 0: free
    be<s32> prio;              // 0x14
    be<u32> _18;
    be<u32> state;             // 0x1c 0xb idle, 1 playing
    be<u32> _20, _24;
    char name[0x18];           // 0x28 NAME.EXT upper case
    be<s32> _40;               // 0x40 -1
    be<u32> voice;             // 0x44 the stream's voice (= handle once playing)
    s8 regs[4];                // 0x48 } the last request's words 1..5 (or their averages)
    be<s16> vol[2];            // 0x4c }
    be<s16> pan[2];            // 0x50 }
    be<s16> pitch_mod;         // 0x54 }
    be<s16> pitch_bend;        // 0x56 }
    be<u32> dirty;             // 0x58 }
    be<s32> sound_vol;         // 0x5c
    be<s32> group;             // 0x60 SCREAM volume group (-1)
    be<s32> users;             // 0x64 requests playing it
    be<s32> frames;            // 0x68 requests summed since the last average
    be<s32> sum_vol[2];        // 0x6c
    be<s32> sum_pan[2];        // 0x74
    be<s32> sum_pm;            // 0x7c
    be<s32> sum_pb;            // 0x80
    be<u32> _84;               // 0x84 1 for type 3
    be<u32> fade_state;        // 0x88 0 none, 1 fade in, 2 full, 3 fade out, 4 stop
    be<s32> fade;              // 0x8c 0..0x10000
    be<u32> _90, _94;
};
static_assert(sizeof(SmpdRequest) == 0x28 && sizeof(SmpdLoader) == 0x18 && sizeof(SmpdStream) == 0x98);

enum : u32 { kKindRequest = 0, kKindStream = 1, kKindLoader = 2, kKindItem = 3 };

// the object pools (0x52b888): memory, element size, count
struct PoolDesc {
    bep<u8> items;
    be<u32> size;
    be<u32> count;
};
PoolDesc g_pools[4] = {{nullptr, 0x28, 8}, {nullptr, 0x98, 6}, {nullptr, 0x18, 2}, {nullptr, 8, 4}};   // @gow1 0052b888 @gow2 0056bb54

// SMPD's own state (0x6d18f8): the first 0x560 bytes are what gets mirrored to the game
struct VagBankSlot {
    be<u32> a;                 // 0x00 4: a stream's data held (2: being freed -> 3)
    bep<u8> b;                 // 0x04 that data (a copy on the BP heap): a VagBankHeader
    be<u32> c;                 // 0x08 its size
};
// a held VAG bank: a list of named entries, each at an offset into the data
struct VagBankEntry {
    char name[0x18];           // 0x00
    be<u32> offset;            // 0x18
};
struct VagBankHeader {
    be<u32> _00;
    be<s32> count;             // 0x04
    VagBankEntry entries[1];   // 0x08
};
GOWC_OFFSET(VagBankHeader, entries, 8);
// a bank loaded from memory (the game reads its flags in the mirrored state)
struct BankSlot {
    be<u32> bank;              // 0x00 SCREAM's SFXBlock (0: free)
    be<u32> _04, _08;
    bep<u8> data;              // 0x0c its copy, on the BP heap
    char name[0x10];           // 0x10
    be<u32> flags;             // 0x20 0x40000 loaded; bits 20-31 the load's serial
};
GOWC_SIZE(BankSlot, 0x24);
// what function 22 (GOW1) / function 32 (GOW2) stores for the game
#if GOWC_GAME == 1
struct ItemSlot {
    be<s32> count;             // 0x00 stores
    be<s32> vol;               // 0x04 the last update's volume
    be<u32> value;             // 0x08
    be<u32> id;                // 0x0c the item's id (0: stopped)
};
GOWC_SIZE(ItemSlot, 0x10);
#else
struct ItemSlot {              // GOW2: a named item (function 32, src/gow2/sound/smpd_items.inc)
    be<u32> id;                // 0x00 the item's id (0: free / stopped)
    char name[0x18];           // 0x04
    be<s32> vol;               // 0x1c the grain's vol_base, then the last update's volume
};
GOWC_SIZE(ItemSlot, 0x20);
#endif
struct SmpdState {
    be<u32> serial;            // 0x000
    VagBankSlot vag_banks[20]; // 0x004
    BankSlot banks[20];        // 0x0f4
    u8 _3c4[0x514 - 0x3c4];
    ItemSlot items[4];         // 0x514 (GOW2: 4 x 0x20)
    u8 _554[GOWC_PICK(0x55c - 0x554, 0x5bc - 0x594)];
    be<u32> serial_copy;       // 0x55c (GOW2 0x5bc: the mirrored block is 0x5c0 bytes)
    be<u32> id_serial;         // 0x560 bumped for every object id
    be<s32> pending_count;     // 0x564 requests queued for the frame
    struct { be<u32> a, b; } pending[0x40];   // 0x568 (a nonzero: request_add(a, b), else request_drop(b))
    be<u32> held_kinds;        // 0x768 bit per volume group: its streams are held
    u8 _76c[4];
    char name[0x40];           // 0x770 function 27's name
    bep<u8> state_out;         // 0x7b0 SmpdShared::state
#if GOWC_GAME == 2
    be<u32> collected[8];      // 0x814 GOW2 only: the play collection (GOW1's is g_collected)
#endif
    bep<u8> status_out;        // 0x7b4 SmpdShared::status
    u8 status[0x40];           // 0x7b8
};
GOWC_OFFSET(SmpdState, banks, 0xf4);
GOWC_OFFSET(SmpdState, items, 0x514);
GOWC_OFFSET(SmpdState, serial_copy, GOWC_PICK(0x55c, 0x5bc));
GOWC_OFFSET(SmpdState, pending_count, GOWC_PICK(0x564, 0x5c4));
GOWC_OFFSET(SmpdState, name, GOWC_PICK(0x770, 0x7d0));
GOWC_OFFSET(SmpdState, held_kinds, GOWC_PICK(0x768, 0x7c8));
GOWC_OFFSET(SmpdState, state_out, GOWC_PICK(0x7b0, 0x810));
GOWC_OFFSET(SmpdState, status_out, GOWC_PICK(0x7b4, 0x834));
GOWC_OFFSET(SmpdState, status, GOWC_PICK(0x7b8, 0x838));
SmpdState g_state;   // @gow1 006d18f8 @gow2 008234a0

// the play request's collection: while g_collect_count >= 0, the SMPD objects made during a play (the sound's
// Plugin grains, 0x1dc988 / 0x1dcaa4) are listed here instead of being queued
be<s32> g_collect_count = -1;    // @gow1 0052b8b8 @gow2 0056bb84
be<u32> g_play_mode_2;           // @gow1 006d20f4 @gow2 00823d1c the request's mode bit 1 (start the streams held)
be<u32> g_play_mode_1;           // @gow1 006d20f8 @gow2 00823d20 its bit 0
#if GOWC_GAME == 1
be<u32> g_collected[0x40];       // @gow1 006d20fc
be<u32>* collected() { return g_collected; }
#else
be<u32>* collected() { return g_state.collected; }   // GOW2 keeps the 8 ids in the state (+0x814)
#endif

// "%s.%s" extensions and stream paths
const char* const kVag = "VAG";   // 0x4854d8
const char* const kVpk = "VPK";   // 0x4854d0

// @gow1 001d9828 @gow2 002d26dc
u32 object_update(SmpdObject*, const PlayRequest*) { return 0; }
// @gow1 001d9830 @gow2 002d26e4
void object_pause(SmpdObject*, s32) {}
// @gow1 001d9834 @gow2 002d26e8
void object_stop(SmpdObject*) {}

u32 request_update(SmpdObject* o, const PlayRequest* r);
void request_pause(SmpdObject* o, s32 pause);
void request_stop(SmpdObject* o);
u32 item_update(SmpdObject* o, const PlayRequest* r);
void item_pause(SmpdObject* o, s32 pause);
void item_stop(SmpdObject* o);
u32 loader_update(SmpdObject* o, const PlayRequest* r);
void loader_pause(SmpdObject* o, s32 pause);
void loader_stop(SmpdObject* o);
u32 stream_update_thunk(SmpdObject* o, const PlayRequest* r);
void stream_pause(SmpdObject* o, s32 pause);
void stream_stop(SmpdObject* o);

const SmpdVt g_object_vt = {object_update, object_pause, object_stop};      // @gow1 004d7828 @gow2 00517f28
const SmpdVt g_request_vt = {request_update, request_pause, request_stop};  // @gow1 004d7810 @gow2 00517f10
const SmpdVt g_item_vt = {item_update, item_pause, item_stop};              // @gow1 004d77f8 @gow2 00517ef8
const SmpdVt g_loader_vt = {loader_update, loader_pause, loader_stop};      // @gow1 004d77e0 @gow2 00517ee0
const SmpdVt g_stream_vt = {stream_update_thunk, stream_pause, stream_stop};  // @gow1 004d77c8 @gow2 00517ec8

// ---- ids and pools

// @gow1 001d966c @gow2 002d2520  a new id for the object: kind << 28 | serial << 8 | index
u32 object_assign_id(SmpdObject* o, u32 kind, u32 index) {
    const u32 id = (kind & 0xf) << 28 | index | (u32(g_state.id_serial) & 0xffffff) << 8;
    o->id = id;
    g_state.id_serial = u32(g_state.id_serial) + 1;
    return id;
}

// @gow1 001d9698 @gow2 002d254c
u32 id_kind(u32 id) { return (id >> 28) & 7; }
// @gow1 001d96a0 @gow2 002d2554
u32 id_index(u32 id) { return u8(id); }

template <class T>
T* pool_at(u32 kind, s32 i) {
    return ptr<T>(addr_of(g_pools[kind].items.get()) + u32(i) * u32(g_pools[kind].size));
}
// @gow1 001d96a8 @gow2 002d255c
SmpdRequest* request_at(s32 i) { return pool_at<SmpdRequest>(kKindRequest, i); }
// @gow1 001d96c4 @gow2 002d2578
SmpdStream* stream_at(s32 i) { return pool_at<SmpdStream>(kKindStream, i); }
// @gow1 001d96e0 @gow2 002d2594
SmpdLoader* loader_at(s32 i) { return pool_at<SmpdLoader>(kKindLoader, i); }
// @gow1 001d96fc @gow2 002d25b0
SmpdItem* item_at(s32 i) { return pool_at<SmpdItem>(kKindItem, i); }

// @gow1 001d9718 @gow2 002d25cc  the live object with this id (requests: searched by their voice handle); a SCREAM
// handle (bit 31 set, type < 16) has kind 0 and finds its request
SmpdObject* object_find(u32 id) {
    if (id == 0) return nullptr;
    const u32 kind = id_kind(id);
    const PoolDesc& p = g_pools[kind];
    if (kind == kKindRequest) {
        u32 a = addr_of(p.items.get());
        for (s32 i = 0; i < 8; ++i, a += u32(p.size)) {
            auto* o = ptr<SmpdObject>(a);
            if (u32(o->id) == id) return o;
        }
        return nullptr;
    }
    auto* o = ptr<SmpdObject>(addr_of(p.items.get()) + id_index(id) * u32(p.size));
    return u32(o->id) == id ? o : nullptr;
}

// @gow1 001d97e4 @gow2 002d2698 @gow1 001d97f8 @gow2 002d26ac
void object_construct(SmpdObject* o) {
    o->id = 0;
    o->vt = &g_object_vt;
}
// @gow1 001d980c @gow2 002d26c0
void object_clear_id(SmpdObject* o) { o->id = 0; }
// @gow1 001d9818 @gow2 002d26cc
u32 object_id(const SmpdObject* o) { return o->id; }
// @gow1 001d9820 @gow2 002d26d4
u32 object_index(const SmpdObject* o) { return id_index(o->id); }

// @gow1 001d9b04 @gow2 002d29b8 @gow1 001d9a9c @gow2 002d2950
void request_construct(SmpdRequest* r) {
    object_construct(r);
    r->vt = &g_request_vt;
    for (be<u32>& w : r->objs) w = 0;
}

// @gow1 001d9ba0 @gow2 002d2a54 @gow1 001d9b6c @gow2 002d2a20
void item_construct(SmpdItem* i) {
    object_construct(i);
    i->vt = &g_item_vt;
}

// @gow1 001d9c7c @gow2 002d2b30 @gow1 001d9c34 @gow2 002d2ae8
void loader_construct(SmpdLoader* l) {
    object_construct(l);
    l->vol_base = 0;
    l->vt = &g_loader_vt;
    l->voice = 0;
    l->prio = 0;
    l->sound_vol = 0;
}

// @gow1 001da594 @gow2 002d3448 @gow1 001da694 @gow2 002d3548
void stream_reset(SmpdStream* s) {
    s->handle = 0;
    s->state = 0xb;
    s->_08 = 0;
    s->flags = 0;
    s->prio = 0;
    s->_18 = 0;
    s->_20 = 0;
    s->_24 = 0;
    s->name[0] = 0;
    s->_40 = -1;
    s->dirty = 0;
    s->voice = 0;
    std::memset(s->regs, 0, 4);
    s->vol[0] = 0;
    s->vol[1] = 0;
    s->pan[0] = 0;
    s->pan[1] = 0;
    s->pitch_mod = 0;
    s->pitch_bend = 0;
    s->_94 = 0;
    s->group = -1;
    s->sound_vol = 0;
    s->users = 0;
    s->frames = 0;
    s->sum_vol[0] = 0;
    s->sum_pan[0] = 0;
    s->sum_vol[1] = 0;
    s->sum_pan[1] = 0;
    s->sum_pm = 0;
    s->sum_pb = 0;
    s->_84 = 0;
    s->fade_state = 0;
    s->fade = 0;
    s->_90 = 0;
}

// @gow1 001da624 @gow2 002d34d8 @gow1 001da65c @gow2 002d3510
void stream_construct(SmpdStream* s) {
    object_construct(s);
    s->vt = &g_stream_vt;
    stream_reset(s);
}

// @gow1 001da698 @gow2 002d354c  the stream free again
void stream_release(SmpdStream* s) {
    object_clear_id(s);
    stream_reset(s);
}

// @gow1 001db22c @gow2 002d40e0  the pools (their sizes as built in: 8, 6, 2, 4)
s32 init_pools() {
    for (PoolDesc& p : g_pools) p.items = static_cast<u8*>(mem::alloc(u32(p.size) * u32(p.count)));
    for (u32 i = 0; i < 8; ++i) request_construct(reinterpret_cast<SmpdRequest*>(g_pools[0].items.get()) + i);
    for (u32 i = 0; i < 6; ++i) stream_construct(reinterpret_cast<SmpdStream*>(g_pools[1].items.get()) + i);
    for (u32 i = 0; i < 2; ++i) loader_construct(reinterpret_cast<SmpdLoader*>(g_pools[2].items.get()) + i);
    for (u32 i = 0; i < 4; ++i) item_construct(reinterpret_cast<SmpdItem*>(g_pools[3].items.get()) + i);
    return 0;
}

// @gow1 001d948c @gow2 002d2340
VagBankSlot* vag_bank(s32 i) { return &g_state.vag_banks[i]; }
// @gow1 001d94ac @gow2 002d2360
VagBankHeader* vag_bank_data(s32 i) { return reinterpret_cast<VagBankHeader*>(vag_bank(i)->b.get()); }
// @gow1 001d94d0 @gow2 002d2384
u32 vag_bank_addr(s32 i, u32 offset) { return offset + addr_of(vag_bank(i)->b.get()); }

// @gow1 001d95d0 @gow2 002d2484
s32 init_vag_banks() {
    for (s32 i = 0; i < 20; ++i) {
        VagBankSlot* s = vag_bank(i);
        s->c = 0;
        s->a = 0;
        s->b = 0;
    }
    return 0;
}

// @gow1 001db71c @gow2 002d4724
void publish_status() { std::memcpy(g_state.status_out.get(), g_state.status, 0x40); }

// @gow1 001db480 @gow2 002d4334
void publish_state() {
    g_state.serial = u32(g_state.serial) + 1;
    g_state.serial_copy = g_state.serial;
    std::memcpy(g_state.state_out.get(), &g_state, GOWC_PICK(0x560, 0x5c0));
}

// @gow1 001d9838 @gow2 002d26ec  a request for the frame (a nonzero: request_add(a, b), else request_drop(b))
void queue_pending(u32 a, u32 b) {
    const s32 i = g_state.pending_count;
    g_state.pending[i].b = b;
    g_state.pending[i].a = a;
    g_state.pending_count = i + 1;
}

// @gow1 001d9860 @gow2 002d2714  an object that ended: dropped from the requests at the next frame
void queue_drop(u32 id) { queue_pending(0, id); }

// @gow1 001d986c @gow2 002d2720  the object `id` listed under the voice's request (a free request taken for the voice when it
// has none; nothing when all 8 are in use or its list is full)
void request_add(u32 voice, u32 id) {
    auto* r = static_cast<SmpdRequest*>(object_find(voice));
    if (!r) {
        r = request_at(0);
        s32 n = 8;
        while (u32(r->id) != 0) {
            r = ptr<SmpdRequest>(addr_of(r) + u32(g_pools[kKindRequest].size));
            if (--n == 0) return;
        }
        r->id = voice;
    }
    for (be<u32>& w : r->objs) {
        if (u32(w) == 0) {
            w = id;
            return;
        }
    }
}

// @gow1 001d9954 @gow2 002d2808  the object `id` taken off every request; a request with nothing left is free again
void request_drop(u32 id) {
    for (s32 i = 0; i < 8; ++i) {
        SmpdRequest* r = request_at(i);
        if (u32(r->id) == 0) continue;
        s32 left = 0;
        for (be<u32>& w : r->objs) {
            if (u32(w) == id) w = 0;
            else left += u32(w) != 0;
        }
        if (left == 0) r->id = 0;
    }
}

// @gow1 001d99f4 @gow2 002d28a8  the requests queued since the last frame
void run_pending() {
    for (s32 i = 0; i < s32(g_state.pending_count); ++i) {
        const u32 a = g_state.pending[i].a, b = g_state.pending[i].b;
        if (a) request_add(a, b);
        else request_drop(b);
    }
    g_state.pending_count = 0;
}

// ---- applying a request's changes

// @gow1 001dbe20 @gow2 002d4e28  the four s8 registers to SCREAM
void set_regs(u32 voice, const s8* regs) {
    be<s32> r[4] = {regs[0], regs[1], regs[2], regs[3]};
    snd::set_sound_regs(voice, r);
}

// @gow1 001dc6c4 @gow2 002d56cc  a voice's changed parameters (registers, pitch, volume and pan) as the request has them
void voice_apply(u32 voice, const PlayRequest* r) {
    const u32 dirty = r->dirty;
    if (dirty & 0xf000) set_regs(voice, r->regs);
    if (dirty & 4) snd::set_sound_pitch_bend(voice, s16(r->pitch_bend));
    if (dirty & 2) snd::set_sound_pitch_mod(voice, s16(r->pitch_mod));
    if (dirty & 0x800) {
        snd::auto_pan(voice, s16(r->pan), 0, 0x1e, 4);
        snd::set_sound_vol_pan(voice, s16(r->vol), -2);
    }
}

// ---- kind 0: requests

// @gow1 001dc7bc @gow2 002d57c4  vtable 0: the voice and its objects updated; the voice handle (0: gone)
u32 request_update(SmpdObject* o, const PlayRequest* req) {
    auto* r = static_cast<SmpdRequest*>(o);
    const u32 voice = snd::sound_is_still_playing(r->id);
    if (voice != 0) voice_apply(voice, req);
    s32 live = 0;
    for (be<u32>& w : r->objs) {
        SmpdObject* obj = object_find(w);
        if (!obj) {
            w = 0;
            continue;
        }
        const u32 id = obj->vt->update(obj, req);
        w = id;
        if (id != 0) ++live;
    }
    if (live == 0) r->id = 0;
    return voice;
}

// @gow1 001da248 @gow2 002d30fc  vtable 1: its objects and the voice paused (pause != 0) or let go on
void request_pause(SmpdObject* o, s32 pause) {
    auto* r = static_cast<SmpdRequest*>(o);
    for (be<u32>& w : r->objs) {
        SmpdObject* obj = object_find(w);
        if (obj) obj->vt->pause(obj, pause);
    }
    if (snd::sound_is_still_playing(r->id) != 0) {
        if (pause != 0) snd::pause_sound(r->id);
        else snd::continue_sound(r->id);
    }
}

// @gow1 001d9fe8 @gow2 002d2e9c  vtable 2: its objects stopped, then the voice
void request_stop(SmpdObject* o) {
    auto* r = static_cast<SmpdRequest*>(o);
    for (be<u32>& w : r->objs) {
        SmpdObject* obj = object_find(w);
        if (obj) obj->vt->stop(obj);
        w = 0;
    }
    if (snd::sound_is_still_playing(r->id) != 0) snd::stop_sound(r->id);
    r->id = 0;
}

// ---- kind 3: items

// @gow1 001d9bd4 @gow2 002d2a88  vtable 0: the request's volume kept for the game
u32 item_update(SmpdObject* o, const PlayRequest* r) {
    g_state.items[object_index(o)].vol = s16(r->vol);
    return object_id(o);
}
// @gow1 001d9c30 @gow2 002d2ae4
void item_pause(SmpdObject*, s32) {}
// @gow1 001db4c4 @gow2 002d4378  vtable 2: the item's id cleared for the game
void item_stop(SmpdObject* o) {
    g_state.items[object_index(o)].id = 0;
    o->id = 0;
    publish_state();
}

// ---- kind 2: VAG bank players

// @gow1 001dc50c @gow2 002d5514  vtable 0: dropped when SCREAM let the stream go, else the request's registers, pitch bend and
// volume/pan applied (the volume scaled by the sound's own volume)
u32 loader_update(SmpdObject* o, const PlayRequest* r) {
    auto* l = static_cast<SmpdLoader*>(o);
    const u32 voice = snd::sound_is_still_playing(l->voice);
    l->voice = voice;
    if (voice == 0) {
        object_clear_id(l);
        return 0;
    }
    const u32 dirty = r->dirty;
    if (dirty & 0xf000) set_regs(voice, r->regs);
    if (dirty & 4) snd::set_sound_pitch_bend(voice, s16(r->pitch_bend));
    if (dirty & 0x800) {
        snd::auto_pan(voice, s16(r->pan), 0, 0x1e, 4);
        snd::set_sound_vol_pan(voice, (s32(s16(r->vol)) * s32(l->sound_vol)) >> 7, -2);
    }
    return object_id(l);
}

// @gow1 001da1fc @gow2 002d30b0
void loader_pause(SmpdObject* o, s32 pause) {
    auto* l = static_cast<SmpdLoader*>(o);
    if (pause != 0) snd::pause_sound(l->voice);
    else snd::continue_sound(l->voice);
}

// @gow1 001d9fa8 @gow2 002d2e5c
void loader_stop(SmpdObject* o) {
    auto* l = static_cast<SmpdLoader*>(o);
    snd::stop_sound(l->voice);
    l->voice = 0;
    object_clear_id(l);
}

// ---- kind 1: disc streams

// @gow1 001d9cc4 @gow2 002d2b78  nonzero when the stream's volume group is held or the stream itself is
u32 stream_is_held(const SmpdStream* s) {
    const u32 sh = u32(s32(s->group)) & 0x3f;   // (slw: 32 and up give 0)
    const u32 bit = sh >= 32 ? 0 : 1u << sh;
    return (bit & u32(g_state.held_kinds)) | (u32(s->flags) & 0x1000);
}

// @gow1 001d9cf4 @gow2 002d2ba8  the last user gone: fade out (stop at once when it never faded)
void stream_fade_out(SmpdStream* s) { s->fade_state = u32(s->fade_state) == 0 ? 4 : 3; }

// @gow1 001da6c8 @gow2 002d357c  a stream that ended: its voice stopped, its id dropped from the requests, the slot free
void stream_ended(SmpdStream* s) {
    const u32 v = s->voice;
    if (v - 1 < 0xfffffffeu) {
        snd::stop_sound(v);
        s->voice = 0;
    }
    const u32 id = object_id(s);
    if (id != 0) queue_drop(id);
    stream_release(s);
}

// @gow1 001da744 @gow2 002d35f8  vtable 2: one user less; the last one stops it (a held stream at once, else by a fade)
void stream_stop(SmpdObject* o) {
    auto* s = static_cast<SmpdStream*>(o);
    const s32 n = s32(s->users) - 1;
    s->users = n;
    if (n > 0) return;
    if (stream_is_held(s) != 0) stream_ended(s);
    else stream_fade_out(s);
}

// @gow1 001da170 @gow2 002d3024  vtable 1: the stream's held bit set or cleared. Only clearing it touches the voice (it goes
// on); setting it never pauses the voice (the PS3 compares the old bit with old & new).
void stream_pause(SmpdObject* o, s32 pause) {
    auto* s = static_cast<SmpdStream*>(o);
    const u32 old = s->flags;
    if (pause != 0) s->flags = old | 0x1000;
    else s->flags = old & ~0x1000u;
    const u32 held = old & 0x1000;
    const u32 v = s->voice;
    if (v == 0 || (held & u32(s->flags)) == held) return;
    if (pause != 0) snd::pause_sound(v);
    else snd::continue_sound(v);
}

// @gow1 001dbe7c @gow2 002d4e84  the stream's changed parameters to SCREAM: type 3 sets its two track gains from the left and
// right volumes, the others auto-pan and set the volume (both times the sound's volume and the fade)
void stream_push(SmpdStream* s) {
    const u32 dirty = s->dirty;
    if (dirty & 0x28) {
        if ((u32(s->flags) & 0xf) == 3) {
            if (dirty & 0xc00) {
                const s32 sv = s->sound_vol, fade = s->fade;
                const s32 l = ((s32(s16(s->vol[0])) * sv) / 127 * fade) >> 16;
                const s32 r = ((sv * s32(s16(s->vol[1]))) / 127 * fade) >> 16;
                be<f32> gains[4];
                gains[0] = f32(l) * (1.0f / 1024.0f);
                gains[1] = gains[0];
                gains[2] = f32(r) * (1.0f / 1024.0f);
                gains[3] = gains[2];
                snd::stream::set_track_gains(s->voice, 4, gains);
                snd::set_sound_vol_pan(s->voice, 0x400, -2);
            }
        } else if (dirty & 0x800) {
            const s32 v = ((s32(s16(s->vol[0])) * s32(s->sound_vol)) / 127 * s32(s->fade)) >> 16;
            snd::auto_pan(s->voice, s16(s->pan[0]), 0, 0x1e, 4);
            snd::set_sound_vol_pan(s->voice, v, -2);
        }
    }
    if (dirty & 0xf000) set_regs(s->voice, s->regs);
    if (dirty & 4) snd::set_sound_pitch_bend(s->voice, s16(s->pitch_bend));
    if (dirty & 2) snd::set_sound_pitch_mod(s->voice, s16(s->pitch_mod));
    s->dirty = 0;
}

// @gow1 001dc2dc @gow2 002d52e4  vtable 0 (through 0x1dc508): one user's request. With one user its words are taken as they
// are; with several they are summed over `users` calls, then the volumes (capped at 0x400) and the averaged
// pans and pitches are used. The voice gets them while it plays; a voice SCREAM let go ends the stream.
u32 stream_update(SmpdStream* s, const PlayRequest* r) {
    const s32 n = s->users;
    if (n == 0) return 0;
    auto average = [&] {
        s->frames = 0;
        for (s32 i = 0; i < 2; ++i) {
            const s32 v = s->sum_vol[i];
            s->vol[i] = s16(v > 0x3ff ? 0x400 : v);
            s->pan[i] = s16(s32(s->sum_pan[i]) / n);
        }
        s->pitch_mod = s16(s32(s->sum_pm) / n);
        s->sum_pb = 0;   // (the PS3 read sum_pb before clearing it)
        s->sum_vol[0] = 0;
        s->sum_pan[0] = 0;
        s->sum_vol[1] = 0;
        s->sum_pan[1] = 0;
        s->sum_pm = 0;
    };
    if (n <= 1) {
        std::memcpy(s->regs, r->regs, 0x14);   // words 1..5: regs, vol, pan, pitch, dirty
    } else {
        const s32 f = s32(s->frames) + 1;
        s->frames = f;
        if (f > n) {
            const s32 pb = s->sum_pb;
            average();
            s->pitch_bend = s16(pb / n);
        } else {
            s->sum_vol[0] = s32(s->sum_vol[0]) + s16(r->vol);
            s->sum_pan[0] = s32(s->sum_pan[0]) + s16(r->pan);
            s->sum_vol[1] = s32(s->sum_vol[1]) + s16(r->vol_r);
            s->sum_pan[1] = s32(s->sum_pan[1]) + s16(r->pan_r);
            s->sum_pm = s32(s->sum_pm) + s16(r->pitch_mod);
            const s32 pb = s32(s->sum_pb) + s16(r->pitch_bend);
            s->sum_pb = pb;
            s->dirty = u32(s->dirty) | u32(r->dirty);
            if (f >= n) {
                average();
                s->pitch_bend = s16(pb / n);
            }
        }
    }
    u32 v = s->voice;
    if (v - 1 <= 0xfffffffdu) {
        v = snd::sound_is_still_playing(v);
        s->voice = v;
        if (v != 0) {
            stream_push(s);
            v = s->voice;
        }
    }
    if (v == 0) stream_ended(s);
    return object_id(s);
}

// @gow1 001dc508 @gow2 002d5510
u32 stream_update_thunk(SmpdObject* o, const PlayRequest* r) { return stream_update(static_cast<SmpdStream*>(o), r); }

// @gow1 001d9d18 @gow2 002d2bcc  a free stream slot taken for flags / prio (-1: none)
s32 stream_claim(s32, u32 flags, s32 prio) {
    for (s32 i = 0; i <= 5; ++i) {
        if (u32(stream_at(i)->flags) != 0) continue;
        SmpdStream* s = stream_at(i);
        s->flags = flags;
        s->state = 0xb;
        s->prio = prio;
        return i;
    }
    return -1;
}

// name upper-cased in place (the C locale's lower-case class, as the PS3 inlines toupper)
void upper_in_place(char* p) {
    for (; *p; ++p) *p = char(assets::c_toupper(u8(*p)));
}

// @gow1 001d9dd8 @gow2 002d2c8c  the stream in use whose name is `name` (its last 23 characters, upper-cased)
SmpdStream* stream_find_by_name(const char* name) {
    const u32 len = u32(std::strlen(name));
    if (len + 1 > 0x18) name += len - 0x17;
    char buf[40];
    char* d = buf;
    for (; *name; ++name) *d++ = char(assets::c_toupper(u8(*name)));
    *d = 0;
    for (s32 i = 0; i <= 5; ++i) {
        SmpdStream* s = stream_at(i);
        if (u32(s->flags) != 0 && std::strncmp(buf, s->name, 0x18) == 0) return s;
    }
    return nullptr;
}

// @gow1 001d9f04 @gow2 002d2db8  the index of the stream with flag 0x04000000 whose name starts with `name` (any case; -1)
s32 stream_find_open(const char* name) {
    const u32 len = u32(std::strlen(name));
    for (s32 i = 0; i <= 5; ++i) {
        SmpdStream* s = stream_at(i);
        if ((u32(s->flags) & 0x04000000) && sdk::strnicmp(name, s->name, len) == 0) return i;
    }
    return -1;
}

// @gow1 001da7bc @gow2 002d3670  a stream started on the file, paused (queue mark set), in volume group `group`
u32 stream_start_file(const char* path, s32 group) {
    snd::StreamParams p;
    snd::stream::default_stream_params(&p);
    p.vol_base = 0x400;
    p.filename = const_cast<char*>(path);   // a stack buffer: the port's stacks are below 4 GB like the PS3's
    p.vol_group = group;
    p.queue_mark = 1;
    p.mask = 8;
    return snd::stream::start_stream(&p);
}

// @gow1 001da83c @gow2 002d36f0  the slot's file opened (a wad stream, flag 0x20, is not: the slot is freed, -1)
s32 stream_open_file(u32 flags, const char* name, s32 idx, s32 group) {
    SmpdStream* s = stream_at(idx);
    if (flags & 0x20) {
        stream_release(s);
        return -1;
    }
    char path[128];
    const u32 type = flags & 0xf;
    if (type == 0) std::sprintf(path, "%s%s", name, ".wad_ps3");
    else std::sprintf(path, "/wad/_Sound/dvd_streams/%s.%s", name, type <= 1 ? kVag : kVpk);
    s->flags = flags;
    s->_40 = 0;
    s->handle = stream_start_file(path, group);
    return idx;
}

// @gow1 001da93c @gow2 002d37f0  the stream slot for `name`: an open one with that name, or a new one with its file
// opened (-2: no slot or the file did not start). The slot is marked open (0x08000000) and named NAME.EXT.
s32 stream_open(u32 flags, const char* name, s32 prio, s32 group) {
    s32 idx = stream_find_open(name);
    if (idx >= 0) {
        stream_at(idx)->flags = flags;
    } else {
        idx = stream_claim(-1, flags, prio);
        if (idx < 0) return -2;
        idx = stream_open_file(flags, name, idx, group);
        // (with idx -1 this reads, and may write, the 0x98 bytes before the pool, as on the PS3)
        SmpdStream* s = stream_at(idx);
        if (u32(s->handle) == 0) {
            s->flags = flags;
            s->state = 0xb;
            s->prio = prio;
            return -2;
        }
        if (idx < 0) return idx;
    }
    SmpdStream* s = stream_at(idx);
    const u32 f = u32(s->flags) | 0x08000000;
    s->flags = f;
    const char* ext;
    if (!(f & 0x20) && (f & 0xf) != 0) ext = (f & 0xf) <= 1 ? ".vag" : ".vpk";
    else ext = ".wad_ps3";
    std::strcpy(s->name, name);
    std::strcat(s->name, ext);
    upper_in_place(s->name);
    return idx;
}

// @gow1 001da40c @gow2 002d32c0  the opened stream started: looping or once, volume (sound_vol * vol_base >> 7), pan and pitch;
// with `no_send` clear its fx send and first gain are 1. Type 3 streams get _84 = 1; looping ones start at full
// fade (state 2), the others with no fade state.
void stream_start(SmpdStream* s, s32 loop, s32 no_send, s32 sound_vol, s32 vol_base, s32 pan_base, s16 pitch_mod,
                  s32 group) {
    snd::stream::set_loop_count(s->handle, loop != 0 ? -1 : 0);
    const s32 vol = (vol_base * sound_vol) >> 7;
    snd::set_sound_vol_pan(s->handle, vol, pan_base);
    snd::PlayParams p;
    std::memset(&p, 0, sizeof(p));   // (the PS3 leaves the fields the mask does not name unset)
    p.mask = 0x1a;
    p.vol = vol;
    p.pan = pan_base;
    p.pitch_mod = pitch_mod;
    if (no_send == 0) {
        p.mask = 0x181a;
        p.fx_gains[0] = 1.0f;
        p.fx_send = 1.0f;
    }
    snd::set_sound_params(s->handle, &p);
    snd::continue_sound(s->handle);
    s->voice = s->handle;
    s->dirty = 0xffffffffu;
    s->vol[0] = s16(vol_base);
    s->pan[0] = s16(pan_base);
    s->pitch_mod = pitch_mod;
    s->sound_vol = sound_vol;
    s->group = group;
    s->users = 1;
    s->frames = 0;
    s->state = 1;
    if (u32(s->flags) & 0x100) {
        s->fade_state = 2;
        s->fade = 0x10000;
    } else {
        s->fade_state = 0;
        s->fade = 0x10000;
    }
    if ((u32(s->flags) & 0xf) == 3) s->_84 = 1;
}

// @gow1 001dab0c @gow2 002d39c0  a Plugin grain's disc stream (NAME.VAG / NAME.VPK, or NAME.wad_ps3): a looping (or `share`d)
// one already playing gets another user (a fading one fades back in); else a slot is opened and started.
// The stream's id (0: none).
u32 stream_play(const char* name, u32 flags, s32 prio, s32 loop, s32 no_fx, s32 sound_vol, s32 vol_base,
                s32 pan_base, s32 pitch_mod, s32 group, s32 held, s32 share) {
    if (no_fx == 0) flags |= 0x800;
    if (held != 0) flags |= 0x1000;
    const u32 open_flags = loop != 0 ? flags | 0x100 : flags;
    if ((loop | share) != 0) {
        char buf[40];
        std::sprintf(buf, "%s.%s", name, (flags & 0xf) <= 1 ? kVag : kVpk);
        SmpdStream* s = stream_find_by_name(buf);
        if (s && !(u32(s->flags) & 0x04000000)) {
            s->users = s32(s->users) + 1;
            if (u32(s->fade_state) == 3) s->fade_state = 1;
            return object_id(s);
        }
    }
    const s32 idx = stream_open(open_flags, name, prio, group);
    if (idx < 0) return 0;
    SmpdStream* s = stream_at(idx);
    stream_start(s, loop, no_fx != 0, sound_vol, vol_base, pan_base, s16(pitch_mod), group);
    if (share != 0 && u32(s->fade_state) == 0) s->fade_state = 2;
    return object_assign_id(s, kKindStream, u32(idx));
}

// @gow1 001dad4c @gow2 002d3c00  the held VAG bank and its entry called `name` (false: none)
bool vag_find(const char* name, be<s32>* bank, be<s32>* entry) {
    *bank = 0;
    do {
        if (u32(vag_bank(*bank)->a) == 4) {
            const VagBankHeader* h = vag_bank_data(*bank);
            *entry = 0;
            for (s32 j = 0; j < s32(h->count);) {
                const s32 c = std::strcmp(name, h->entries[j].name);
                ++j;
                if (c == 0) return true;
                *entry = j;
            }
        }
        *bank = s32(*bank) + 1;
    } while (s32(*bank) < 20);
    return false;
}

// @gow1 001dae80 @gow2 002d3d34  a Plugin grain's VAG bank entry, streamed from memory by one of the 2 players: a finished
// player is reused (its id dropped), else one with a higher prio, or the same prio and a lower volume, is
// cut off. The player's id (0: no entry or no player).
u32 vag_play(const char* name, s32 prio, s32 loop, s32 no_fx, s32 sound_vol, s32 vol_base, s32 pan_base,
             s32 pitch_mod, s32 group, s32 held) {
    be<s32> bank_i, entry_i;   // (on the PS3 stack)
    if (!vag_find(name, &bank_i, &entry_i)) return 0;
    VagBankSlot* bank = vag_bank(bank_i);
    if (u32(bank->a) != 4) return 0;
    s32 pick = -1;
    const VagBankHeader* hdr = vag_bank_data(bank_i);
    const s32 vol = (vol_base * sound_vol) >> 7;
    for (s32 i = 0; i <= 1; ++i) {
        SmpdLoader* l = loader_at(i);
        const u32 v = snd::sound_is_still_playing(l->voice);
        l->voice = v;
        if (v == 0) {
            const u32 id = object_id(l);
            pick = i;
            if (id != 0) queue_drop(id);
        }
    }
    if (pick == -1) {
        for (s32 i = 0; i <= 1; ++i) {
            SmpdLoader* l = loader_at(i);
            if (prio < s32(l->prio)) pick = i;
            else if (prio == s32(l->prio) && s32(l->vol_base) < vol) pick = i;
        }
        if (pick == -1) return 0;
    }
    SmpdLoader* l = loader_at(pick);
    if (u32(l->voice) != 0) snd::stop_sound(l->voice);
    l->sound_vol = sound_vol;
    const u32 data = vag_bank_addr(bank_i, hdr->entries[s32(entry_i)].offset);
    snd::StreamParams p;
    snd::stream::default_stream_params(&p);
    p.bin_off = data;
    p.bin_len = bank->c;
    p.vol_group = group;
    p.vol_base = vol;
    p.pitch_mod = s16(pitch_mod);
    p.pan_base = pan_base;
    p._e4 = loop != 0 ? 0xffffffffu : 0;
    p.mask = 0x1a;
    p.queue_mark = held != 0;
    p.flags = u32(p.flags) | 2;
    if (no_fx == 0) {
        p.mask = 0x181a;
        p.fx_gains[0] = 1.0f;
        p.fx_send = 1.0f;
    }
    const u32 v = snd::stream::start_stream(&p);
    l->voice = v;
    snd::set_sound_pitch_mod(v, s16(pitch_mod));
    if (held == 0) snd::continue_sound(l->voice);
    l->vol_base = vol_base;   // (compared with the scaled volume above)
    l->prio = prio;
    object_assign_id(l, kKindLoader, u32(pick));
    return object_id(l);
}

// ---- the plugin's functions

// @gow1 001db5f4 @gow2 002d45fc  function 3: a streamed sound's data copied into a free VAG bank slot; the slot (-1: none
// free, or no memory)
s32 smpd_load_stream(u32, u32 data, u32 size, u32, u32) {
    for (s32 i = 0; i < 20; ++i) {
        if (u32(vag_bank(i)->a) != 0) continue;
        VagBankSlot* slot = vag_bank(i);
        auto* copy = static_cast<u8*>(mem::heap_alloc(mem::g_heaps.bp, size, 0x40));
        slot->b = copy;
        s32 r = -1;
        if (copy) {
            slot->c = size;
            std::memcpy(copy, ptr<u8>(data), size);
            slot->a = 4;
            r = i;
        }
        publish_state();
        return r;
    }
    publish_state();
    return -1;
}

// @gow1 001db594 @gow2 002d459c  function 4: a VAG bank slot's data freed; the slot free (3 when it was 2)
s32 smpd_free_stream(u32 slot_i, u32, u32, u32, u32) {
    VagBankSlot* slot = vag_bank(s32(slot_i));
    mem::free(slot->b.get());
    slot->a = u32(slot->a) == 2 ? 3 : 0;
    publish_state();
    return 0;
}

// @gow1 001dbcd8 @gow2 002d4ce0  function 1: init (a = 0x20, b = the SmpdShared block)
s32 smpd_init(u32 a, u32 b, u32, u32, u32) {
    log("%s\n", "========================================================");
    auto* in = reinterpret_cast<SmpdShared*>(uintptr_t(b));
    SmpdShared& m = g_smpd_shared;
    const u32 status_size = in->status_size;
    m.arg = in->arg;
    m.status_buf = in->status_buf;
    m.status_size = status_size;
    m.state_buf = in->state_buf;
    m.callback = in->callback;
    m._14 = in->_14;
    m._18 = in->_18;
    m.state_size = in->state_size;
    if (a != 0x20 || status_size != 0x40 || u32(m.state_size) != GOWC_PICK(0x560, 0x5c0)) return -1;
    g_state.status_out = m.status_buf;
    g_state.state_out = m.state_buf;
    std::memset(g_state.status, 0, 0x40);
    std::memset(&g_state, 0, GOWC_PICK(0x560, 0x5c0));
    s32 r = init_pools();
    if (r != 0) return r;
    log("%s\n", "stream initialised");
    log("%s\n", "bank loader initialised");
    r = init_vag_banks();
    if (r != 0) return r;
    log("%s\n", "vag bank initialised");
    publish_status();
    publish_state();
    log("%s\n", "========================================================");
    return r;
}

// @gow1 001d942c @gow2 002d22e0 @gow1 001d9434 @gow2 002d22e8 @gow1 001d943c @gow2 002d22f0 @gow1 001d9444 @gow2 002d22f8 @gow1 001d944c @gow2 002d2300 @gow1 001d9454 @gow2 002d2308 @gow1 001d945c @gow2 002d2310
// @gow1 001d9464 @gow2 002d2318 @gow1 001d946c @gow2 002d2320 @gow1 001d9474 @gow2 002d2328 @gow1 001d947c @gow2 002d2330 @gow1 001d9484 @gow2 002d2338 @gow1 001d9628 @gow2 002d24dc @gow2 002d24e4 @gow1 001d9648
// @gow1 001d9654 @gow2 002d2504 @gow1 001d965c @gow2 002d2510 @gow1 001d9664 @gow2 002d2518
s32 smpd_none(u32, u32, u32, u32, u32) { return 0; }
// @gow1 001d9630 @gow2 002d24ec @gow1 001d9650 @gow2 002d250c
s32 smpd_nop(u32, u32, u32, u32, u32) { return 0; }   // returns nothing on the PS3

be<u32> g_bank_serial;   // @gow1 006d20f0 @gow2 00823d18 the last bank load's serial (1..0xfff)

// @gow1 001d9508 @gow2 002d23bc
BankSlot* bank_slot(s32 i) { return &g_state.banks[i]; }

// a bank load request (function 13's b)
struct BankLoadRequest {
    char name[0x14];           // 0x00
    bep<u8> data;              // 0x14
    be<u32> size;              // 0x18
};

// @gow1 001db930 @gow2 002d4938  function 13: the bank is copied to the BP heap and loaded into a free slot; the handle is
// serial * 16 + slot (0: no free slot)
s32 smpd_load_bank(u32, u32 b, u32, u32, u32) {
    auto* req = ptr<BankLoadRequest>(b);
    const u32 size = req->size;
    for (s32 i = 0; i < 20; ++i) {
        BankSlot* slot = bank_slot(i);
        if (u32(slot->bank) != 0) continue;
        auto* copy = static_cast<u8*>(mem::heap_alloc(mem::g_heaps.bp, size, 8));
        slot->data = copy;
        std::memcpy(copy, req->data.get(), size);
        snd::SFXBlock* bank = snd::load_bank_from_memory(slot->data.get());
        snd::resolve_banks();
        slot->flags = u32(slot->flags) | 0x40000;
        g_bank_serial = u32(g_bank_serial) + 1;
        if ((u32(g_bank_serial) & 0xfff) == 0) g_bank_serial = 1;
        slot->bank = addr_of(bank);
        slot->flags = (u32(slot->flags) & 0xfffff) | (u32(g_bank_serial) << 20);
        const u32 serial = g_bank_serial;
        std::strncpy(slot->name, req->name, 0x10);
        slot->name[0xf] = 0;
        publish_state();
        return s32(serial * 0x10 + u32(i));
    }
    return 0;
}

// @gow1 001db510 @gow2 002d4518  function 14: a bank load's handle (serial << 4 | slot): its bank unloaded, its copy freed, the
// slot free again
s32 smpd_unload_bank(u32 handle, u32, u32, u32, u32) {
    BankSlot* slot = bank_slot(s32(handle & 0xf));
    snd::unload_bank(ptr<snd::SFXBlock>(u32(slot->bank)));
    snd::resolve_banks();
    if (slot->data) mem::free(slot->data.get());
    slot->name[0] = 0;
    slot->bank = 0;
    slot->data = nullptr;
    slot->_08 = 0;
    slot->flags = u32(slot->flags) & 0x3ffff;
    publish_state();
    return 0;
}

// @gow1 001d9528 @gow2 002d23dc  an SFX block sound's volume group
u8 sfx_group(const snd::SFXBlock* b, s32 index) { return u8(b->sounds.get()[index].vol_group); }

// @gow1 001d954c @gow2 002d2400  a bank's sound's group (0xff: none)
u8 sound_group(const snd::SFXBlock* b, s32 index) {
    if (!b) return 0xff;
    if (u32(b->data_id) == snd::kBlockSBlk) return sfx_group(b, index);
    auto* sb = reinterpret_cast<const snd::SoundBank*>(b);
    if (index >= s16(sb->num_sounds) || index < 0) return 0xff;
    const snd::BankSound& s = sb->sounds.get()[index];
    return s.bank ? s._unk_10[3] : 0xff;
}

// @gow1 001db318 @gow2 002d41cc  function 19: a sound's handle from a bank load's handle (serial << 4 | slot) and its index:
// slot << 28 | serial << 16 | index << 5 | looper << 4 | group & 0xf
s32 smpd_sound_handle(u32 bank_handle, u32 index, u32, u32, u32) {
    const u32 slot = bank_handle & 0xf;
    auto* b = ptr<snd::SFXBlock>(u32(bank_slot(s32(slot))->bank));
    const u32 group = sound_group(b, s32(index)) & 0xf;
    const u32 looper = snd::is_block_sound_a_looper(b, s32(index)) != 0;
    return s32((slot << 28) | ((bank_handle << 12) & 0x0fff0000) | ((index & 0x7ff) << 5) | (looper << 4) | group);
}

// @gow1 001d9634 @gow2 002d24f0  function 29: swaps the game's callback
s32 smpd_set_callback(u32 cb, u32, u32, u32, u32) {
    const u32 old = g_smpd_shared.callback;
    g_smpd_shared.callback = cb;
    return s32(old);
}

// @gow1 001db3f4 @gow2 002d42a8  function 16: SCREAM's groups of `mask` paused (pause != 0) or let go on; the streams of
// those groups held with them. Returns the held groups.
s32 smpd_pause_groups(u32 pause, u32 mask, u32, u32, u32) {
    if (pause != 0) {
        snd::pause_groups(mask);
        g_state.held_kinds = u32(g_state.held_kinds) | mask;
    } else {
        snd::continue_groups(mask);
        g_state.held_kinds = u32(g_state.held_kinds) & ~mask;
    }
    return s32(u32(g_state.held_kinds));
}

// @gow1 001dc0a8 @gow2 002d50b0  a playing stream's frame: dropped when SCREAM let it go; fade in (state 1, +0x888 a frame
// up to 0x10000) and fade out (state 3, by the louder side) until it stops (state 4)
void stream_frame(SmpdStream* s) {
    const u32 f = s->flags;
    if (f == 0 || (f & 0xf) == 0 || !(f & 0x08000000) || (f & 0x04000000)) return;
    const u32 h = s->voice;
    if (h == 0xffffffffu) return;
    const u32 sh = u32(s->group) & 0x3f;   // (sraw: 32 and up fill with the sign)
    const s32 held = s32(u32(g_state.held_kinds));
    if ((sh >= 32 ? (held < 0 ? -1 : 0) : held >> sh) & 1) return;
    const u32 now = snd::sound_is_still_playing(h);
    s->voice = now;
    if (now == 0) {
        if (u32(s->state) == 0xb) return;
        stream_ended(s);
        return;
    }
    const u32 st = s->fade_state;
    if (st == 1) {
        s32 v = s32(s->fade) + 0x888;
        s->fade = v;
        if (v > 0x10000) {
            s->fade = 0x10000;
            s->fade_state = 2;
        }
    } else if (st == 3) {
        const s32 a = s16(s->vol[0]), b = s16(s->vol[1]);
        const s32 loud = a > b ? a : b;
        const s32 k = (loud * s32(s->sound_vol)) / 127;
        bool stop = k == 0;
        if (!stop) {
            const s32 kind = s32(s->group);
            const s32 rate = (kind == 1 || kind == 9) ? 0x5b000 : 0x222000;
            const s32 v = s32(s->fade) - rate / k;
            s->fade = v;
            stop = !(v > 0);
        }
        if (stop) {
            s->fade = 0;
            s->fade_state = 4;
            const u32 hh = s->voice;
            if (hh - 1 <= 0xfffffffdu) stream_ended(s);
            return;
        }
    } else if (st == 4) {
        const u32 hh = s->voice;
        if (hh - 1 <= 0xfffffffdu) stream_ended(s);
        return;
    } else {
        return;
    }
    s->dirty = u32(s->dirty) | 0xc08;
    stream_push(s);
}

// @gow1 001dc28c @gow2 002d5294  function 2, the frame: the six streams, the queued requests, the state mirrored
s32 smpd_frame(u32, u32, u32, u32, u32) {
    for (s32 i = 0; i <= 5; ++i) stream_frame(stream_at(i));
    run_pending();
    publish_state();
    return 0;
}

// @gow1 001dbae0 @gow2 002d4ae8  function 10: a sound of a loaded bank started with the voice's volume, pan, pitch and
// registers (0 when the bank slot was reloaded since). Objects the play makes are collected and queued
// behind the new voice.
s32 smpd_play(u32, u32 b, u32, u32, u32) {
    const auto* r = ptr<const PlayRequest>(b);
    g_collect_count = 0;
    g_play_mode_1 = u32(r->mode) & 1;
    g_play_mode_2 = u32(r->mode) & 2;
    const u32 h = r->handle;
    BankSlot* slot = bank_slot(s32(h >> 28));
    if (((h >> 16) & 0xfff) != (u32(slot->flags) >> 20)) return 0;
    snd::PlayParams p;
    std::memset(&p, 0, sizeof(p));
    *reinterpret_cast<be<u32>*>(p._unk_4c) = 0xbc;
    p.vol = s16(r->vol);
    p.pan = s16(r->pan);
    p.block = ptr<snd::SFXBlock>(u32(slot->bank));
    p.index = s16((h >> 5) & 0x7ff);
    p._50 = 0;
    p.pitch_mod = s16(r->pitch_mod);
    p.pitch_bend = s16(r->pitch_bend);
    for (u32 i = 0; i < 4; ++i) p.regs[i] = r->regs[i];
    p.fx_gains[0] = 1.0f;
    p.mask = 0x6000185fu;
    p.fx_send = 1.0f;
    s32 voice = s32(snd::play_sound_params(&p));
    const s32 n = g_collect_count;
    if (voice != 0) {
        for (s32 i = 0; n != 0 && i < n; ++i) queue_pending(u32(voice), collected()[i]);
    } else if (n != 0) {
        voice = s32(u32(collected()[0]));
    }
    g_play_mode_2 = 0;
    g_collect_count = -1;
    g_play_mode_1 = 0;
    return voice;
}

// @gow1 001dc8d0 @gow2 002d58d8  function 11: a voice's request applied (a = 0x18): to the SMPD object or request it names,
// else straight to the SCREAM voice. The live handle/id (0: gone).
s32 smpd_voice_update(u32, u32 b, u32, u32, u32) {
    const auto* r = ptr<const PlayRequest>(b);
    const u32 voice = r->voice;
    if (voice == 0xffffffffu) return 0;
    if (SmpdObject* o = object_find(voice)) return s32(o->vt->update(o, r));
    const u32 h = snd::sound_is_still_playing(voice);
    if (h == 0) return 0;
    voice_apply(h, r);
    return s32(h);
}

// @gow1 001da0b0 @gow2 002d2f64  function 12: a voice stopped (its object's stop; a bare SCREAM voice is silenced first when
// `fade` is set)
s32 smpd_voice_stop(u32 voice, u32 fade, u32, u32, u32) {
    if (voice == 0xffffffffu) return 0;
    if (SmpdObject* o = object_find(voice)) {
        o->vt->stop(o);
        return 0;
    }
    if (fade != 0) snd::set_sound_vol_pan(voice, 0, 0);
    snd::stop_sound(voice);
    return 0;
}

// @gow1 001da338 @gow2 002d31ec  function 24: a voice paused (pause != 0) or let go on
s32 smpd_voice_pause(u32 voice, u32 pause, u32, u32, u32) {
    if (voice == 0xffffffffu) return 0;
    if (SmpdObject* o = object_find(voice)) {
        o->vt->pause(o, s32(pause));
        return 0;
    }
    if (pause == 0) snd::continue_sound(voice);
    else snd::pause_sound(voice);
    return 0;
}

u32 le32(const u8* p) { return u32(p[0]) | u32(p[1]) << 8 | u32(p[2]) << 16 | u32(p[3]) << 24; }

#if GOWC_GAME == 1
// @gow1 001dc988  function 22: an item (data: two little-endian words, its index and a value) stored for the
// game; its new id collected for the play under way or queued behind voice `a`
s32 smpd_item(u32 a, u32 data, u32, u32, u32) {
    const u8* d = ptr<u8>(data);
    const u32 i = le32(d);
    const u32 value = le32(d + 4);
    const u32 id = object_assign_id(item_at(s32(i)), kKindItem, i);
    ItemSlot& it = g_state.items[i];
    it.id = id;
    it.value = value;
    it.count = s32(it.count) + 1;
    const s32 n = g_collect_count;
    if (n >= 0) {
        collected()[n] = id;
        g_collect_count = n + 1;
    } else {
        queue_pending(a, id);
    }
    publish_state();
    return 0;
}
#else
#include "gow2/sound/smpd_items.inc"   // function 32 (function 22 is a nop in GOW2)
#endif

// @gow1 001db194 @gow2 002d4048  function 27: a name kept in the state (when its type nibble at +0x18 is set and it changed)
s32 smpd_set_name(u32, u32 b, u32, u32, u32) {
    const char* name = ptr<const char>(b);
    if ((u32(*ptr<be<u32>>(b + 0x18)) & 0xf) == 0) return 0;
    if (std::strcmp(g_state.name, name) == 0) return 0;
    std::strcpy(g_state.name, name);
    return 0;
}

// The Plugin grain's data (SCREAM passes it as b, the sound's handler as c): an 8-character name, then four
// little-endian words: +0x08 prio, +0x0c stream flags (0: a VAG bank entry), +0x10 loop, +0x14 no fx send.
struct GrainData {
    char name[8];
    u8 prio[4], flags[4], loop[4], no_fx[4];
};

// @gow1 001dcaa4 @gow2 002d5990  function 0, SCREAM's Plugin grain: a disc stream or a VAG bank entry played for the sound
// (the root sound's handle `voice`) with its volume, pan and register 0 as pitch (x12). Only while a play
// collects (function 10), or for a voice with bit 31 clear. The new id is collected or queued behind the voice.
s32 smpd_grain(u32, u32 data, u32 handler, u32, u32) {
    const auto* g = ptr<const GrainData>(data);
    const u32 prio = le32(g->prio), flags = le32(g->flags), loop = le32(g->loop), no_fx = le32(g->no_fx);
    auto* h = ptr<snd::SoundHandler>(handler);
    const snd::Handler* root = h;
    while (root->parent) root = root->parent.get();
    const s32 voice = s32(u32(root->handle));
    if (s32(g_collect_count) < 0 && voice >= 0) return 0;
    const s32 sound_vol = s16(h->sound_vol);
    const s32 pan_base = s16(h->pan_base);
    const s32 vol_base = s16(h->vol_base);
    const s32 group = h->vol_group;
    const s32 pm = s8(snd::get_sound_reg(u32(voice), 0)) * 12;
    char name[32];
    std::strncpy(name, g->name, 8);
    name[8] = 0;
    u32 id;
    if (flags == 0) {
        upper_in_place(name);
        id = vag_play(name, s32(prio), s32(loop), s32(no_fx), sound_vol, vol_base, pan_base, pm, group,
                      s32(u32(g_play_mode_2)));
    } else {
        id = stream_play(name, flags, s32(prio), s32(loop), s32(no_fx), sound_vol, vol_base, pan_base, pm, group,
                         s32(u32(g_play_mode_2)), s32(u32(g_play_mode_1)));
    }
    if (id != 0) {
        const s32 n = g_collect_count;
        if (n < 0) {
            queue_pending(u32(voice), id);
        } else {
            g_collect_count = n + 1;
            collected()[n] = id;
        }
    }
    return 0;
}

}  // namespace

// the plugin (GOW1 0x5316fc, GOW2 0x56cb14): 'SMPD', 35 functions
struct SmpdPlugin {
    be<u32> id;
    be<s32> num_funcs;
    bep<Plugin> next;
    be<u32> _0c;
    snd::fnp<s32(u32, u32, u32, u32, u32)> funcs[35];
};
SmpdPlugin g_smpd_plugin_table = {   // @gow1 005316fc @gow2 0056cb14
    0x534d5044, 35, nullptr, 0,
    {smpd_grain, smpd_init, smpd_frame, smpd_load_stream, smpd_free_stream, smpd_none, smpd_none, smpd_none,
     smpd_none, smpd_none, smpd_play, smpd_voice_update, smpd_voice_stop, smpd_load_bank, smpd_unload_bank,
     smpd_none, smpd_pause_groups, smpd_none, smpd_none, smpd_sound_handle, smpd_none, smpd_none,
#if GOWC_GAME == 1
     smpd_item,
#else
     smpd_none,   // 0x2d24e4
#endif
     smpd_none, smpd_voice_pause, smpd_none, smpd_none, smpd_set_name, smpd_nop, smpd_set_callback, smpd_none,
#if GOWC_GAME == 1
     smpd_nop, smpd_none, smpd_none, smpd_none},
#else
     smpd_nop, smpd_item_named, smpd_none, smpd_none},   // function 32: 0x2d43c4
#endif
};
Plugin& g_smpd_plugin = *reinterpret_cast<Plugin*>(&g_smpd_plugin_table);

}  // namespace gowc::sound
