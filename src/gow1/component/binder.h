// SuperMedo God of War Collection PC - decompiled GOW1: component binder (property apply host).
// Owns the Binder object (two timed maps + hook table) and the small tag type used as the binder's
// shared payload. The large apply path (0x2e197c) is a follow-up file.
#pragma once
#include "gowc/types.h"
#include "gow1/component/component.h"
#include "gow1/render/shared_count.h"

namespace gowc::component {

// 12-byte hook / member-fn entry stored inline after Binder::hook_count
struct BinderHook {
    bep<void> obj;       // 0x00 this-base
    be<u32> memfn;       // 0x04 OPD pointer, or (vtable_byte_offset|1) for virtual
    be<u32> this_adj;    // 0x08 added to obj before the call
};
GOWC_SIZE(BinderHook, 0x0c);

// the second condition of a PropEntry (+0x4c; checked when non-empty)
inline ps3std::string* prop_pred_b(PropEntry* p) { return &p->condition_b; }
inline bool prop_pred_b_active(PropEntry* p) { return u32(p->condition_b.mysize) != 0; }

// objects the binder applies to (Component-shaped vt: slot 0x1c apply, slot 0x20 predicate)
struct ApplyTarget;
struct ApplyTargetVt {
    void (*dtor)(ApplyTarget*);
    void (*destroy)(ApplyTarget*);
    void (*_08)(ApplyTarget*, u32, u64*);
    void (*_0c)(ApplyTarget*);
    void (*_10)(ApplyTarget*);
    void (*_14)(ApplyTarget*);
    void (*_18)(ApplyTarget*);
    void (*apply)(ApplyTarget* self, void* server, PropEntry* prop, void* key_pair_local);  // 0x1c
    u32 (*pred)(ApplyTarget* self, void* pred_arg);                                         // 0x20
};
struct ApplyTarget {
    bep<const ApplyTargetVt> vt;   // 0x00
    u8 _04[4];
    bep<void> flag_src;            // 0x08 → word at +4; bit 1 set skips apply
};

// Dinkumware tree header (pad / head / size) as embedded in Binder
struct TreeHead {
    u8 alloc_pad[4];
    bep<void> head;     // sentinel node
    be<u32> size;
};
GOWC_SIZE(TreeHead, 0x0c);

// tag object held by Binder (+0x20 shared_ptr); base vt 0x4d9bf0, derived 0x4d9bb0
struct BinderTag;
struct BinderTagVt {
    void (*dtor)(BinderTag* self);       // 0x00 0x2e53e0
    void (*destroy)(BinderTag* self);    // 0x04 0x2e53b0
    void (*_08)(BinderTag* self);        // 0x08
    void (*_0c)(BinderTag* self);        // 0x0c
    u32 (*_10)(BinderTag* self);         // 0x10 0x2e53f8 → 1
    void (*_14)(BinderTag* self);        // 0x14
};
struct BinderTag {
    bep<const BinderTagVt> vt;   // 0x00
    be<u32> _04;                 // 0x04
    be<u32> payload;             // 0x08 (0xdeaddead in the empty binder ctor)
};
GOWC_SIZE(BinderTag, 0x0c);
using PropMessage = BinderTag;   // name used by PropEntry builders (0x2dfda0 / 0x26c370)

extern const BinderTagVt g_binder_tag_base_vt;                 // 0x004d9bf0
extern const BinderTagVt g_binder_tag_vt;                      // 0x004d9bb0
extern const render::SharedCountVt g_binder_tag_count_vt;      // 0x004d9bd0
extern const render::SharedCountVt g_buffer_count_vt;          // 0x004d9b90 (a malloc'd bind buffer)

// timed-map node allocated as 0xe0; color at +0xd8, isnil at +0xd9 (value is 0xc8 at +0x10)
struct BinderTimedNode {
    bep<BinderTimedNode> left, parent, right;  // 0x00
    u8 _0c[4];                                 // pad to 8-byte value
    u8 value[0xc8];                            // 0x10
    u8 color;                                  // 0xd8
    u8 isnil;                                  // 0xd9
    u8 _da[6];                                 // pad alloc to 0xe0
};
GOWC_OFFSET(BinderTimedNode, color, 0xd8);
GOWC_OFFSET(BinderTimedNode, isnil, 0xd9);
GOWC_SIZE(BinderTimedNode, 0xe0);

// server+0x50 map node: two u64 keys + ApplyTarget*; isnil at +0x29
struct ServerKeyNode {
    bep<ServerKeyNode> left, parent, right;  // 0x00
    u8 _0c[4];
    be<u64> key0;                            // 0x10
    be<u64> key1;                            // 0x18
    bep<ApplyTarget> target;                 // 0x20
    u8 _24[4];
    u8 color;                                // 0x28
    u8 isnil;                                // 0x29
    u8 _2a[2];
};
GOWC_OFFSET(ServerKeyNode, key0, 0x10);
GOWC_OFFSET(ServerKeyNode, target, 0x20);
GOWC_OFFSET(ServerKeyNode, isnil, 0x29);

struct Binder {
    bep<void> server;                  // 0x00
    TreeHead timed_a;                  // 0x04 (head at +0x08, size at +0x0c)
    u8 flag_10;                        // 0x10
    u8 _11[3];
    TreeHead timed_b;                  // 0x14 (head at +0x18, size at +0x1c)
    render::SharedPtr<BinderTag> tag;  // 0x20 / 0x24
    be<u32> hook_count;                // 0x28
    // BinderHook hooks[] at +0x2c (inline; capacity owned by the concrete allocation)
};
GOWC_OFFSET(Binder, timed_a, 0x04);
GOWC_OFFSET(Binder, flag_10, 0x10);
GOWC_OFFSET(Binder, timed_b, 0x14);
GOWC_OFFSET(Binder, tag, 0x20);
GOWC_OFFSET(Binder, hook_count, 0x28);

inline BinderHook* binder_hooks(Binder* b) {
    return reinterpret_cast<BinderHook*>(reinterpret_cast<u8*>(b) + 0x2c);
}

void binder_tag_construct(BinderTag* self);                          // 0x2e52c8 / 0x2e52dc
void binder_tag_destruct(BinderTag* self);                          // 0x2e53e0 / 0x2e53ec
void binder_tag_destroy(BinderTag* self);                           // 0x2e53b0
u32 binder_tag_slot_10(BinderTag* self);                            // 0x2e53f8
BinderTag* binder_tag_read(s32 type_or_skip, u16 a, void* reader);  // 0x2e52f0

void binder_construct(Binder* self, void* server);                  // 0x2e10a0 / 0x2e1234
u32 binder_hooks_contains(Binder* self, const BinderHook* key);     // 0x2e0e50
void binder_hooks_erase(Binder* self, const BinderHook* key);       // 0x2e0ee0
void binder_hooks_insert(Binder* self, const BinderHook* key);      // 0x2e0fd0

void binder_try_apply(void* server_holder, ApplyTarget* target, PropEntry* prop,
                      void* ctx_a, void* ctx_b, void* pred_ctx);     // 0x2e0c80
void binder_dispatch_key(Binder* self, u64* key16, PropEntry* prop,
                         void* ctx_a, void* ctx_b, void* pred_ctx);  // 0x2e13c8

void binder_apply(Binder* self, PropEntry* prop, void* ctx_a, void* ctx_b, void* pred_ctx); // 0x2e197c
void binder_destruct(Binder* self);                              // 0x2e5028 / 0x2e5178
void binder_apply_tag_message(Binder* self, void* key_src);      // 0x2e3d28
void binder_flush_timed(Binder* self, f64 t_lo, f64 t_hi);       // 0x2e3e74
void timed_tree_clear(TreeHead* tree);

ApplyTarget* keymap_find(void* map, u64* key16);                 // 0x2e5400 / 0x2e54d4
void keymap_insert_if(void* host, void* item);                   // 0x2e55ac
void keymap_erase(void* map, u64* key16);                        // 0x2e57c0

// host for keymap_insert_if: vt slot 0 gates the insert; TreeHead lives at +4 (head at +8)
struct KeyMapHost;
struct KeyMapHostVt {
    u32 (*accept)(KeyMapHost* self, void* item);  // 0x00 non-zero → insert
};
struct KeyMapHost {
    bep<const KeyMapHostVt> vt;   // 0x00
    TreeHead map;                 // 0x04 (head at +0x08, size at +0x0c)
};
GOWC_OFFSET(KeyMapHost, map, 0x04);

// the mapped value of the binder's timed maps (0xb8): the property, its due time, the two context ids and
// the caller's condition string; built by 0x2e2f24 / 0x2e3628, destroyed as pred then prop
struct TimedPropBundle {
    PropEntry prop;             // 0x00
    be<f64> time;               // 0x70
    be<u64> ctx_a0;             // 0x78
    be<u64> ctx_a1;             // 0x80
    be<u64> ctx_b0;             // 0x88
    be<u64> ctx_b1;             // 0x90
    ps3std::string pred;        // 0x98
    u8 _b4[4];
};
GOWC_OFFSET(TimedPropBundle, time, 0x70);
GOWC_OFFSET(TimedPropBundle, pred, 0x98);
GOWC_SIZE(TimedPropBundle, 0xb8);

void timed_prop_bundle_construct(TimedPropBundle* dst, PropEntry* src, f64 time,
                                 const be<u64>* ctx_a, const be<u64>* ctx_b, void* pred);

}  // namespace gowc::component
