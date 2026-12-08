// SuperMedo God of War Collection PC - decompiled GOW1: the engine's built-in level records. At start-up the
// game writes, into a stack buffer, the same records a level file holds, and hands each to its record
// loader: the class managers ("servers"), the class registries of the asset types (GFXX, TXRX, ...) and
// two materials (stencil, trail1).
//
// A record: u16 type, u16 version, u32 payload size, a 24-byte name, then the payload (0x20 on). An object
// definition's first word is its id: (sub << 16) | class.
#include <cstring>

#include "gowc/game.h"
#include "gow1/engine/object.h"
#include "gow1/engine/record_types.h"

namespace gowc::engine {

namespace {

// 0x6d084c
struct RecordWriter {
    bep<u8> buf;    // 0x00
    be<u32> pos;    // 0x04
    be<u32> size;   // 0x08 the payload's
};
extern "C" RecordWriter g_006d084c;
RecordWriter& w() { return g_006d084c; }

u8* at() { return w().buf.get() + u32(w().pos); }
void advance(u32 n) {
    w().pos = u32(w().pos) + n;
    w().size = u32(w().size) + n;
}
void put_u16(u16 v) { *reinterpret_cast<be<u16>*>(at()) = v; advance(2); }
void put_u32(u32 v) { *reinterpret_cast<be<u32>*>(at()) = v; advance(4); }
void put_u64(u64 v) { *reinterpret_cast<be<u64>*>(at()) = v; advance(8); }
void put_f32(f32 v) { *reinterpret_cast<be<f32>*>(at()) = v; advance(4); }

// @gow1 001c1158 @gow2 002b5a2c  24 bytes of a name (the PS3 copies 24 bytes whatever the length; null writes garbage)
void put_name(const char* name) {
    char n[0x18] = {};
    if (name) std::strncpy(n, name, sizeof(n));
    std::memcpy(at(), n, sizeof(n));
    advance(0x18);
}

// @gow1 001c11c0 @gow2 002b5a94
void record_begin(const char* name, u16 type, u16 version) {
    w().pos = 0;
    put_u16(type);
    put_u16(version);
    put_u32(0);
    put_name(name);
    w().size = 0;
}

// @gow1 001c17fc @gow2 002b5f1c  the size, then the record to its loader
void record_end() {
    w().pos = 4;
    *reinterpret_cast<be<u32>*>(w().buf.get() + 4) = u32(w().size);
    advance(4);
    u8* rec = w().buf.get();
#if GOWC_GAME == 1
    if (RecordLoader* load = record_type_find(*reinterpret_cast<be<u16>*>(rec))) load(rec, rec + 0x20);
#else
    if (RecordLoader* load = record_type_get(*reinterpret_cast<be<u16>*>(rec))) load(rec, rec + 0x20);   // GOW2: by type number
#endif
}

// @gow1 001c1270 @gow2 002b5b44  a class definition record (type 0x1e, GOW2 type 1): the id first
void class_record_begin(const char* name, u16 cls, u16 sub, u16 version) {
    record_begin(name, GOWC_PICK(0x1e, 1), version);
    put_u32((u32(sub) << 16) + cls);
}

// @gow1 001c19fc @gow2 002b611c
void server3(const char* name, u16 cls, u16 sub, u32 a, u32 b, u32 c) {
    class_record_begin(name, cls, sub, 0);
    put_u32(0);
    put_u32(a);
    put_u32(b);
    put_u32(c);
    record_end();
}

// @gow1 001c18a0 @gow2 002b5fc0  max_active, ..., two sizes
void server5(const char* name, u16 cls, u16 sub, u32 a, u32 b, u32 c, u32 d, u32 e) {
    class_record_begin(name, cls, sub, 0);
    put_u32(0);
    put_u32(a);
    put_u32(b);
    put_u32(c);
    put_u32(d);
    put_u32(e);
    record_end();
}

// @gow1 001c1af0 @gow2 002b6210  a record with no payload (group start / end)
void marker(const char* name, u16 type, u16 version) {
    record_begin(name, type, version);
    record_end();
}

// @gow1 001c149c @gow2 002b5bbc
void registry_record_begin(const char* name, u16 cls, u32 a, u32 b, u32 c, u32 d, const char* name2, u16 version) {
    class_record_begin(name, cls, 0x8000, version);
    put_u32(0);
    put_u32(a);
    put_u32(b);
    put_u32(c);
    put_u32(d);
    put_name(name2);
}

// @gow1 001c15dc @gow2 002b5cfc  the size (at +8 for these), the record and its payload
void registry_record_end(u8** rec, u8** payload) {
    w().pos = 8;
    *reinterpret_cast<be<u32>*>(w().buf.get() + 8) = u32(w().size);
    advance(4);
    *rec = w().buf.get();
    *payload = w().buf.get() + 0x20;
}

ObjClass* class_of(const void* o) {
    return g_006cffd0[u16(*reinterpret_cast<const be<u16>*>(static_cast<const u8*>(o) + 2))].get();
}

// @gow1 001c1624 @gow2 002b5d44  "<name>_engine": an asset type's class registry, made, created, activated and started
void asset_registry(const char* name, u16 cls) {
    char full[0x40];
    std::strcpy(full, name);
    std::strcat(full, "_engine");
    registry_record_begin(full, cls, 0x400, 0x400, 0, 0, "", 0);
    u8* rec;
    u8* payload;
    registry_record_end(&rec, &payload);
    using Make = ObjHdr* (*)(ObjClass*, void*, void*);
    ObjClass* c = class_of(payload);
    ObjHdr* def = reinterpret_cast<Make>(c->vt->slot_28)(c, rec, payload);
    c = class_of(def);
    ObjHdr* o = c->vt->create(c, reinterpret_cast<const ObjDef*>(def));
    c = class_of(o);
    c->vt->activate(c, o);
    auto* owner = o ? reinterpret_cast<u8*>(o) - 4 : nullptr;   // the ObjClass around the header
    c = class_of(owner + 4);
    c->vt->slot_40(c, reinterpret_cast<ObjHdr*>(owner + 4));
}

// @gow1 001c1b18 @gow2 002b63ec  "MAT_<name>": colour, ..., the record left open for its layers
void material_begin(const char* name, f32 r, f32 g, f32 b, f32 a, f32 p5, f32 p6, f32 p7, f32 p8, f32 p9,
                    f32 p10, u32 w12, u32 w13) {
    char full[0x40];
    std::strcpy(full, "MAT_");
    std::strcat(full, name);
    class_record_begin(full, 8, 0, 6);
    put_u32(0);
    put_f32(r);
    put_f32(g);
    put_f32(b);
    put_f32(p9);
    put_f32(p5);
    put_f32(p6);
    put_f32(p7);
    put_f32(p8);
    put_f32(a);
    put_f32(p10);
    put_u32(w12);
    put_u32(w13);
}

// @gow1 001c12e8 @gow2 002b6238  a material layer: two render-state words, a texture name, five factors
void material_layer(const char* texture, f32 f1, f32 f2, f32 f3, f32 f4, f32 f5, u64 state_a, u64 state_b, u32 w) {
    put_u64(state_a);
    put_u64(state_b);
    put_name(texture);
    put_f32(f1);
    put_f32(f2);
    put_f32(f3);
    put_f32(f4);
    put_f32(f5);
    put_u32(w);
}

}  // namespace

// @gow1 001c1e28 @gow2 002b66fc
void servers_init() {
    alignas(8) static u8 buf[0x808];   // on the PS3 the caller's stack
    w().buf = buf;
    w().pos = 0;
    // class numbers: GOW2 renumbers the classes (GOW1 / GOW2) and drops the emitter and line servers
    server3("Master_Server", 0, 5, 100, 100, 0x7fff);
    server5("WadServer", 5, GOWC_PICK(0x1b, 0x16), 0x80, 0x80, 0x7f0f, 0, 0);
    server3("ProServer", 5, 10, 0, 0, 0x7fff);
    server5("GOServer", 5, 1, 0x200, 0x200, 0x5f00, 0x80, 0x80);
    server5("AnimServer", 5, 3, 0x80, 0x80, 0x7100, 0x100, 0x100);
    server5("BhvrServer", 5, GOWC_PICK(0x17, 0x14), 0x80, 0x80, 0x7002, 0x82, 0x82);
    server3("EvtServer", 5, GOWC_PICK(0x15, 0x13), 0, 0, 0x7001);
    server5("CollisionServer", 5, GOWC_PICK(0x11, 0x10), 0x80, 0x80, 0x6200, 200, 200);
    server5("ScriptServer", 5, 4, 0x80, 0x80, 0x6000, 0x400, 0x400);
    server5("CameraServer", 5, 9, 0x80, 0x80, 0x5e00, 0x40, 0x40);
    server5("WaypointServer", 5, GOWC_PICK(0x14, 0x12), 0x80, 0x80, 0x5e00, 0x40, 0x40);
    server5("EffectsServer", 5, GOWC_PICK(0x1e, 0x19), 0x80, 0x80, 0x5e00, 0x200, 0x200);
    server5("LightServer", 5, 6, 100, 100, 0x5d00, 0x80, 0x80);
    server5("MatServer", 5, 8, 0x200, 0x200, 0x5c00, 0x200, 0x200);
    server5("TextureServer", 5, 7, 0x80, 0x80, 0x5b00, 0x200, 0x200);
    server5("GfxClutServer", 5, 0xc, 0x80, 0x80, 0x5a00, 0x200, 0x200);
#if GOWC_GAME == 1
    server5("EmitterServer", 5, 0x1a, 0x80, 0x80, 0x5902, 1000, 1000);
#endif
    server5("SoundServer", 5, GOWC_PICK(0x18, 0x15), 0x80, 0x80, 0x5901, 1000, 1000);
    server5("renMasterSvr", 5, 0xd, 100, 100, 0x5900, 0x8000, 0x4b000);
    server5("renModelServer", 0xd, 0xf, 0x80, 0x80, 0x1000, 500, 500);
    server5("renParticleSvr", 0xd, GOWC_PICK(0x13, 0x11), 0x80, 0x80, 0x1000, 1000, 1000);
    server5("renFlashServer", 0xd, GOWC_PICK(0x21, 0x1b), 0x80, 0x80, 0x1000, 500, 500);
#if GOWC_GAME == 1
    server5("renLineServer", 0xd, 0x23, 0x80, 0x80, 0x1000, 500, 500);
#endif
    server5("renShadowServer", 0xd, GOWC_PICK(0x27, 0x20), 0x80, 0x80, 0x1000, 0x40, 0x40);
    server5("renEEPrimSvr", 0xd, GOWC_PICK(0x1c, 0x17), 0x80, 0x80, 0x1000, 500, 500);
    server3("renPrimMaster", 5, 2, 0x80, 0x80, 0x5700);
    server3("EpiServer", 5, 0xb, 0, 0, 0);
    asset_registry("GFXX", 0xc);
    asset_registry("TXRX", 7);
    asset_registry("MATX", 8);
#if GOWC_GAME == 1
    asset_registry("SNDX", 0x18);
#endif
    asset_registry("LGTX", 6);
    asset_registry("FLPX", GOWC_PICK(0x21, 0x1b));
#if GOWC_GAME == 1
    asset_registry("LINE", 0x23);
#endif

    // record types: GOW1 0x28 group start / 0x32 group end, GOW2 2 / 3
    marker("GroupStart", GOWC_PICK(0x28, 2), 0);
    material_begin("stencil", 0.4f, 0.4f, 0.4f, 1.0f, 0, 0, 0, 0, 0, 0, 0, 1);
    material_layer("", 2.0f, 2.0f, 2.0f, 1.0f, 1.0f, 0x1000000044000000ull, 0xefffffff00feff7bull, 0);
    record_end();
    marker("MAT_stencil", GOWC_PICK(0x32, 3), 0);

    marker("GroupStart", GOWC_PICK(0x28, 2), 0);
    material_begin("trail1", 1.0f, 1.0f, 1.0f, 0.5f, 0, 0, 0, 0, 0, 0, 0, 1);
    material_layer("", 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x48090000ull, 0xffffffff00f6ff7bull, 0);
    record_end();
    marker("MAT_trail1", GOWC_PICK(0x32, 3), 0);
    w().buf = nullptr;
}

}  // namespace gowc::engine
