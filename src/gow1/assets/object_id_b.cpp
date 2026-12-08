// SuperMedo God of War Collection PC - decompiled GOW1: the Component id unit (// 0x271298-0x271864). An id is 16 bytes {hi, lo}: hi a running number, lo a kind word (0xfeed / 0xfade /
// 0). Two counters (0x52b948, 0x52b950, both from 1) number them. The rest are the id's forwarders onto the
// component server (argument order swapped: the id first). 0x2711ac (the registrar destructor's copy) is
// tagged in engine/lazy_registry.cpp.
#include "gow1/assets/component_server.h"

namespace gowc::assets {

namespace {
constexpr u64 kIdFade = 0xfffffffffffffadeull;   // li -0x522: an instance id
constexpr u64 kIdFeed = 0xfffffffffffffeedull;   // li -0x113

// 0x52b948 / 0x52b950: the next numbers (the zero vector each maker builds first is overwritten, not kept)
be<u64> g_id_counter_a{1};
be<u64> g_id_counter_b{1};

ComponentId make(be<u64>& counter, u64 lo) {
    ComponentId id;
    id.hi = u64(counter);
    id.lo = lo;
    counter = u64(counter) + 1;
    return id;
}

// the two guarded static zero ids (0x8102b0 / 0x8102c8: guard byte, then the 16-byte value; shared with
// engine/zero_vectors.cpp, which fills the same statics at start-up)
struct GuardedId {
    u8 guard;
    u8 _pad[7];
    ComponentId value;
};
GOWC_SIZE(GuardedId, 0x18);
}  // namespace

}  // namespace gowc::assets

extern "C" unsigned char g_008102b0[0x90];   // the zero-vectors unit (zero_vectors.cpp; s74: 0x90, its b[] / a[] alias g_008102e0..)

namespace gowc::assets {

// @gow1 00271298 @gow2 00326f80  an instance id (lo == 0xfade)
bool id_is_instance(const ComponentId* id) { return u64(id->lo) == kIdFade; }
// @gow1 002712bc @gow2 00326fa4  a 0xfeed id
bool id_is_feed(const ComponentId* id) { return u64(id->lo) == kIdFeed; }
// @gow1 002712e0 @gow2 00326fc8  a new 0xfeed id (first counter)
ComponentId* id_make_feed(ComponentId* out) { *out = make(g_id_counter_a, kIdFeed); return out; }
// @gow1 0027133c @gow2 00327024  a new plain id (first counter)
ComponentId* id_make_plain_a(ComponentId* out) { *out = make(g_id_counter_a, 0); return out; }
// @gow1 002713fc @gow2 003270e4  a new plain id (second counter)
ComponentId* id_make_plain_b(ComponentId* out) { *out = make(g_id_counter_b, 0); return out; }
// @gow1 00271458 @gow2 00327140  a new instance id (second counter, lo 0xfade)
ComponentId* id_make_instance(ComponentId* out) { *out = make(g_id_counter_b, kIdFade); return out; }

namespace {
const ComponentId* guarded_zero(GuardedId* g) {
    if (!g->guard) {
        g->value.hi = 0;
        g->value.lo = 0;
        g->guard = 1;
    }
    return &g->value;
}
}  // namespace
// @gow1 00271398 @gow2 00327080  the null id (the first static zero)
const ComponentId* id_null_a() { return guarded_zero(reinterpret_cast<GuardedId*>(g_008102b0)); }
// @gow1 002714b4 @gow2 0032719c  the null id (the second static zero)
const ComponentId* id_null_b() { return guarded_zero(reinterpret_cast<GuardedId*>(g_008102b0 + 0x18)); }

// ---- forwarders (two identical copies each)

// @gow1 00271520 @gow2 00327208 @gow1 00271558 @gow2 00327240  the server's type record for this id
component::ApplyTarget* id_find_type(ComponentId* id, ComponentServer* s) {
    return component::keymap_find(&s->types, reinterpret_cast<u64*>(id));
}
// @gow1 00271590 @gow2 00327278 @gow1 002715c4 @gow2 003272ac
component::Component* id_find_instance(const ComponentId* id, ComponentServer* s) {
    return server_find_instance(s, id);
}
// @gow1 002715f8 @gow2 003272e0 @gow1 0027162c @gow2 00327314
u32 id_find_instance_08(const ComponentId* id, ComponentServer* s) { return server_find_instance_08(s, id); }
// @gow1 00271660 @gow2 00327348 @gow1 00271694 @gow2 0032737c
s32 id_collect(const ComponentId* id, ComponentServer* s, ps3std::vector<bep<component::Component>>* out) {
    return s32(server_collect(s, id, out));
}
// @gow1 0027170c @gow2 003273f4 @gow1 00271740 @gow2 00327428
component::Component* id_find_filtered(const ComponentId* id, ComponentServer* s, ComponentFilter* f) {
    return server_find_filtered(s, id, f);
}
// @gow1 002716c8 @gow2 003273b0 @gow1 00271864 @gow2 0032754c  ... its word at +8 (0 without one)
u32 id_find_filtered_08(const ComponentId* id, ComponentServer* s, ComponentFilter* f) {
    component::Component* c = server_find_filtered(s, id, f);
    return c ? u32(reinterpret_cast<const be<u32>*>(c)[2]) : 0;
}
// @gow1 00271774 @gow2 0032745c @gow1 002717ec @gow2 003274d4
component::Component* id_find(const ComponentId* id, ComponentServer* s) { return server_find(s, id); }
// @gow1 002717a8 @gow2 00327490 @gow1 00271820 @gow2 00327508  ... its word at +8 (0 without one)
u32 id_find_08(const ComponentId* id, ComponentServer* s) {
    component::Component* c = server_find(s, id);
    return c ? u32(reinterpret_cast<const be<u32>*>(c)[2]) : 0;
}

}  // namespace gowc::assets
