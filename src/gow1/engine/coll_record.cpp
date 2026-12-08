// SuperMedo God of War Collection PC - decompiled GOW1: class 17's level records (collision). A payload
// whose 8 bytes at +8 are:
//   "BallHull"  a mesh resource, copied and remembered as the last one
//   "mCDbgHdr"  the debug half of that resource
//   "SheetHdr"  a sheet (triangles and quads) that becomes a CollisionObj
#include "gow1/engine/collision.h"
#include "gow1/engine/coll_sheet.h"
#include "engine/engine/sheet_cache.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <utility>

#include "engine/engine/coll_fields.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/object.h"
#include "gow1/render/video.h"   // (the GOWC_S47 aid)
#include "gow1/engine/frame_registry.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"
#include "sdk/ps3std/exception.h"
#include "sdk/ps3std/vector.h"

extern "C" {
extern gowc::bep<void> g_00563984;   // the default level
extern gowc::be<gowc::u32> g_00563a00;   // the view being drawn (the row of a sheet's bits)
extern const gowc::u8 g_00477140[];
extern gowc::u8 g_0052bbc0[0x2c];   // +0x28: the float max (far)  // 40 named bitfields ("bitfield0" ...)
}

namespace gowc::engine {

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap32s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32(p + i * 4);
}
void swap_vec4s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32s(p + i * 16, 4);
}

u16 load16(const u8* p) { return *reinterpret_cast<const be<u16>*>(p); }
void store16(u8* p, u16 v) { *reinterpret_cast<be<u16>*>(p) = v; }
u32 load32(const u8* p) { return *reinterpret_cast<const be<u32>*>(p); }
void store32(u8* p, u32 v) { *reinterpret_cast<be<u32>*>(p) = v; }
u32 word(const u8* p, u32 off) { return load32(p + off); }
u16 half(const u8* p, u32 off) { return load16(p + off); }

u32 rotl(u32 v, u32 n) { return (v << n) | (v >> (32 - n)); }

// FieldDesc / FieldSrc / FieldTable / kFieldMax moved to src/engine/engine/coll_fields.h

bep<FieldTable> g_coll_fields;           // @gow1 005639ec
be<u32> g_coll_bitfield1;                // @gow1 005639f4
be<u32> g_coll_bitfield2;                // @gow1 005639f8
be<u32> g_coll_bitfield3;                // @gow1 005639fc
bep<CollResource> g_last_ball_hull;      // @gow1 00563a04

be<u32>& level_word(void* level, u32 off) {
    return *reinterpret_cast<be<u32>*>(static_cast<u8*>(level) + off);
}

}  // namespace

u32 level_view_mask(ObjClass* lvl);                    // 0x15dbfc world_class.cpp
void level_view_mask_set(ObjClass* lvl, u32 bits, u32 keep);   // 0x15dc90

namespace {
void sheet_entered(CollShape* s);   // below
void sheet_view_begin(CollShape* s);
void sheet_view_pass(CollShape* s, u32 view_bits);
void sheet_view_none(CollShape* s, u32 view_bits);
void sheet_view_at(CollShape* s, Vec4 eye, u32 view_bits);
void sheet_destruct(CollShape* s);
void sheet_destroy(CollShape* s);
u32 sheet_kind(CollShape* s);
s32 sheet_hit_segment(CollShape* s, Vec4 from, Vec4 to);
s32 sheet_hit_swept_sphere(CollShape* s, Vec4 c, Vec4 m);
s32 sheet_no_point(CollShape* s, Vec4 p);
s32 sheet_no_collide(CollShape* s, CollShape* o, CollQuery* qa, CollQuery* qb);
s32 sheet_no_touch(CollShape* s, Vec4 c, f32 r);
void sheet_query_begin(CollShape* s, Vec4 at, f32 radius);
void sheet_query_end(CollShape* s);
void sheet_zones_rearm(CollShape* s);
void sheet_reset(CollShape* s);
void sheet_extent(CollShape* s, Vec4* min, Vec4* max);
void sheet_names_each(CollShape* s, u32 fn);
void sheet_levels_destroy(CollShape* s);
using ShapeSlot = void (*)(CollShape*);
}  // namespace

const CollShapeVt g_sheet_shape_vt = {   // @gow1 004d6048
    sheet_destruct, sheet_destroy, sheet_kind, shape_no_bounds, shape_no_joint, sheet_hit_segment, sheet_hit_sphere,
    sheet_hit_swept_sphere, sheet_no_point, sheet_no_collide, sheet_no_touch,
    sheet_query_begin, sheet_query_end, {sheet_zones_rearm, sheet_reset, reinterpret_cast<ShapeSlot>(sheet_extent),
                                                 reinterpret_cast<ShapeSlot>(sheet_names_each), sheet_entered, sheet_levels_destroy},
    sheet_view_begin, sheet_view_pass, sheet_view_none, sheet_view_at,
};

// @gow1 0013d360  the handler record copied into the instance's class 17 child (the child list entry points
// 0x14 into it); 1 if the instance has none (the level is not used)
s32 coll_handler_set(void*, const CollHandler* h) {
    u8* obj = h->object.get();
    if (!obj) return 1;
    const s32 index = s32(child_slot(17));
    const u32 at = *reinterpret_cast<be<u32>*>(obj + 0xb8 + 4 * index);
    if (at == 0 || at == 0x14) return 1;
    std::memcpy(ptr<u8>(at - 0x14) + 0x20, h, sizeof(CollHandler));
    return 0;
}

// @gow1 0013d1a4  an entered level's word (its _19c) appended to the default level's list (count at 0x1050,
// entries from 0x83c)
void level_push_entered(void* level, u32 value) {
    if (!value) return;
    const u32 n = level_word(level, 0x1050);
    level_word(level, 0x1050) = n + 1;
    level_word(level, 0x83c + 4 * n) = value;
}

// @gow1 0013d1d4  an entered level's word taken off the default level's list (the later ones move down);
// the count drops by one even when the word is not there (then the entry after the last is cleared)
void level_pop_entered(void* level, u32 value) {
    if (!value) return;
    const s32 n = s32(level_word(level, 0x1050));
    s32 at = 0;   // the entry cleared
    if (n > 0) {
        s32 i = 0;
        while (i < n && u32(level_word(level, 0x83c + 4 * u32(i))) != value) ++i;
        if (i < n) {
            for (s32 k = i + 1; k < n; ++k) level_word(level, 0x83c + 4 * u32(k - 1)) = u32(level_word(level, 0x83c + 4 * u32(k)));
            at = n - 1;
        } else {
            at = n;
        }
    }
    level_word(level, 0x1050) = u32(n - 1);
    level_word(level, 0x83c + 4 * u32(at)) = 0;
}

// @gow1 0013d544  the entered levels' entries of `of` (null: all): their object (+0x48) told (slot 0x44)
void level_entered_notify(void* level, void* of) {
    for (s32 i = 0; i < s32(level_word(level, 0x1050)); ++i) {
        u8* e = ptr<u8>(u32(level_word(level, 0x83c + 4 * i)));
        if (of && u32(level_word(e, 0x4c)) != addr_of(of)) continue;
        vcall<void>(ptr<void>(u32(level_word(e, 0x48))), 17);
    }
}

// level_note_resource (0x13d2b0) and level_bitfield_offset (0x13d9d0) moved to
// src/engine/engine/coll_fields.cpp

// @gow1 0013e948  the default level's field table, and the four well-known bitfield offsets
void level_bind_coll_fields() {
    void* level = g_00563984.get();
    FieldTable* t = g_coll_fields.get();
    u32 n = 0;
    u8* first = nullptr;
    if (t && t->fields.first) {
        first = reinterpret_cast<u8*>(t->fields.first.get());
        n = t->fields.size();
    }
    level_word(level, 0x106c) = n;
    level_word(level, 0x1070) = addr_of(first);
    g_coll_material_flags = level_bitfield_offset(level, "bitfield0");
    g_coll_bitfield1 = level_bitfield_offset(level, "bitfield1");
    g_coll_bitfield2 = level_bitfield_offset(level, "bitfield2");
    g_coll_bitfield3 = level_bitfield_offset(level, "bitfield3");
}

namespace {

// field_table_init (0x1d3a3c) and field_payload_swap (0x1d3988) moved to
// src/engine/engine/coll_fields.cpp

// @gow1 001d4edc
void ball_hull_swap(u8* p) {
    for (u32 off : {0x04u, 0x10u, 0x14u, 0x18u, 0x1cu, 0x20u, 0x24u, 0x28u, 0x2cu, 0x30u, 0x34u, 0x38u, 0x3cu,
                    0x40u, 0x44u, 0x48u, 0x4cu, 0x50u, 0x54u, 0x58u, 0x5cu, 0x60u, 0x64u})
        swap32(p + off);
}

// @gow1 001d4708
void dbg_hdr_swap(u8* p) {
    for (u32 off : {0x0cu, 0x10u, 0x14u, 0x18u, 0x1cu}) swap32(p + off);
}

// @gow1 001d4924
void sheet_hdr_swap(u8* p) {
    for (u32 off = 0x0c; off <= 0x34; off += 4) swap32(p + off);
    for (u32 off = 0x38; off <= 0x3e; off += 2) swap16(p + off);
    swap32(p + 0x40);
    for (u32 off = 0x44; off <= 0x62; off += 2) swap16(p + off);
    for (u32 off = 0x64; off <= 0x8c; off += 4) swap32(p + off);
}

// packed_flag_swap (0x1d46e0), word3_swap (0x1d48a0) and packed8_swap (0x1d47d0) moved to
// src/engine/engine/coll_fields.cpp

// @gow1 001d5294  six packed halfwords (a quad)
void packed12_swap(u8* p) {
    const u16 a = load16(p);
    const u16 b = load16(p + 2);
    store16(p, static_cast<u16>((a & 0x0fff) | ((a & 0x0f00) << 4)));
    const u16 bs = static_cast<u16>(b >> 8 | b << 8);
    store16(p + 2, static_cast<u16>((b & 0x000f) | ((bs << 4) & 0xfff0)));
    swap16(p + 4);
    swap16(p + 6);
    swap16(p + 8);
    swap16(p + 10);
}

// @gow1 001d5334  five packed halfwords (a triangle)
void packed10_swap(u8* p) {
    const u16 a = load16(p);
    const u16 b = load16(p + 2);
    store16(p, static_cast<u16>((a & 0x0fff) | ((a & 0x0f00) << 4)));
    const u16 bs = static_cast<u16>(b >> 8 | b << 8);
    store16(p + 2, static_cast<u16>((b & 0x000f) | ((bs << 4) & 0xfff0)));
    swap16(p + 4);
    swap16(p + 6);
    swap16(p + 8);
}

// F3 and SheetShape: coll_sheet.h
void plane_from_points(Vec4* out, const F3& a, const F3& b, const F3& c) {
    const f32 ax = a.x, ay = a.y, az = a.z;
    const f32 nx = (f32(b.y) - ay) * (f32(c.z) - az) - (f32(b.z) - az) * (f32(c.y) - ay);
    const f32 ny = (f32(b.z) - az) * (f32(c.x) - ax) - (f32(b.x) - ax) * (f32(c.z) - az);
    const f32 nz = (f32(b.x) - ax) * (f32(c.y) - ay) - (f32(b.y) - ay) * (f32(c.x) - ax);
    f32 len = std::sqrt(nx * nx + ny * ny + nz * nz);
    f32 x = nx, y = ny, z = nz;
    if (len != 0.0f) {
        len = 1.0f / len;
        x *= len;
        y *= len;
        z *= len;
    }
    out->x = x;
    out->y = y;
    out->z = z;
    out->w = -(z * az + x * ax + y * ay);
}


// @gow1 001aaab0  a sheet's name `i` (p6c, 0x18 bytes each) bound once: the level already made from the definition
// of that name, else one made from it
void sheet_link(SheetShape* s, s32 i) {
    be<u32>& slot = s->linked[i];
    if (u32(slot)) return;
    const char* name = reinterpret_cast<const char*>(s->p6c.get()) + 0x18 * i;
    if (u32 def = frame_find(current_frame(), name)) {
        const u32 made = *ptr<be<u32>>(def + 0x18);
        slot = made ? made - 4 : 0;
        if (u32(slot)) return;
    } else {
        slot = 0;
    }
    const u32 def = frame_find(current_frame(), name);
    if (!def) return;
    auto* d = ptr<ObjDef>(def);
    ObjClass* c = g_006cffd0[obj_class(d->id)].get();
    ObjHdr* o = c->vt->create(c, d);
    slot = o ? addr_of(o) - 4 : 0;
}

// @gow1 001aabec  slot 0x44 of the sheet's table: its level entered, its names bound in the level's frame
void sheet_entered(CollShape* cs) {
    auto* s = static_cast<SheetShape*>(cs);
    auto* lvl = static_cast<ObjClass*>(s->world_level.get());
    ObjClass* lc = obj_class_of(&lvl->hdr);
    lc->vt->slot_40(lc, &lvl->hdr);
    const s32 n = u16(s->n70);
    for (s32 i = 0; i < n; ++i) sheet_link(s, i);
    ObjClass* world = g_006cffd0[27].get();
    world->vt->slot_44(world);
}

// @gow1 001a7774  slot 0x60: no name seen yet this pass
void sheet_view_begin(CollShape* cs) { static_cast<SheetShape*>(cs)->_150 = 0; }

ObjClass* sheet_linked(SheetShape* s, s32 i) { return ptr<ObjClass>(u32(s->linked[i])); }

// enter / leave the sheet's level (around the passes over its names)
void sheet_level_enter(SheetShape* s) {
    auto* lvl = static_cast<ObjClass*>(s->world_level.get());
    ObjClass* lc = obj_class_of(&lvl->hdr);
    lc->vt->slot_40(lc, &lvl->hdr);
}
void sheet_level_leave() {
    ObjClass* world = g_006cffd0[27].get();
    world->vt->slot_44(world);
}

// @gow1 001a8c40  name `i` not seen by the views `bits`: those bits cleared from its level's view mask, and
// the level deactivated once no view sees it (only a level already made: none is made here)
void sheet_hide(SheetShape* s, s32 i, u32 bits) {
    be<u32>& slot = s->linked[i];
    if (!u32(slot)) {
        const char* name = reinterpret_cast<const char*>(s->p6c.get()) + 0x18 * i;
        const u32 def = frame_find(current_frame(), name);
        const u32 made = def ? u32(*ptr<be<u32>>(def + 0x18)) : 0;
        slot = made ? made - 4 : 0;
        if (!u32(slot)) return;
    }
    level_view_mask_set(sheet_linked(s, i), 0, ~bits);
    ObjClass* l = sheet_linked(s, i);
    if ((u16(l->hdr.state) & kObjStateActive) == 0) return;
    if (level_view_mask(l) != 0) return;
    ObjClass* c = obj_class_of(&l->hdr);
    c->vt->deactivate(c, &l->hdr);
}

// port debug aid (GOWC_S47=1): a sheet's names (seen, active, view mask) printed when they change
void s47_sheet_log(SheetShape* s, u32 bits) {
    static u32 sheets[8];
    static char last[8][2048];
    s32 k = 0;
    while (k < 8 && sheets[k] && sheets[k] != addr_of(s)) ++k;
    if (k == 8) return;
    sheets[k] = addr_of(s);
    char buf[2048];
    s32 at = std::snprintf(buf, sizeof buf, "seen %llx:", (unsigned long long)u64(s->_150));
    const s32 n = u16(s->n70);
    for (s32 i = 0; i < n && at < 1900; ++i) {
        const char* name = reinterpret_cast<const char*>(s->p6c.get()) + 0x18 * i;
        ObjClass* l = sheet_linked(s, i);
        if (!l) { at += std::snprintf(buf + at, sizeof buf - at, " %s=-", name); continue; }
        at += std::snprintf(buf + at, sizeof buf - at, " %s=%c%x", name, (u16(l->hdr.state) & kObjStateActive) ? 'A' : 'i',
                            level_view_mask(l));
    }
    if (std::strcmp(buf, last[k]) == 0) return;
    std::memcpy(last[k], buf, sizeof buf);
    std::fprintf(stderr, "s47sheet: f %u sheet %08x bits %x %s\n", u32(s32(render::g_video.frame)), addr_of(s), bits, buf);
}

// @gow1 001aacc4  slot 0x64: the names seen this pass (bits of _150) made, activated and given the views
// `bits`; the others hidden from them
void sheet_view_pass(CollShape* cs, u32 bits) {
    auto* s = static_cast<SheetShape*>(cs);
    sheet_level_enter(s);
    const s32 n = u16(s->n70);
    for (s32 i = 0; i < n; ++i) {
        // (slw: 0 for names 32 and up)
        if ((u64(s->_150) & u64(s64(s32((i & 0x20) ? 0u : 1u << (i & 31))))) == 0) {
            if (bits) sheet_hide(s, i, bits);
            continue;
        }
        sheet_link(s, i);
        ObjClass* l = sheet_linked(s, i);
        if (!l) continue;
        if ((u16(l->hdr.state) & kObjStateActive) == 0) {
            ObjClass* c = obj_class_of(&l->hdr);
            c->vt->activate(c, &l->hdr);
        }
        if (!bits) continue;
        if (bits & level_view_mask(l)) continue;
        level_view_mask_set(l, bits, 0xffffffffu);
    }
    sheet_level_leave();
    if (std::getenv("GOWC_S47")) s47_sheet_log(s, bits);   // port debug aid
}

// @gow1 001aa9c4  slot 0x68 (no camera): every name hidden from the views `bits`
void sheet_view_none(CollShape* cs, u32 bits) {
    auto* s = static_cast<SheetShape*>(cs);
    sheet_level_enter(s);
    const s32 n = u16(s->n70);
    for (s32 i = 0; i < n; ++i) sheet_hide(s, i, bits);
    sheet_level_leave();
}

// the PPU's slw: 0 for shifts of 32 and up
u32 slw1(u32 n) { return (n & 0x20) ? 0 : 1u << (n & 31); }

// @gow1 001a71bc  bit `bit` set in the sheet's bits: in the drawn view's row, or (all) in all 32 rows
void sheet_bit_set(SheetShape* s, s32 bit, s32 all) {
    u8* bits = s->bits.get();
    if (!bits) return;
    const u8 m = u8(1u << (bit & 7));
    const s32 byte = bit >> 3;
    if (!all) {
        bits[u32(s->bit_bytes) * u32(g_00563a00) + u32(byte)] |= m;
        return;
    }
    for (u32 row = 0; row < 32; ++row) bits[row * u32(s->bit_bytes) + u32(byte)] |= m;
}

// @gow1 001a7250  (cleared)
void sheet_bit_clear(SheetShape* s, s32 bit, s32 all) {
    u8* bits = s->bits.get();
    if (!bits) return;
    const u8 m = u8(1u << (bit & 7));
    const s32 byte = bit >> 3;
    if (!all) {
        bits[u32(s->bit_bytes) * u32(g_00563a00) + u32(byte)] &= u8(~m);
        return;
    }
    for (u32 row = 0; row < 32; ++row) bits[row * u32(s->bit_bytes) + u32(byte)] &= u8(~m);
}

// @gow1 001a72e4  past a zone record of `type` holding `count` entries (u16s for 0-3, 26 bytes for 4,
// 24 for 5-7)
u32 zone_record_skip(u32 p, u32 type, u32 count) {
    if (type > 7) return p;
    if (type < 4) return p + ((count << 1) & 0x1fffe);
    if (type == 4) return p + u16(count) * 0x1a;
    return p + u16(count) * 0x18;
}

// a filter on the zone records (g_coll_query +0x1c): nonzero skips the record, the cursor at its entries
using ZoneFilter = u32(u32 ctx, u32 type, u32 count, be<u32>* cursor);

}  // namespace

// @gow1 001a7368  the zone list `list` (in u16s in the record words) applied, but not its record types in
// `skip_kinds`: 0 sets its bits, 1 clears them, 2 marks names seen (_150), 3 unmarks them. A list with bit 0
// in its header is applied once (bit 1); bit 2 means all 32 rows of the bits. ctx nonzero: filtered.
// (types 4-7 are only stepped over when skipped)
void sheet_zone_apply(SheetShape* s, u32 ctx, u32 list, u32 /*view_bits*/, u32 skip_kinds) {
    be<u32> at = addr_of(s->p68.get()) + (list << 1);
    auto* head = ptr<be<u16>>(u32(at));
    u32 hdr = *head;
    if (hdr & 1) {
        if (hdr & 2) return;
        hdr |= 2;
        *head = u16(hdr);
    }
    at = u32(at) + 2;
    const u32 records = *ptr<be<u16>>(u32(at));
    ZoneFilter* filter = nullptr;
    if (ctx) filter = (*reinterpret_cast<bfn<ZoneFilter>*>(&g_coll_query._10[3])).get();
    if (!records) return;
    const s32 all = s32(hdr & 4);
    at = u32(at) + 2;
    auto next = [&] {
        const u32 v = *ptr<be<u16>>(u32(at));
        at = u32(at) + 2;
        return v;
    };
    for (u32 r = 0; r != records; r = u16(r + 1)) {
        const u32 type = next();
        const u32 count = next();
        if (filter && filter(ctx, type, count, &at)) continue;
        if (slw1(type) & skip_kinds) {
            at = zone_record_skip(u32(at), type, count);
            continue;
        }
        switch (type) {
        case 0:
            for (u32 k = 0; k != count; k = u16(k + 1)) sheet_bit_set(s, s32(next()), all);
            break;
        case 1:
            for (u32 k = 0; k != count; k = u16(k + 1)) sheet_bit_clear(s, s32(next()), all);
            break;
        case 2:
            for (u32 k = 0; k != count; k = u16(k + 1)) s->_150 = u64(s->_150) | u64(s64(s32(slw1(next()))));
            break;
        case 3:
            for (u32 k = 0; k != count; k = u16(k + 1)) s->_150 = u64(s->_150) & ~u64(s64(s32(slw1(next()))));
            break;
        default:
            break;
        }
    }
}

namespace {

struct SheetZoneBox {
    be<f32> min[3];   // 0x00
    be<f32> max[3];   // 0x0c
    be<u32> list;     // 0x18 its zone list (in u16s in the record words)
};
GOWC_SIZE(SheetZoneBox, 0x1c);

// @gow1 001aa7c4  slot 0x6c: the zone lists of the boxes holding the eye applied, first their unmarking
// (type 3), then the rest
void sheet_view_at(CollShape* cs, Vec4 eye, u32 bits) {
    auto* s = static_cast<SheetShape*>(cs);
    const f32 x = eye.x, y = eye.y, z = eye.z;
    sheet_level_enter(s);
    const s32 n = u16(*reinterpret_cast<be<u16>*>(s->data.get() + 0x5c));
    if (std::getenv("GOWC_S47")) {   // port debug aid (GOWC_S47=1): the sheet's zone boxes (once) and the ones holding the eye
        static u32 dumped[16];
        s32 k = 0;
        while (k < 16 && dumped[k] && dumped[k] != addr_of(s)) ++k;
        auto* boxes = reinterpret_cast<SheetZoneBox*>(s->p8c.get());
        if (k < 16 && !dumped[k]) {
            dumped[k] = addr_of(s);
            for (s32 i = 0; i < n; ++i) {
                const SheetZoneBox& b = boxes[i];
                const u8* lp = s->p68.get() + (u32(b.list) << 1);
                std::fprintf(stderr, "s47box: sheet %08x %d [%.1f %.1f %.1f]-[%.1f %.1f %.1f] list %x hdr %x recs %u\n", addr_of(s), i,
                             f32(b.min[0]), f32(b.min[1]), f32(b.min[2]), f32(b.max[0]), f32(b.max[1]), f32(b.max[2]), u32(b.list),
                             u32(*reinterpret_cast<const be<u16>*>(lp)), u32(*reinterpret_cast<const be<u16>*>(lp + 2)));
                const u8* r = lp + 4;
                const u32 nrec = *reinterpret_cast<const be<u16>*>(lp + 2);
                for (u32 q = 0; q < nrec; ++q) {
                    const u32 ty = *reinterpret_cast<const be<u16>*>(r), cnt = *reinterpret_cast<const be<u16>*>(r + 2);
                    r += 4;
                    std::fprintf(stderr, "s47rec:   type %u count %u:", ty, cnt);
                    if (ty < 4) {
                        for (u32 j = 0; j < cnt && j < 24; ++j) std::fprintf(stderr, " %u", u32(*reinterpret_cast<const be<u16>*>(r + 2 * j)));
                        r += 2 * cnt;
                    } else {
                        r = ptr<u8>(zone_record_skip(addr_of(r), ty, cnt));
                    }
                    std::fprintf(stderr, "\n");
                }
            }
        }
        u32 in = 0;
        for (s32 i = 0; i < n && i < 32; ++i) {
            const SheetZoneBox& b = boxes[i];
            if (f32(b.min[0]) <= x && f32(b.max[0]) >= x && f32(b.min[1]) <= y && f32(b.max[1]) >= y && f32(b.min[2]) <= z &&
                f32(b.max[2]) >= z)
                in |= 1u << i;
        }
        static u32 last_in[16];
        if (k < 16 && (last_in[k] != in || (u32(render::g_video.frame) % 600) == 0)) {
            last_in[k] = in;
            std::fprintf(stderr, "s47at: f %d sheet %08x eye %.1f %.1f %.1f in %x\n", s32(render::g_video.frame), addr_of(s), x, y, z, in);
        }
    }
    for (s32 pass = 0; pass < 2; ++pass) {
        const u32 skip = pass ? 8u : ~8u;
        auto* boxes = reinterpret_cast<SheetZoneBox*>(s->p8c.get());
        for (s32 i = 0; i < n; ++i) {
            const SheetZoneBox& b = boxes[i];
            if (!(f32(b.min[0]) <= x) || !(f32(b.max[0]) >= x)) continue;
            if (!(f32(b.min[1]) <= y) || !(f32(b.max[1]) >= y)) continue;
            if (!(f32(b.min[2]) <= z) || !(f32(b.max[2]) >= z)) continue;
            sheet_zone_apply(s, 0, u32(b.list), bits, skip);
        }
    }
    sheet_level_leave();
}

// @gow1 001ac630 @gow1 001abe8c
void sheet_construct(SheetShape* s, u8* src, CollisionObj* owner, u32 keep) {
    s->vt = &g_coll_shape_vt;
    s->owner = owner;
    s->vt = &g_sheet_shape_vt;
    if (!keep) {
        const u32 size = word(src, 0x0c);
        u8* copy = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 8));
        s->data = copy;
        std::memcpy(copy, src, size);
    } else {
        s->data = src;
    }
    u8* d = s->data.get();
    s->p64 = d + word(d, 0x64);
    s->p68 = d + word(d, 0x68);
    s->p6c = d + word(d, 0x6c);
    s->p70 = d + word(d, 0x70);
    s->p74 = d + word(d, 0x74);
    s->p78 = d + word(d, 0x78);
    s->tris = d + word(d, 0x7c);
    s->quads = d + word(d, 0x80);
    s->verts = reinterpret_cast<F3*>(d + word(d, 0x84));
    s->p8c = d + word(d, 0x8c);
    level_note_resource(g_00563984.get(), word(src, 0x10));
    level_bind_coll_fields();
    s->n70 = static_cast<u16>((s->p70.get() - s->p6c.get()) / 0x18);
    for (auto& z : s->linked) z = 0;
    s->_150 = 0;
    ObjClass* world = g_006cffd0[27].get();
    void* level = ptr<void>(world->vt->slot_48(world));
    s->world_level = level;
    *reinterpret_cast<bep<CollisionObj>*>(static_cast<u8*>(level) + 0x19c) = owner;

    d = s->data.get();
    const u16 stride = half(d, 0x50);
    const u16 nbits = half(d, 0x54);
    if (stride == 0) s->_3c = half(d, 0x4c);
    else s->_3c = static_cast<u32>((s->p74.get() - s->p70.get()) / stride);
    const u32 nbytes = static_cast<u32>(s32(u32(nbits) + 7) >> 3);
    s->bit_bytes = nbytes;
    if (nbits == 0) {
        s->bits = nullptr;
    } else {
        u8* bits = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), u32(nbytes) << 5, 8));
        s->bits = bits;
        std::memset(bits, 0xff, u32(nbytes) << 5);
    }
    s->_40 = 0;
    s->tri_planes = nullptr;
    s->quad_planes = nullptr;

    const u16 ntri = half(src, 0x46);
    if (ntri) {
        auto* planes = static_cast<Vec4*>(mem::heap_alloc(mem::heap_current(), u32(ntri) << 4, 0x10));
        s->tri_planes = planes;
        u8* rec = s->tris.get();
        F3* verts = s->verts.get();
        for (u32 i = 0; i < ntri; ++i) {
            const u16 ia = load16(rec + 4), ib = load16(rec + 6), ic = load16(rec + 8);
            plane_from_points(&planes[i], verts[ia], verts[ib], verts[ic]);
            if (ia == ib || ia == ic || ib == ic) store16(rec + 8, 0xffff);
            rec += 10;
        }
    }

    const u16 nquad = half(src, 0x48);
    if (nquad) {
        auto* planes = static_cast<Vec4*>(mem::heap_alloc(mem::heap_current(), u32(nquad) << 4, 0x10));
        s->quad_planes = planes;
        u8* rec = s->quads.get();
        F3* verts = s->verts.get();
        for (u32 i = 0; i < nquad; ++i) {
            u16 a = load16(rec + 4), b = load16(rec + 6), c = load16(rec + 8), e = load16(rec + 10);
            u32 n = 0;
            if (a == b) {
                n = 1;
                store16(rec + 6, c);
                store16(rec + 8, e);
                store16(rec + 10, 0xffff);
                b = c;
                c = e;
                e = 0xffff;
                if (a != c) {
                    if (b == c) goto collapse_c;
                    if (a == e) goto collapse_e;
                    if (b == e || c == e) goto collapse_e;
                    goto emit;
                }
            collapse_c:
                n += 1;
                store16(rec + 8, load16(rec + 10));
                store16(rec + 10, 0xffff);
                if (a == e) goto collapse_e;
                if (b == e || c == e) goto collapse_e;
                goto emit;
            }
            if (a == c) goto collapse_c;
            if (b == c) goto collapse_c;
            if (a == e) goto collapse_e;
            if (b == e || c == e) {
            collapse_e:
                n += 1;
                store16(rec + 10, 0xffff);
                if (n > 1) {
                    store16(rec + 8, 0xffff);
                    rec += 12;
                    continue;
                }
                goto emit;
            }
        emit:
            if (n > 1) {
                store16(rec + 8, 0xffff);
            } else if (n == 0) {
                // the plane of the diagonals: (C - A) x (E - B), through A
                const F3 &A = verts[a], &B = verts[b], &C = verts[c], &E = verts[e];
                const f32 ax = A.x, ay = A.y, az = A.z;
                const f32 cx = f32(C.x) - ax, cy = f32(C.y) - ay, cz = f32(C.z) - az;
                const f32 ex = f32(E.x) - f32(B.x), ey = f32(E.y) - f32(B.y), ez = f32(E.z) - f32(B.z);
                f32 nx = cy * ez - cz * ey;
                f32 ny = cz * ex - cx * ez;
                f32 nz = cx * ey - cy * ex;
                f32 len = std::sqrt(nx * nx + ny * ny + nz * nz);
                if (len != 0.0f) {
                    len = 1.0f / len;
                    nx *= len;
                    ny *= len;
                    nz *= len;
                }
                planes[i].x = nx;
                planes[i].y = ny;
                planes[i].z = nz;
                planes[i].w = -(nz * az + (nx * ax + ny * ay));
            } else {   // collapsed to a triangle: its three corners in order
                const u16 ia = load16(rec + 4), ib = load16(rec + 6), ic = load16(rec + 8);
                plane_from_points(&planes[i], verts[ia], verts[ib], verts[ic]);
            }
            rec += 12;
        }
    }
}

// ---- the sheet's kd tree and its face cache (segment tests) ----
//
// p64 is a kd tree of 8-byte nodes. An inner node: bit 31 clear, bits 29-30 the split axis (x, y, z), its low
// halfword the far child (the near one is the next node), +4 the split (f32). A leaf: bit 31 set, bits 7-30 its
// first entry in p78 (a list of u16 face entries: bit 15 quad, the rest the index into tris / quads), +4 (u16)
// the number of faces.
//
// The faces of a leaf are unpacked into a cache of 128 blocks of 16 faces, picked by the leaf node's address.

// SheetFace, SheetCacheBlock, g_sheet_cache, the kFace* bits, sheet_cache_clear,
// sheet_cache_forget and sheet_face_hit moved to src/engine/engine/sheet_cache.{h,cpp} (GOW2 shares them)

f32 coll_far() { return *reinterpret_cast<const be<f32>*>(g_0052bbc0 + 0x28); }

SheetFace& cached_face(u32 slot, u32 i) { return sheet_cached_face(slot, i); }

}  // namespace

// @gow1 001a64d0  the kind of a face entry: 0 triangle, 1 quad, 2 a quad with three corners, 3 no face
u32 sheet_face_kind(SheetShape* s, const be<u16>* entry) {
    const u32 e = *entry;
    const u32 i = e & 0x7fff;
    if (!(e & 0x8000)) return half(s->tris.get() + i * 10, 8) == 0xffff ? 3 : 0;
    const u8* q = s->quads.get() + i * 12;
    if (half(q, 8) == 0xffff) return 3;
    if (half(q, 10) == 0xffff) return 2;
    return 1;
}

namespace {

void corner_set(Vec4& d, const F3& v) {
    d.x = f32(v.x);
    d.y = f32(v.y);
    d.z = f32(v.z);
    d.w = 1.0f;
}

struct Bounds {
    f32 mn[4], mx[4];
    void grow(const Vec4& v) {
        const f32 c[4] = {v.x, v.y, v.z, v.w};
        for (int k = 0; k < 4; ++k) {
            mn[k] = mn[k] < c[k] ? mn[k] : c[k];
            mx[k] = mx[k] > c[k] ? mx[k] : c[k];
        }
    }
};

// the face word's 0x2000 / 0x1000 into bits 27 / 26
u32 face_bits(u32 flags, u32 face_word) {
    return (flags & ~0x0c000000u) | (((face_word >> 13) & 1) << 27) | (((face_word >> 12) & 1) << 26);
}

// @gow1 001a6700  a leaf's faces unpacked into its cache blocks (owned by `owner`), and its bounds
void sheet_cache_leaf(SheetShape* s, CollShape* owner, u8* node) {
    const u32 slot = (addr_of(node) >> 2) & 0x7f;
    const u32 count = half(node, 4);
    const u32 blocks = (count + 0x10) >> 4;
    for (u32 k = 0; k < blocks; ++k) {
        SheetCacheBlock& b = g_sheet_cache[(slot + k) & 0x7f];
        b.owner = owner;
        b.node = addr_of(node);
    }
    const f32 big = coll_far();
    Bounds bb{{big, big, big, big}, {-big, -big, -big, -big}};
    if (count) {
        const u32 first = (word(node, 0) >> 7) & 0xffffff;
        // the PS3 keeps these in registers from face to face: a skipped face (kind 3) copies the corners of the
        // one before, a kind 2 keeps its flag bits 0-28; before the first face they hold the caller's leftovers
        u32 flags = 0;
        u32 ia = 0, ib = 0, ic = 0;
        F3* verts = s->verts.get();
        for (u32 i = 0; i < count; ++i) {
            auto* entry = reinterpret_cast<be<u16>*>(s->p78.get() + ((first << 1) + 2 * i));
            const u32 idx = *entry & 0x7fff;
            SheetFace& f = cached_face(slot, i);
            const u32 kind = sheet_face_kind(s, entry);
            if (kind == 1) {
                const u8* q = s->quads.get() + idx * 12;
                f.material = addr_of(s->p70.get()) + (u32(half(q, 2)) >> 4) * u32(s->_3c);
                ia = half(q, 4);
                ib = half(q, 6);
                ic = half(q, 8);
                corner_set(f.v[3], verts[half(q, 10)]);
                bb.grow(f.v[3]);
                f.plane = s->quad_planes.get()[idx];
                flags = face_bits((flags & 0x1fffffff) | kFaceQuad, half(q, 0));
            } else if (kind == 0) {
                const u8* t = s->tris.get() + idx * 10;
                f.material = addr_of(s->p70.get()) + (u32(half(t, 2)) >> 4) * u32(s->_3c);
                ia = half(t, 4);
                ib = half(t, 6);
                ic = half(t, 8);
                f.plane = s->tri_planes.get()[idx];
                flags = face_bits(flags & 0x1fffffff, half(t, 0));
            } else if (kind == 2) {
                const u8* q = s->quads.get() + idx * 12;
                f.material = addr_of(s->p70.get()) + (u32(half(q, 2)) >> 4) * u32(s->_3c);
                ia = half(q, 4);
                ib = half(q, 6);
                ic = half(q, 8);
                f.plane = s->quad_planes.get()[idx];
                flags &= 0x1fffffff;
            } else {
                flags = (flags & 0x1fffffff) | kFaceNone;
            }
            f.flags = flags;
            corner_set(f.v[0], verts[u16(ia)]);
            corner_set(f.v[1], verts[u16(ib)]);
            corner_set(f.v[2], verts[u16(ic)]);
            bb.grow(f.v[0]);
            bb.grow(f.v[1]);
            bb.grow(f.v[2]);
        }
    }
    SheetCacheBlock& b = g_sheet_cache[slot];
    b.min.x = bb.mn[0];
    b.min.y = bb.mn[1];
    b.min.z = bb.mn[2];
    b.min.w = bb.mn[3];
    b.max.x = bb.mx[0];
    b.max.y = bb.mx[1];
    b.max.z = bb.mx[2];
    b.max.w = bb.mx[3];
}

// (sheet_face_hit 0x1a6ea4: src/engine/engine/sheet_cache.cpp)

// @gow1 001a8fec  slot 0x14: the segment from -> to through the sheet's kd tree, front to back from the node
// query_begin found. Query flag 4: only the zone faces, whose zone lists are applied (filtered through the
// query); else the solid faces are reported, and with flag 2 (nearest) the search stops after the first leaf
// holding a hit, keeping the nearest one inside that leaf's span.
s32 sheet_hit_segment(CollShape* cs, Vec4 from, Vec4 to) {
    auto* s = static_cast<SheetShape*>(cs);
    const f32 fx = from.x, fy = from.y, fz = from.z;
    const f32 inv_y = 1.0f / (f32(to.y) - fy);
    const f32 inv_z = 1.0f / (f32(to.z) - fz);
    const f32 inv_x = 1.0f / (f32(to.x) - fx);
    const u32 qflags = g_coll_query.flags;
    const bool zones = (qflags & kCollQuerySkipMesh) != 0;
    f32 best = coll_far();
    g_coll_hit.t = best;
    const bool nearest = zones ? false : (qflags & 2) != 0;
    const bool has_report = g_coll_query.report.get() != nullptr;

    struct Pending {
        f32 t_min, t_max;
        u16 node;
    };
    Pending stack[50];   // the PS3's 0x260-byte stack buffer, unchecked
    s32 depth = 0;
    f32 t_min = 0.0f, t_max = 1.0f;
    u32 node = u16(s->_40);
    s32 result = 0;
    // the nearest hit so far (the PS3 leaves all but the material uninitialized until one is kept)
    Vec4 best_point{}, best_normal{};
    u32 best_material = 0;

    for (;;) {
        u8* n = s->p64.get() + u16(node) * 8;
        while (s32(word(n, 0)) >= 0) {
            const u32 axis = (word(n, 0) >> 29) & 3;
            const f32 split = *reinterpret_cast<const be<f32>*>(n + 4);
            f32 a, t;
            if (axis == 0) {
                a = fx;
                t = inv_x * (split - fx);
            } else if (axis == 1) {
                a = fy;
                t = inv_y * (split - fy);
            } else {
                a = fz;
                t = inv_z * (split - fz);
            }
            u32 near_child, far_child;
            if (a <= split) {
                near_child = node + 1;
                far_child = half(n, 2);
            } else {
                near_child = half(n, 2);
                far_child = node + 1;
            }
            if (t_max < t || t < 0.0f) {
                node = near_child;
            } else if (t_min > t) {
                node = far_child;
            } else {
                stack[depth++] = {t, t_max, u16(far_child)};
                node = near_child;
                t_max = t;
            }
            n = s->p64.get() + u16(node) * 8;
        }

        // a leaf: its faces cached unless all its blocks still hold them
        const u32 slot = (addr_of(n) >> 2) & 0x7f;
        const u32 count = half(n, 4);
        const u32 blocks = (count + 0x10) >> 4;
        for (u32 k = 0; k < blocks; ++k) {
            const SheetCacheBlock& b = g_sheet_cache[(slot + k) & 0x7f];
            if (b.owner.get() != s || u32(b.node) != addr_of(n)) {
                sheet_cache_leaf(s, s, n);
                break;
            }
        }
        const u32 first = (word(n, 0) >> 7) & 0xffffff;
        if (zones) {
            for (u32 i = 0; i < count; ++i) {
                SheetFace& f = cached_face(slot, i);
                if (!(u32(f.flags) & kFaceZone)) continue;
                if (!sheet_face_hit(s, from, to, &f, &g_coll_hit.t, &g_coll_hit.normal, &g_coll_hit.point)) continue;
                g_coll_hit.material = f.material;
                auto* entry = reinterpret_cast<be<u16>*>(s->p78.get() + ((first << 1) + 2 * i));
                const u32 kind = sheet_face_kind(s, entry);
                const u32 idx = *entry & 0x7fff;
                u32 list;
                if (kind == 0) list = u32(half(s->tris.get() + idx * 10, 2)) >> 4;
                else if (kind == 1 || kind == 2) list = u32(half(s->quads.get() + idx * 12, 2)) >> 4;
                else continue;
                sheet_zone_apply(s, addr_of(&g_coll_hit), list & 0xfff, g_coll_query._10[0], 0);
            }
        } else {
            for (u32 i = 0; i < count; ++i) {
                SheetFace& f = cached_face(slot, i);
                if (u32(f.flags) & kFaceZone) continue;
                if (!sheet_face_hit(s, from, to, &f, &g_coll_hit.t, &g_coll_hit.normal, &g_coll_hit.point)) continue;
                const u32 mat = f.material;
                if (mat && (u32(*ptr<be<u32>>(mat + u32(g_coll_material_flags))) & u32(g_coll_query.mask))) continue;
                g_coll_hit.material = mat;
                if (has_report) {
                    const s32 r = g_coll_query.report();
                    if (r == kCollContinue) continue;
                    if (r == kCollStop) return kCollStop;
                }
                const f32 t = g_coll_hit.t;
                if (nearest && t < best && t_min * 0.999f <= t && t_max * 1.001f >= t) {
                    best = t;
                    best_point = g_coll_hit.point;
                    best_normal = g_coll_hit.normal;
                    best_material = g_coll_hit.material;
                }
                result = 1;
            }
        }

        if (nearest && coll_far() > best) {
            // the nearest hit kept is the one reported
            g_coll_hit.point = best_point;
            g_coll_hit.normal = best_normal;
            g_coll_hit.t = best;
            g_coll_hit.material = best_material;
            return result;
        }
        if (depth == 0) return result;
        --depth;
        node = stack[depth].node;
        t_min = stack[depth].t_min;
        t_max = stack[depth].t_max;
    }
}

// ---- the sheet's swept sphere (slot 0x1c) ----

P4 p4(const Vec4& v) { return {v.x, v.y, v.z, v.w}; }
Vec4 v4(const P4& p) { return Vec4{p.x, p.y, p.z, p.w}; }
P4 corner4(const F3& v) { return {f32(v.x), f32(v.y), f32(v.z), 1.0f}; }
P4 sub3(const P4& a, f32 x, f32 y, f32 z) { return {a.x - x, a.y - y, a.z - z, 0.0f}; }

// m . (u x v): each cross term one rounded product subtracted from a fused one, the dot summed y, x, z
f32 sweep_side(const P4& u, const P4& v, f32 mx, f32 my, f32 mz) {
    const f32 cx = std::fmaf(u.y, v.z, -(u.z * v.y));
    const f32 cy = std::fmaf(u.z, v.x, -(u.x * v.z));
    const f32 cz = std::fmaf(u.x, v.y, -(u.y * v.x));
    return std::fmaf(mz, cz, std::fmaf(mx, cx, my * cy));
}


}  // namespace

// nearest_on_triangle (0x1a783c @gow2 0x29db7c) and nearest_on_quad (0x1a7bb4 @gow2 0x29def4): moved to
// src/engine/engine/sheet_nearest.cpp

namespace {

// @gow1 001a822c  the sphere cv (radius cv.w) moved by mv (length len) against one face. Its leading point (the
// centre less radius times the normal) must cross the plane, starting no more than two radii behind it, by at
// least 1e-5: the crossing's fraction, the plane's normal and the crossing are written. If the crossing is not
// inside the face, the face's point nearest it becomes the contact, and the fraction is where the sphere first
// touches that point along the move (rejected past len or more than two radii back).
bool sheet_face_sweep(SheetShape* s, Vec4 cv, Vec4 mv, f32 len, const be<u16>* entry, be<f32>* t_out, Vec4* normal,
                      Vec4* point) {
    const u32 kind = sheet_face_kind(s, entry);
    if (kind == 3) return false;
    const u32 idx = *entry & 0x7fff;
    const Vec4& pl = (kind == 0 ? s->tri_planes : s->quad_planes).get()[idx];
    const f32 px = pl.x, py = pl.y, pz = pl.z, pw = pl.w;
    const f32 cx = cv.x, cy = cv.y, cz = cv.z, r = cv.w;
    const f32 mx = mv.x, my = mv.y, mz = mv.z, mw = mv.w;
    const f32 lx = cx - r * px, ly = cy - r * py, lz = cz - r * pz;
    const f32 d1 = std::fmaf(lz + mz, pz, std::fmaf(lx + mx, px, (ly + my) * py)) + std::fmaf(mw, pw, pw);
    if (d1 > 0.0f) return false;
    const f32 behind = r * -2.0f;
    const f32 d0 = std::fmaf(lz, pz, std::fmaf(lx, px, ly * py)) + pw;
    if (d0 < behind) return false;
    const f32 depth = d0 - d1;
    if (depth < 1e-5f) return false;
    *t_out = d0 / depth;
    normal->x = px;
    normal->y = py;
    normal->z = pz;
    normal->w = 0.0f;
    const f32 t = *t_out;
    point->w = std::fmaf(t, mw, 1.0f);
    point->x = std::fmaf(t, mx, lx);
    point->y = std::fmaf(t, my, ly);
    point->z = std::fmaf(t, mz, lz);

    F3* verts = s->verts.get();
    if (kind == 1) {
        const u8* q = s->quads.get() + idx * 12;
        const P4 v0 = corner4(verts[half(q, 4)]), v1 = corner4(verts[half(q, 6)]);
        const P4 v2 = corner4(verts[half(q, 8)]), v3 = corner4(verts[half(q, 10)]);
        const P4 a = sub3(v0, lx, ly, lz), b = sub3(v1, lx, ly, lz);
        const P4 e = sub3(v2, lx, ly, lz), d = sub3(v3, lx, ly, lz);
        if (sweep_side(a, d, mx, my, mz) >= 0.0f && sweep_side(d, e, mx, my, mz) >= 0.0f &&
            sweep_side(e, b, mx, my, mz) >= 0.0f && sweep_side(b, a, mx, my, mz) >= 0.0f)
            return true;
        *point = v4(nearest_on_quad(p4(*point), v0, v1, v2, v3));
    } else {
        // a triangle, or a quad that is one (its first three corners)
        const u8* rec = kind == 0 ? s->tris.get() + idx * 10 : s->quads.get() + idx * 12;
        const P4 va = corner4(verts[half(rec, 4)]), vb = corner4(verts[half(rec, 6)]);
        const P4 vc = corner4(verts[half(rec, 8)]);
        const P4 a = sub3(va, lx, ly, lz), b = sub3(vb, lx, ly, lz), c = sub3(vc, lx, ly, lz);
        if (sweep_side(a, c, mx, my, mz) >= 0.0f && sweep_side(c, b, mx, my, mz) >= 0.0f &&
            sweep_side(b, a, mx, my, mz) >= 0.0f)
            return true;
        *point = v4(nearest_on_triangle(p4(*point), va, vb, vc));
    }

    // the sphere's first touch of the contact along the move
    const f32 dx = cx - f32(point->x), dy = cy - f32(point->y), dz = cz - f32(point->z);
    const f32 toward = std::fmaf(dz, -mz, std::fmaf(dy, -my, -(mx * dx)));
    const f32 dist2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    const f32 b = toward / len;
    const f32 disc = std::fmaf(b, b, std::fmaf(r, r, -dist2));
    if (disc < 0.0f) return false;
    const f32 along = b - std::sqrt(disc);
    if (behind > along) return false;
    if (len < along) return false;
    *t_out = along / len;
    return true;
}

// @gow1 001a99a4  slot 0x1c: the sphere c (radius c.w) swept by m through the sheet's kd tree, from the root, over
// the box it sweeps (entered from its trailing side), front to back. As the segment test: query flag 4 applies
// the zone lists of the zone faces it touches; else solid faces whose material the query does not mask are
// reported, and with flag 2 the nearest inside a leaf's span is kept and the search stops after that leaf.
s32 sheet_hit_swept_sphere(CollShape* cs, Vec4 c, Vec4 m) {
    auto* s = static_cast<SheetShape*>(cs);
    const f32 cx = c.x, cy = c.y, cz = c.z, r = c.w;
    const f32 mx = m.x, my = m.y, mz = m.z;
    const u32 qflags = g_coll_query.flags;
    const bool zones = (qflags & kCollQuerySkipMesh) != 0;
    const bool nearest = zones ? false : (qflags & 2) != 0;
    const bool has_report = g_coll_query.report.get() != nullptr;
    f32 best = coll_far();
    g_coll_hit.t = best;
    const f32 len = std::sqrt(std::fmaf(mz, mz, std::fmaf(mx, mx, my * my)));
    // per axis: where the box starts (the sphere's back side) and its signed span to the far side of the end
    auto span_from = [r](f32 a, f32 move, f32& start) {
        f32 end = move + a;
        if (end > a) {
            end = end + r;
            start = a - r;
        } else {
            end = end - r;
            start = a + r;
        }
        return end - start;
    };
    f32 sx, sy, sz;
    const f32 span_x = span_from(cx, mx, sx);
    const f32 span_y = span_from(cy, my, sy);
    const f32 span_z = span_from(cz, mz, sz);
    const f32 inv_y = 1.0f / span_y;
    const f32 inv_x = 1.0f / span_x;
    const f32 inv_z = 1.0f / span_z;

    struct Pending {
        f32 t_min, t_max;
        u16 node;
    };
    Pending stack[50];   // the PS3's 0x260-byte stack buffer, unchecked
    s32 depth = 0;
    f32 t_min = 0.0f, t_max = 1.0f;
    u32 node = 0;
    s32 result = 0;
    // the nearest hit so far (the PS3 leaves all but the material uninitialized until one is kept)
    Vec4 best_point{}, best_normal{};
    u32 best_material = 0;

    for (;;) {
        u8* n = s->p64.get() + u16(node) * 8;
        while (s32(word(n, 0)) >= 0) {
            const u32 axis = (word(n, 0) >> 29) & 3;
            const f32 split = *reinterpret_cast<const be<f32>*>(n + 4);
            f32 a, t;
            if (axis == 0) {
                a = sx;
                t = inv_x * (split - sx);
            } else if (axis == 1) {
                a = sy;
                t = inv_y * (split - sy);
            } else {
                a = sz;
                t = inv_z * (split - sz);
            }
            u32 near_child, far_child;
            if (a <= split) {
                near_child = node + 1;
                far_child = half(n, 2);
            } else {
                near_child = half(n, 2);
                far_child = node + 1;
            }
            if (t_max < t || t < 0.0f) {
                node = near_child;
            } else if (t_min > t) {
                node = far_child;
            } else {
                stack[depth++] = {t, t_max, u16(far_child)};
                node = near_child;
                t_max = t;
            }
            n = s->p64.get() + u16(node) * 8;
        }

        // a leaf: its faces read straight from the records (no face cache here)
        const u32 count = half(n, 4);
        const u32 first = (word(n, 0) >> 7) & 0xffffff;
        for (u32 i = 0; i < count; ++i) {
            auto* entry = reinterpret_cast<be<u16>*>(s->p78.get() + ((first + i) << 1));
            const u32 kind = sheet_face_kind(s, entry);
            if (kind == 3) continue;
            const u32 idx = *entry & 0x7fff;
            const u8* rec = kind == 0 ? s->tris.get() + idx * 10 : s->quads.get() + idx * 12;
            const bool zone_face = ((half(rec, 0) >> 13) & 1) != 0;
            const u32 list = u32(half(rec, 2)) >> 4;
            const u32 mat = addr_of(s->p70.get()) + list * u32(s->_3c);
            if (zones) {
                if (!zone_face) continue;
                if (!sheet_face_sweep(s, c, m, len, entry, &g_coll_hit.t, &g_coll_hit.normal, &g_coll_hit.point))
                    continue;
                g_coll_hit.material = mat;
                sheet_zone_apply(s, addr_of(&g_coll_hit), list & 0xfff, g_coll_query._10[0], 0);
                continue;
            }
            if (zone_face) continue;
            if (mat && (u32(*ptr<be<u32>>(mat + u32(g_coll_material_flags))) & u32(g_coll_query.mask))) continue;
            if (!sheet_face_sweep(s, c, m, len, entry, &g_coll_hit.t, &g_coll_hit.normal, &g_coll_hit.point)) continue;
            g_coll_hit.material = mat;
            if (has_report) {
                const s32 rr = g_coll_query.report();
                if (rr == kCollContinue) continue;
                if (rr == kCollStop) return kCollStop;
            }
            const f32 t = g_coll_hit.t;
            if (nearest && t < best && t_min * 0.999f <= t && t_max * 1.001f >= t) {
                best = t;
                best_point = g_coll_hit.point;
                best_normal = g_coll_hit.normal;
                best_material = g_coll_hit.material;
            }
            result = 1;
        }

        if (nearest && coll_far() > best) {
            g_coll_hit.point = best_point;
            g_coll_hit.normal = best_normal;
            g_coll_hit.t = best;
            g_coll_hit.material = best_material;
            return result;
        }
        if (depth == 0) return result;
        --depth;
        node = stack[depth].node;
        t_min = stack[depth].t_min;
        t_max = stack[depth].t_max;
    }
}


// @gow1 001a76b0  slot 0x34: every zone list (data +0x56 of them, back to back in p68) may apply once again
// (header bit 1 cleared)
void sheet_zones_rearm(CollShape* cs) {
    auto* s = static_cast<SheetShape*>(cs);
    const s32 lists = half(s->data.get(), 0x56);
    u32 at = addr_of(s->p68.get());
    for (s32 k = 0; k < lists; ++k) {
        auto* head = ptr<be<u16>>(at);
        *head = u16(u16(*head) & ~2u);
        const u32 records = *ptr<be<u16>>(at + 2);
        at += 4;
        for (u32 r = 0; r != records; r = u16(r + 1)) {
            const u32 type = *ptr<be<u16>>(at);
            const u32 count = *ptr<be<u16>>(at + 2);
            at = zone_record_skip(at + 4, type, count);
        }
    }
}

// @gow1 001a6574  slot 0x38: the zone lists rearmed (through the table), the names' levels forgotten, the
// query's start node and the names seen cleared
void sheet_reset(CollShape* cs) {
    auto* s = static_cast<SheetShape*>(cs);
    s->vt->_slots_34[0](s);
    for (auto& l : s->linked) l = 0;
    s->_40 = 0;
    s->_150 = 0;
}

// @gow1 001aa290  slot 0x3c: min / max grown by the sheet's box (data +0x18 / +0x28); always 1
void sheet_extent(CollShape* cs, Vec4* min, Vec4* max) {
    const u8* d = static_cast<SheetShape*>(cs)->data.get();
    auto f = [d](u32 off) { return f32(*reinterpret_cast<const be<f32>*>(d + off)); };
    auto lo = [](be<f32>& v, f32 b) { const f32 a = v; v = a < b ? a : b; };
    auto hi = [](be<f32>& v, f32 b) { const f32 a = v; v = a > b ? a : b; };
    lo(min->x, f(0x18));
    lo(min->y, f(0x1c));
    lo(min->z, f(0x20));
    hi(max->x, f(0x28));
    hi(max->y, f(0x2c));
    hi(max->z, f(0x30));
}

// @gow1 001a8b50  slot 0x40: fn(i, name, active, view mask) for each name (0, 0 when no level is made)
void sheet_names_each(CollShape* cs, u32 fn) {
    auto* s = static_cast<SheetShape*>(cs);
    using NameFn = void(s32 i, const char* name, s32 active, s32 view_mask);
    NameFn* call = reinterpret_cast<bfn<NameFn>*>(&fn)->get();
    const s32 n = u16(s->n70);
    for (s32 i = 0; i < n; ++i) {
        ObjClass* l = sheet_linked(s, i);
        s32 active = 0, mask = 0;
        if (l) {
            active = (u16(l->hdr.state) >> 2) & 1;
            mask = s32(level_view_mask(l));
        }
        call(i, reinterpret_cast<const char*>(s->p6c.get()) + 0x18 * i, active, mask);
    }
}

// @gow1 001a7780  slot 0x48: the names' levels destroyed (their class slot 0x24) and forgotten
void sheet_levels_destroy(CollShape* cs) {
    auto* s = static_cast<SheetShape*>(cs);
    const s32 n = u16(s->n70);
    for (s32 i = 0; i < n; ++i) {
        ObjClass* l = sheet_linked(s, i);
        if (!l) continue;
        ObjClass* c = obj_class_of(&l->hdr);
        c->vt->destroy(c, &l->hdr);
        s->linked[i] = 0;
    }
}

// @gow1 0038fbb0  slot 0x08
u32 sheet_kind(CollShape*) { return 4; }

// @gow1 001a71a0 @gow2-twin 0029db60  slot 0x20 (points never hit a sheet)
s32 sheet_no_point(CollShape*, Vec4) { return 0; }

// @gow1 0038fbc8 @gow2-twin 0042dc48 @gow2-twin 00428c24  slot 0x24
s32 sheet_no_collide(CollShape*, CollShape*, CollQuery*, CollQuery*) { return 0; }

// @gow1 0038fbb8 @gow2-twin 00428c14  slot 0x28
s32 sheet_no_touch(CollShape*, Vec4, f32) { return 0; }

// @gow1 001a9908  slot 0x2c: the deepest node whose cell holds the whole sphere, where the tests start
void sheet_query_begin(CollShape* cs, Vec4 at, f32 radius) {
    auto* s = static_cast<SheetShape*>(cs);
    const f32 c4[4] = {at.x, at.y, at.z, at.w};
    u32 node = 0;
    for (;;) {
        const u8* n = s->p64.get() + u16(node) * 8;
        const u32 w = word(n, 0);
        if (s32(w) < 0) break;
        const f32 c = c4[(w >> 29) & 3];
        const f32 split = *reinterpret_cast<const be<f32>*>(n + 4);
        if (split >= c) {
            if (c + radius >= split) break;
            node = node + 1;
        } else {
            if (c - radius <= split) break;
            node = half(n, 2);
        }
    }
    s->_40 = u16(node);
}

// @gow1 001a71b0  slot 0x30
void sheet_query_end(CollShape* cs) { static_cast<SheetShape*>(cs)->_40 = 0; }

void sheet_release(SheetShape* s) {
    s->vt = &g_sheet_shape_vt;
    *reinterpret_cast<be<u32>*>(static_cast<u8*>(s->world_level.get()) + 0x19c) = 0;
    sheet_cache_forget(s, s);
    mem::free(s->data.get());
    if (s->bits) mem::free(s->bits.get());
    if (s->tri_planes) mem::free(s->tri_planes.get());
    if (s->quad_planes) mem::free(s->quad_planes.get());
    s->vt = &g_coll_shape_vt;
}

// @gow1 001aa724 @gow1 001aa5cc  slot 0x00
void sheet_destruct(CollShape* cs) { sheet_release(static_cast<SheetShape*>(cs)); }

// @gow1 001aa66c  slot 0x04
void sheet_destroy(CollShape* cs) {
    sheet_release(static_cast<SheetShape*>(cs));
    mem::free(cs);
}

void ensure_fields() {
    if (g_coll_fields) return;
    auto* t = static_cast<FieldTable*>(mem::alloc(sizeof(FieldTable)));
    std::memset(t, 0, sizeof(FieldTable));
    g_coll_fields = t;
    field_table_init(t, reinterpret_cast<const FieldSrc*>(g_00477140), 0x28);
}

}  // namespace

// @gow1 00140624  slot 0x28 of a Level's objects
ObjHdr* collision_record_load(ObjClass*, void* record, void* payload) {
    ensure_fields();
    auto* rec = static_cast<RecordHeader*>(record);
    auto* p = static_cast<u8*>(payload);

    if (std::memcmp(p + 8, "BallHull", 8) == 0) {
        ball_hull_swap(p);
        const u32 nent = word(p, 0x34);
        u8* v0 = p + word(p, 0x4c);
        u8* v1 = p + word(p, 0x5c);
        u8* counts = p + word(p, 0x50);
        u8* v2 = p + word(p, 0x64);
        u8* entries = p + word(p, 0x3c);
        if (nent) {
            for (u32 i = 0; i < nent; ++i) {
                if (word(p, 4) == 0)
                    field_payload_swap(g_coll_fields.get(), entries + word(p, 0x38) * i + 0x18);
            }
        }
        if (word(p, 0x14)) swap_vec4s(v0, word(p, 0x14));
        if (word(p, 0x18)) {
            const u32 n = word(p, 0x18);
            swap_vec4s(v1, n);
            u32 sum = 0;
            for (u32 i = 0; i < n; ++i) sum += counts[i];
            if (sum) swap_vec4s(v2, sum);
        }
        auto* r = static_cast<CollResource*>(mem::heap_alloc(mem::heap_current(), sizeof(CollResource), 0x10));
        coll_resource_copy(r, p);
        g_last_ball_hull = r;
        return reinterpret_cast<ObjHdr*>(r);
    }

    if (std::memcmp(p + 4, "mCDbgHdr", 8) == 0) {
        dbg_hdr_swap(p);
        CollResource* hull = g_last_ball_hull.get();
        if (word(hull->data.get(), 0x18)) {
            const u32 n = word(hull->data.get(), 0x18);
            u8* a = p + word(p, 0x10);
            u8* b = p + word(p, 0x14);
            u32 na = 0, nb = 0;
            for (u32 i = 0; i < n; ++i) {
                swap16(a + i * 2);
                swap16(b + i * 2);
                na += load16(a + i * 2);
                nb += load16(b + i * 2);
            }
            u8* vecs = p + word(p, 0x18);
            if (na) swap_vec4s(vecs, na);
            u8* hs = p + word(p, 0x1c);
            if (nb) {
                for (u32 i = 0; i < nb; ++i) swap16(hs + i * 2);
            }
        }
        coll_resource_copy2(hull, p);
        return nullptr;
    }

    if (std::memcmp(p + 4, "SheetHdr", 8) != 0) return nullptr;

    sheet_hdr_swap(p);
    u8* q = p + word(p, 0x64);
    const u16 n8 = half(p, 0x3c);
    for (u32 i = 0; i < n8; ++i) {
        packed8_swap(q);
        q += 8;
    }
    {
        const u32 from = word(p, 0x68), to = word(p, 0x6c);
        const u32 n = (to - from) >> 1;
        u8* h = p + from;
        for (u32 i = 0; i < n; ++i) swap16(h + i * 2);
    }
    {
        const u16 n = half(p, 0x50);
        const u32 stride = half(p, 0x4c);
        u8* e = p + word(p, 0x70);
        for (u32 i = 0; i < n; ++i) field_payload_swap(g_coll_fields.get(), e + stride * i + 0x18);
    }
    {
        q = p + word(p, 0x78);
        const u32 n = word(p, 0x40);
        for (u32 i = 0; i < n; ++i) {
            packed_flag_swap(q);
            q += 2;
        }
    }
    {
        q = p + word(p, 0x7c);
        const u16 n = half(p, 0x46);
        for (u32 i = 0; i < n; ++i) {
            packed10_swap(q);
            q += 10;
        }
    }
    {
        q = p + word(p, 0x80);
        const u16 n = half(p, 0x48);
        for (u32 i = 0; i < n; ++i) {
            packed12_swap(q);
            q += 12;
        }
    }
    {
        q = p + word(p, 0x84);
        const u16 n = half(p, 0x4a);
        for (u32 i = 0; i < n; ++i) {
            word3_swap(q);
            q += 12;
        }
    }
    {
        const u16 n = half(p, 0x5c);
        q = p + word(p, 0x8c) + 0x18;
        for (u32 i = 0; i < n; ++i) {
            swap32s(q - 0x18, 3);
            swap32s(q - 0x0c, 3);
            swap32(q);
            q += 0x1c;
        }
    }

    auto* o = static_cast<CollisionObj*>(mem::heap_alloc(mem::heap_current(), sizeof(CollisionObj), 8));
    o->id = (word(p, 0) & 0x0fffffff) | kObjLive;
    o->state = kObjStateNew;
    o->prev = nullptr;
    o->next = nullptr;
    o->def = reinterpret_cast<const ObjDef*>(p);
    o->guard = 0xdeadbeef;
    o->owner = nullptr;
    o->shape = nullptr;
    ObjClass* mgr = g_006cffd0[27];
    o->group = mgr->vt->slot_48(mgr);
    o->_2c = 2;
    o->_44 = 0;
    o->_20[0] = o->_20[1] = o->_20[2] = 0;
    for (auto& w : o->_30) w = 0;
    const u32 keep = u16(rec->flags) & kRecordOwnBuffer;
    auto* shape = static_cast<SheetShape*>(mem::heap_alloc(mem::heap_current(), sizeof(SheetShape), 8));
    sheet_construct(shape, p, o, keep);
    if (keep) rec->flags = u16(u16(rec->flags) | 0x5000);
    o->shape = shape;
    o->slot = 0xffff;
    return o;
}

}  // namespace gowc::engine
