// SuperMedo God of War Collection PC - decompiled GOW2: the per-type pool helpers of the
// behaviour types (and two other records): each type object keeps its dyna descriptor at +4, and these three shapes
// repeat for every type. "level free": the record back to the pool of the level's heap (the level's +0x9c);
// "free": back to the pool of the record's own heap; "alloc": a record from the level's pool (null without one).
// Checked against the asm (the same code each time, only the descriptor differs).
#include "gowc/types.h"
#include "engine/mem/heap.h"
#include "gowc/arena.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>

extern "C" {
extern gowc::u8 g_005753e4[];   // a dyna descriptor (an alias inside its record's table)
extern gowc::u8 g_00577ac8[];   // a dyna descriptor (an alias inside its record's table)
extern gowc::u8 g_0058cbe8[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058cc00[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058cc18[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058cc30[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058cc48[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058cc60[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058cc78[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058cc90[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058cca8[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058ccc0[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058ccd8[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058ccf0[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_0058cd08[0x18];   // a behaviour type object: +4 its dyna descriptor
extern gowc::u8 g_00577504[0x14];   // the "goGridAI" dyna descriptor
extern gowc::u8 g_00577590[0x14];   // the "goPassive" dyna descriptor
extern gowc::u8 g_005775a4[0x14];   // the "goPassiveAI" dyna descriptor
extern gowc::u8 g_00578680[0x14];   // the "odbArrow" dyna descriptor
extern gowc::u8 g_00578698[0x18];   // the "odbOrb" dyna descriptor
extern gowc::u8 g_005786b0[0x14];   // the "odbEffect" dyna descriptor
extern gowc::u8 g_0058b98c[0x14];   // the "tAnimSystem" dyna descriptor
extern gowc::u8 g_0058ba64[0x14];   // the "tStandardEffectSystem" dyna descriptor
extern gowc::u8 g_0058ba90[0x14];   // the "tFightSystem" dyna descriptor
extern gowc::u8 g_0058baa4[0x14];   // the "tFlyingSystem" dyna descriptor
extern gowc::u8 g_0058bab8[0x18];   // the "tHandleSystem" dyna descriptor
extern gowc::u8 g_0058bad0[0x64];   // the "tMove" dyna descriptor (+0x14 "tScriptInfo", +0x28 "tMoveSystem")
extern gowc::u8 g_00577538[0x18];   // the "goIO" dyna descriptor
extern gowc::u8 g_0057755c[0x14];   // the "goIO_CSM" dyna descriptor
extern gowc::u8 g_00577570[0x10];   // +0xc the "goIO_TandF" dyna descriptor
extern gowc::u8 g_00577ac4[0x48];   // +0x18 "goSoldier", +0x2c "tGrappleSystem" dyna descriptors
extern gowc::u8 g_0058b9b4[0x14];   // the "tSys" dyna descriptor
extern gowc::u8 g_0058b9d0[0x14];   // the "tChained" dyna descriptor
extern gowc::u8 g_0058ba78[0x14];   // the "tPlayerEffectSystem" dyna descriptor
extern gowc::u8 g_0058cd7c[0x14];   // the "SPartArray" dyna descriptor
}

namespace gowc::engine {
mem::Pool* dyna_pool_find(u8* desc, mem::Heap* heap);   // 0x2abbb8 (dyna_pool.cpp)
}

namespace gowc::game {
namespace {
mem::Heap* level_heap(const u8* level) { return ptr<mem::Heap>(u32(*reinterpret_cast<const be<u32>*>(level + 0x9c))); }
void level_free(u8* desc, void* rec, const u8* level) {
    if (mem::Pool* p = engine::dyna_pool_find(desc, level_heap(level))) mem::pool_free(p, rec);
}
void own_free(u8* desc, void* rec) {
    if (mem::Pool* p = engine::dyna_pool_find(desc, mem::heap_of(addr_of(rec)))) mem::pool_free(p, rec);
}
// (PC test aid GOWC_ARROWLOG=1: every arrow record taken / given back, with the live count; =drop: none given)
bool pc_arrow_log() {
    static const bool on = [] { const char* e = std::getenv("GOWC_ARROWLOG"); return e && *e && *e != '0'; }();
    return on;
}
s32 g_arrows_live = 0;
// the elements left on a pool's free list (at most 999 counted)
u32 pool_free_count(mem::Pool* p) {
    if (!p) return 0;
    u32 n = 0;
    for (u32 e = addr_of(p->free.get()); e && n < 999; e = u32(*ptr<be<u32>>(e))) ++n;
    return n;
}
// seconds since the first call (the log's clock)
f64 pc_secs() {
    static const auto t0 = std::chrono::steady_clock::now();
    return std::chrono::duration<f64>(std::chrono::steady_clock::now() - t0).count();
}
void* level_alloc(u8* desc, const u8* level) {
    mem::Pool* p = engine::dyna_pool_find(desc, level_heap(level));
    return p ? mem::pool_alloc(p) : nullptr;
}
}  // namespace

// @gow2 0002e5dc  the groups' "Fight" record back to its level's pool
void pool_2e5dc_b173(void* rec, const u8* level) { level_free(g_005753e4, rec, level); }
// @gow2 0009a60c  a creature helper (B) record back to its level's pool
void pool_9a60c_b173(void* rec, const u8* level) { level_free(g_00577ac8, rec, level); }
// @gow2 0009a72c  a creature helper (B) record back to its own heap's pool
void pool_9a72c_b173(void* rec) { own_free(g_00577ac8, rec); }
// @gow2 000f7754  an ArrowEmitter back to its level's pool
void pool_f7754_b173(void* rec, const u8* level) { level_free(g_0058cbe8 + 4, rec, level); }
// @gow2 000f77ac  an ArrowEmitter back to its own heap's pool
void pool_f77ac_b173(void* rec) { own_free(g_0058cbe8 + 4, rec); }
// @gow2 000f7810  an ArrowEmitter from the level's pool
void* pool_f7810_b173(const u8* level) { return level_alloc(g_0058cbe8 + 4, level); }
// @gow2 000f7a60  a BalanceGeom back to its level's pool
void pool_f7a60_b173(void* rec, const u8* level) { level_free(g_0058cc00 + 4, rec, level); }
// @gow2 000f7ab8  a BalanceGeom back to its own heap's pool
void pool_f7ab8_b173(void* rec) { own_free(g_0058cc00 + 4, rec); }
// @gow2 000f7b1c  a BalanceGeom from the level's pool
void* pool_f7b1c_b173(const u8* level) { return level_alloc(g_0058cc00 + 4, level); }
// @gow2 000f7f48  a Breakable back to its level's pool
void pool_f7f48_b173(void* rec, const u8* level) { level_free(g_0058cc18 + 4, rec, level); }
// @gow2 000f82d0  an Enemy1 back to its level's pool
void pool_f82d0_b173(void* rec, const u8* level) { level_free(g_0058cc30 + 4, rec, level); }
// @gow2 000f8d94  a HeroBreak back to its level's pool
void pool_f8d94_b173(void* rec, const u8* level) { level_free(g_0058cc48 + 4, rec, level); }
// @gow2 000f8dec  a HeroBreak back to its own heap's pool
void pool_f8dec_b173(void* rec) { own_free(g_0058cc48 + 4, rec); }
// @gow2 000f8e50  a HeroBreak from the level's pool
void* pool_f8e50_b173(const u8* level) { return level_alloc(g_0058cc48 + 4, level); }
// @gow2 000f90b4  an IO_CSM back to its level's pool
void pool_f90b4_b173(void* rec, const u8* level) { level_free(g_0058cc60 + 4, rec, level); }
// @gow2 000f9580  an IO_TandF back to its level's pool
void pool_f9580_b173(void* rec, const u8* level) { level_free(g_0058cc78 + 4, rec, level); }
// @gow2 000f9a3c  a Pegasus back to its level's pool
void pool_f9a3c_b173(void* rec, const u8* level) { level_free(g_0058cc90 + 4, rec, level); }
// @gow2 000f9a94  a Pegasus back to its own heap's pool
void pool_f9a94_b173(void* rec) { own_free(g_0058cc90 + 4, rec); }
// @gow2 000f9af8  a Pegasus from the level's pool
void* pool_f9af8_b173(const u8* level) { return level_alloc(g_0058cc90 + 4, level); }
// @gow2 000f9f30  a PegasusEnemy back to its level's pool
void pool_f9f30_b173(void* rec, const u8* level) { level_free(g_0058cca8 + 4, rec, level); }
// @gow2 000f9f88  a PegasusEnemy back to its own heap's pool
void pool_f9f88_b173(void* rec) { own_free(g_0058cca8 + 4, rec); }
// @gow2 000f9fec  a PegasusEnemy from the level's pool
void* pool_f9fec_b173(const u8* level) { return level_alloc(g_0058cca8 + 4, level); }
// @gow2 000fa5dc  a Player back to its level's pool
void pool_fa5dc_b173(void* rec, const u8* level) { level_free(g_0058ccc0 + 4, rec, level); }
// @gow2 000fa9e0  an IO_Misc back to its level's pool
void pool_fa9e0_b173(void* rec, const u8* level) { level_free(g_0058ccd8 + 4, rec, level); }
// @gow2 000fae9c  a Reactive back to its level's pool
void pool_fae9c_b173(void* rec, const u8* level) { level_free(g_0058ccf0 + 4, rec, level); }
// @gow2 000fb3ec  a SavePoint back to its level's pool
void pool_fb3ec_b173(void* rec, const u8* level) { level_free(g_0058cd08 + 4, rec, level); }
// @gow2 000fb444  a SavePoint back to its own heap's pool
void pool_fb444_b173(void* rec) { own_free(g_0058cd08 + 4, rec); }
// @gow2 000fb4a8  a SavePoint from the level's pool
void* pool_fb4a8_b173(const u8* level) { return level_alloc(g_0058cd08 + 4, level); }

// ---- the same three shapes with the descriptor itself in the table of contents (not a type object's +4)
// @gow2 000713cc  a "goGridAI" record back to its level's pool
void pool_713cc_b173(void* rec, const u8* level) { level_free(g_00577504, rec, level); }
// @gow2 00071790  a "goGridAI" record from the level's pool
void* pool_71790_b173(const u8* level) { return level_alloc(g_00577504, level); }
// @gow2 0007bd64  a "goPassive" record back to its level's pool
void pool_7bd64_b173(void* rec, const u8* level) { level_free(g_00577590, rec, level); }
// @gow2 00080c04  a "goPassiveAI" record from the level's pool
void* pool_80c04_b173(const u8* level) { return level_alloc(g_005775a4, level); }
// @gow2 00080de0  a "goPassiveAI" record back to its level's pool
void pool_80de0_b173(void* rec, const u8* level) { level_free(g_005775a4, rec, level); }
// @gow2 000bcecc  a "odbArrow" record back to its level's pool
void pool_bcecc_b173(void* rec, const u8* level) { level_free(g_00578680, rec, level); }
// @gow2 000bcf20  a "odbArrow" record back to its own heap's pool
void pool_bcf20_b173(void* rec) {
    own_free(g_00578680, rec);
    if (pc_arrow_log()) {
        --g_arrows_live;
        std::fprintf(stderr, "[arrow] free %08x (%d live) at %.2f\n", addr_of(rec), g_arrows_live, pc_secs());
    }
}
// @gow2 000bcf80  a "odbArrow" record from the level's pool
void* pool_bcf80_b173(const u8* level) {
    // (GOWC_ARROWLOG=drop: no record ever, to test the empty-pool path in arrow_emitter_fire2)
    static const bool drop = [] { const char* e = std::getenv("GOWC_ARROWLOG"); return e && *e == 'd'; }();
    void* r = drop ? nullptr : level_alloc(g_00578680, level);
    if (pc_arrow_log()) {
        if (r) ++g_arrows_live;
        mem::Pool* p = engine::dyna_pool_find(g_00578680, level_heap(level));
        std::fprintf(stderr, "[arrow] alloc %08x level %08x heap %08x pool %08x (%d live, %u free left) at %.2f\n",
                     addr_of(r), addr_of(level), addr_of(level_heap(level)), addr_of(p), g_arrows_live, pool_free_count(p),
                     pc_secs());
    }
    return r;
}
// (PC) why a level gave no arrow record: its heap has no "odbArrow" pool (the level's wad reserved none) or the
// pool is used up (fixed size: grow 0)
void pc_arrow_pool_report(const u8* level, const char* name, u32 wad_kind) {
    mem::Pool* p = engine::dyna_pool_find(g_00578680, level_heap(level));
    char buf[256];
    std::snprintf(buf, sizeof buf, "[arrow] no arrow record for \"%s\" (wad kind %u) in level %08x (%s) heap %08x: %s, shot dropped\n",
                  name, wad_kind, addr_of(level), ptr<const char>(u32(*reinterpret_cast<const be<u32>*>(level + 0x34)) + 0x38),
                  addr_of(level_heap(level)), !p ? "no arrow pool" : (u32(p->grow) ? "heap full" : "pool used up"));
    std::fputs(buf, stderr);
    gowc::log("%s", buf);   // (gowc.log too: a normal start has no console)
}
// @gow2 000c3e2c  a "odbOrb" record back to its level's pool
void pool_c3e2c_b173(void* rec, const u8* level) { level_free(g_00578698, rec, level); }
// @gow2 000c6dcc  a "odbEffect" record back to its level's pool
void pool_c6dcc_b173(void* rec, const u8* level) { level_free(g_005786b0, rec, level); }
// @gow2 000ceca8  a "tAnimSystem" record back to its level's pool
void pool_ceca8_b173(void* rec, const u8* level) { level_free(g_0058b98c, rec, level); }
// @gow2 000de2f0  a "tStandardEffectSystem" record back to its level's pool
void pool_de2f0_b173(void* rec, const u8* level) { level_free(g_0058ba64, rec, level); }
// @gow2 000e1ad8  a "tFightSystem" record back to its level's pool
void pool_e1ad8_b173(void* rec, const u8* level) { level_free(g_0058ba90, rec, level); }
// @gow2 000e1cb8  a "tFlyingSystem" record back to its own heap's pool
void pool_e1cb8_b173(void* rec) { own_free(g_0058baa4, rec); }
// @gow2 000e1d64  a "tFlyingSystem" record back to its level's pool
void pool_e1d64_b173(void* rec, const u8* level) { level_free(g_0058baa4, rec, level); }
// @gow2 000e29ac  a "tHandleSystem" record back to its level's pool
void pool_e29ac_b173(void* rec, const u8* level) { level_free(g_0058bab8, rec, level); }
// @gow2 000e41c4  a "tMove" record back to its level's pool
void pool_e41c4_b173(void* rec, const u8* level) { level_free(g_0058bad0, rec, level); }
// @gow2 000fe08c  a "SPartArray" record back to its level's pool
void pool_fe08c_b173(void* rec, const u8* level) { level_free(g_0058cd7c, rec, level); }
// @gow2 000fe0e0  a "SPartArray" record back to its own heap's pool
void pool_fe0e0_b173(void* rec) { own_free(g_0058cd7c, rec); }
// @gow2 000fe140  a "SPartArray" record from the level's pool
void* pool_fe140_b173(const u8* level) { return level_alloc(g_0058cd7c, level); }

// ---- and with the descriptor at an offset inside its table
// @gow2 00073be8  a "goIO" record back to its level's pool
void pool_73be8_b173(void* rec, const u8* level) { level_free(g_00577538, rec, level); }
// @gow2 0007856c  a "goIO_CSM" record back to its level's pool
void pool_7856c_b173(void* rec, const u8* level) { level_free(g_0057755c, rec, level); }
// @gow2 00079608  a "goIO_TandF" record back to its level's pool
void pool_79608_b173(void* rec, const u8* level) { level_free(g_00577570 + 0xc, rec, level); }
// @gow2 0009a6c8  a "tGrappleSystem" record back to its own heap's pool
void pool_9a6c8_b173(void* rec) { own_free(g_00577ac4 + 0x2c, rec); }
// @gow2 0009b8e0  a "goSoldier" record back to its level's pool
void pool_9b8e0_b173(void* rec, const u8* level) { level_free(g_00577ac4 + 0x18, rec, level); }
// @gow2 0009b988  a "tGrappleSystem" record back to its level's pool
void pool_9b988_b173(void* rec, const u8* level) { level_free(g_00577ac4 + 0x2c, rec, level); }
// @gow2 000d0dec  a "tSys" record back to its level's pool
void pool_d0dec_b173(void* rec, const u8* level) { level_free(g_0058b9b4, rec, level); }
// @gow2 000d51e8  a "tChained" record back to its level's pool
void pool_d51e8_b173(void* rec, const u8* level) { level_free(g_0058b9d0, rec, level); }
// @gow2 000de390  a "tPlayerEffectSystem" record back to its level's pool
void pool_de390_b173(void* rec, const u8* level) { level_free(g_0058ba78, rec, level); }
// @gow2 000e4264  a "tScriptInfo" record back to its own heap's pool
void pool_e4264_b173(void* rec) { own_free(g_0058bad0 + 0x14, rec); }
// @gow2 000e438c  a "tScriptInfo" record back to its level's pool
void pool_e438c_b173(void* rec, const u8* level) { level_free(g_0058bad0 + 0x14, rec, level); }
// @gow2 000e43e4  a "tScriptInfo" record from the level's pool
void* pool_e43e4_b173(const u8* level) { return level_alloc(g_0058bad0 + 0x14, level); }
// @gow2 000e4434  a "tMoveSystem" record back to its level's pool
void pool_e4434_b173(void* rec, const u8* level) { level_free(g_0058bad0 + 0x28, rec, level); }

}  // namespace gowc::game
