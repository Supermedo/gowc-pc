// SuperMedo God of War Collection PC - decompiled GOW1 (P23): the media File object's constructor,
// destructor and vtable, and the global File (0x6d12f0) that one unit constructs at start-up.
// Every FIOS request goes to the media state's scheduler (0x6d0730 + 0x14).
#include "gowc/game.h"
#include "gow1/platform/media.h"
#include "gowc/arena.h"
#include "gow1/mem/heap.h"
#include "gow1/sound/sound_init.h"
#include "gow1/platform/sysutil_manager.h"
#include "sdk/ps3_api.h"
#include "platform/time.h"

#include <cstdio>
#include <cstring>

extern "C" {
int fn_0031b150(void* f);          // fclose
extern gowc::be<gowc::s32> g_0052b630[0x20];    // the open C files (-1: a free slot)
extern gowc::u8 g_006d0730[];   // the media state (media_fios.cpp)
}

namespace gowc::engine { void main_shutdown(); }   // 0x1bdf54 main_loop.cpp

namespace gowc::media {

// the game's wad names ("arena06.wad_ps3" ...; GOW1 223, GOW2 293). The PS3 table holds string addresses
// (0x483f58..); here it holds host pointers.
// @gow1 004d055c @gow2 005107ec
static const char* const k_wad_names[GOWC_PICK(0xdf, 0x125)] = {
#if GOWC_GAME == 1
    "arena06.wad_ps3", "arena08.wad_ps3", "arena09.wad_ps3", "arena10.wad_ps3",
    "arena12.wad_ps3", "arena14.wad_ps3", "arena19.wad_ps3", "arena20.wad_ps3",
    "arena26.wad_ps3", "arena27.wad_ps3", "athn01a.wad_ps3", "athn01b.wad_ps3",
    "athn01c.wad_ps3", "athn01d.wad_ps3", "athn01e.wad_ps3", "athn01ee.wad_ps3",
    "athn01f.wad_ps3", "athn02a.wad_ps3", "athn02b.wad_ps3", "athn02c.wad_ps3",
    "athn02d.wad_ps3", "athn03a.wad_ps3", "athn03aa.wad_ps3", "athn03c.wad_ps3",
    "athn03d.wad_ps3", "athn03e.wad_ps3", "athn04a.wad_ps3", "athn04b.wad_ps3",
    "athn04c.wad_ps3", "athn04d.wad_ps3", "athn05a.wad_ps3", "athn05aa.wad_ps3",
    "athn05b.wad_ps3", "athn05bb.wad_ps3", "athn05c.wad_ps3", "athn05d.wad_ps3",
    "athn06a.wad_ps3", "athn06b.wad_ps3", "athn06c.wad_ps3", "athn07.wad_ps3",
    "athn07b.wad_ps3", "athn08a.wad_ps3", "athn08b.wad_ps3", "athn08c.wad_ps3",
    "atret01a.wad_ps3", "atret01b.wad_ps3", "atret01c.wad_ps3", "dest00.wad_ps3",
    "dest01.wad_ps3", "dest02.wad_ps3", "dest03.wad_ps3", "grab.wad_ps3",
    "hdes01a.wad_ps3", "hdes01b.wad_ps3", "hdes01c.wad_ps3", "hdes01d.wad_ps3",
    "hdes01e.wad_ps3", "hdes01f.wad_ps3", "hdes01g.wad_ps3", "level_01.wad_ps3",
    "mv_01.wad_ps3", "olymp01.wad_ps3", "olymp02.wad_ps3", "olymp04.wad_ps3",
    "pand00a.wad_ps3", "pand00b.wad_ps3", "pand00c.wad_ps3", "pand00d.wad_ps3",
    "pand00e.wad_ps3", "pand01a.wad_ps3", "pand01b.wad_ps3", "pand01bb.wad_ps3",
    "pand01c.wad_ps3", "pand01cc.wad_ps3", "pand01d.wad_ps3", "pand02a.wad_ps3",
    "pand02aa.wad_ps3", "pand02b.wad_ps3", "pand02c.wad_ps3", "pand02d.wad_ps3",
    "pand02dd.wad_ps3", "pand02f.wad_ps3", "pand02g.wad_ps3", "pand02h.wad_ps3",
    "pand02i.wad_ps3", "pand03a.wad_ps3", "pand03b.wad_ps3", "pand03c.wad_ps3",
    "pand03d.wad_ps3", "pand03e.wad_ps3", "pand03f.wad_ps3", "pand03g.wad_ps3",
    "pand03gg.wad_ps3", "pand03h.wad_ps3", "pand03i.wad_ps3", "pand03j.wad_ps3",
    "pand04aa.wad_ps3", "pand04c.wad_ps3", "pand04d.wad_ps3", "pand04e.wad_ps3",
    "pand04ee.wad_ps3", "pand04f.wad_ps3", "pand04g.wad_ps3", "pand04h.wad_ps3",
    "pand04ib.wad_ps3", "pand04j.wad_ps3", "pand04z.wad_ps3", "pand05a.wad_ps3",
    "pand05b.wad_ps3", "r_a1a.wad_ps3", "r_a1b.wad_ps3", "r_a1c.wad_ps3",
    "r_a2a.wad_ps3", "r_a2b.wad_ps3", "r_a2c.wad_ps3", "r_ab2.wad_ps3",
    "r_ab3.wad_ps3", "r_ab4.wad_ps3", "r_aev.wad_ps3", "r_ah2.wad_ps3",
    "r_ah3.wad_ps3", "r_aha.wad_ps3", "r_ahb.wad_ps3", "r_ahh.wad_ps3",
    "r_am3.wad_ps3", "r_ami.wad_ps3", "r_brsrk0.wad_ps3", "r_brsrk1.wad_ps3",
    "r_brsrk2.wad_ps3", "r_cea.wad_ps3", "r_cep.wad_ps3", "r_cfa.wad_ps3",
    "r_cfp.wad_ps3", "r_cnm.wad_ps3", "r_cy2.wad_ps3", "r_cy3.wad_ps3",
    "r_cyf.wad_ps3", "r_cyw.wad_ps3", "r_ha2.wad_ps3", "r_haf.wad_ps3",
    "r_har.wad_ps3", "r_hero0.wad_ps3", "r_hero1.wad_ps3", "r_hero2.wad_ps3",
    "r_hero3.wad_ps3", "r_hero4.wad_ps3", "r_hero5.wad_ps3", "r_lghtn0.wad_ps3",
    "r_lghtn1.wad_ps3", "r_lghtn2.wad_ps3", "r_me2.wad_ps3", "r_medhd0.wad_ps3",
    "r_medhd1.wad_ps3", "r_medhd2.wad_ps3", "r_mew.wad_ps3", "r_mi2.wad_ps3",
    "r_mi4.wad_ps3", "r_mi5.wad_ps3", "r_mif.wad_ps3", "r_min.wad_ps3",
    "r_nya.wad_ps3", "r_perm.wad_ps3", "r_rdead0.wad_ps3", "r_rdead1.wad_ps3",
    "r_rdead2.wad_ps3", "r_saf.wad_ps3", "r_sat.wad_ps3", "r_savept.wad_ps3",
    "r_sd2.wad_ps3", "r_shell.wad_ps3", "r_sid.wad_ps3", "r_sir.wad_ps3",
    "r_sk2.wad_ps3", "r_sk3.wad_ps3", "r_sk4.wad_ps3", "r_sk5.wad_ps3",
    "r_ska.wad_ps3", "r_skb.wad_ps3", "r_skc.wad_ps3", "r_skd.wad_ps3",
    "r_skf.wad_ps3", "r_sks.wad_ps3", "r_thblt0.wad_ps3", "r_thblt1.wad_ps3",
    "r_thblt2.wad_ps3", "r_wpn0_0.wad_ps3", "r_wpn0_1.wad_ps3", "r_wpn0_2.wad_ps3",
    "r_wpn0_3.wad_ps3", "r_wpn0_4.wad_ps3", "r_wpn0_5.wad_ps3", "r_wpn1_0.wad_ps3",
    "r_wpn1_1.wad_ps3", "r_wpn1_2.wad_ps3", "r_wpn1_3.wad_ps3", "r_wpn1_4.wad_ps3",
    "r_wpn1_5.wad_ps3", "r_wpn2_0.wad_ps3", "r_wpn2_1.wad_ps3", "r_wpn2_2.wad_ps3",
    "r_wpn2_3.wad_ps3", "r_wpn2_4.wad_ps3", "r_wpn2_5.wad_ps3", "r_wpn3_0.wad_ps3",
    "r_wpn3_1.wad_ps3", "r_wpn3_2.wad_ps3", "r_wpn3_3.wad_ps3", "r_wpn3_4.wad_ps3",
    "r_wpn3_5.wad_ps3", "r_wpn4_0.wad_ps3", "r_wpn4_1.wad_ps3", "r_wpn4_2.wad_ps3",
    "r_wpn4_3.wad_ps3", "r_wpn4_4.wad_ps3", "r_wpn4_5.wad_ps3", "r_wpn5_0.wad_ps3",
    "r_wpn5_1.wad_ps3", "r_wpn5_2.wad_ps3", "r_wpn5_3.wad_ps3", "r_wpn5_4.wad_ps3",
    "r_wpn5_5.wad_ps3", "sewr01.wad_ps3", "sewr02.wad_ps3",
#else
    "atlas210.wad_ps3", "atlas220.wad_ps3", "atlas230.wad_ps3", "atlas235.wad_ps3",
    "atlas240.wad_ps3", "atlas247.wad_ps3", "atlas250.wad_ps3", "bog05.wad_ps3",
    "bog10.wad_ps3", "bog20.wad_ps3", "bog210.wad_ps3", "bog215.wad_ps3",
    "bog220.wad_ps3", "bog225.wad_ps3", "bog245.wad_ps3", "bog250.wad_ps3",
    "bog30.wad_ps3", "bog35.wad_ps3", "bog40.wad_ps3", "bog45.wad_ps3",
    "bog70.wad_ps3", "bog75.wad_ps3", "bog80.wad_ps3", "bog85.wad_ps3",
    "bog87.wad_ps3", "bog90.wad_ps3", "cmbt11.wad_ps3", "cmbt12.wad_ps3",
    "cmbt13.wad_ps3", "cmbt21.wad_ps3", "cmbt22.wad_ps3", "cmbt23.wad_ps3",
    "cmbt31.wad_ps3", "cmbt32.wad_ps3", "cmbt33.wad_ps3", "cmbt41.wad_ps3",
    "cmbt42.wad_ps3", "cmbt43.wad_ps3", "cmbt51.wad_ps3", "cmbt52.wad_ps3",
    "cmbt53.wad_ps3", "cmbt61.wad_ps3", "cmbt62.wad_ps3", "cmbt63.wad_ps3",
    "cmbt71.wad_ps3", "cmbt72.wad_ps3", "cmbt73.wad_ps3", "free11.wad_ps3",
    "free12.wad_ps3", "free13.wad_ps3", "isle06.wad_ps3", "isle08.wad_ps3",
    "isle10.wad_ps3", "isle12.wad_ps3", "isle13.wad_ps3", "isle14.wad_ps3",
    "isle15.wad_ps3", "isle16.wad_ps3", "isle20.wad_ps3", "isle30.wad_ps3",
    "isle40.wad_ps3", "isle42.wad_ps3", "isle44.wad_ps3", "isle45.wad_ps3",
    "isle46.wad_ps3", "isle47.wad_ps3", "pal05.wad_ps3", "pal10.wad_ps3",
    "pal15.wad_ps3", "pal17.wad_ps3", "pal20.wad_ps3", "pal25.wad_ps3",
    "pal30.wad_ps3", "pal35.wad_ps3", "pal40.wad_ps3", "pal43.wad_ps3",
    "pal45.wad_ps3", "pal50.wad_ps3", "pal55.wad_ps3", "pal60.wad_ps3",
    "pal70.wad_ps3", "pal80.wad_ps3", "pal85.wad_ps3", "pal90.wad_ps3",
    "pal95.wad_ps3", "pal97.wad_ps3", "pega10.wad_ps3", "pega30.wad_ps3",
    "pega35.wad_ps3", "pega40.wad_ps3", "pega42.wad_ps3", "pega45.wad_ps3",
    "pega47.wad_ps3", "pega50.wad_ps3", "pega52.wad_ps3", "pega60.wad_ps3",
    "pega70.wad_ps3", "pega79.wad_ps3", "r_archer00.wad_ps3", "r_archer10.wad_ps3",
    "r_barbarian.wad_ps3", "r_bkarmy00.wad_ps3", "r_boar00.wad_ps3", "r_boatlow.wad_ps3",
    "r_bones00.wad_ps3", "r_bug10.wad_ps3", "r_bug20.wad_ps3", "r_captan00.wad_ps3",
    "r_captan10.wad_ps3", "r_cerbus00.wad_ps3", "r_cerbus10.wad_ps3", "r_cerbus20.wad_ps3",
    "r_cerpup00.wad_ps3", "r_colsus00.wad_ps3", "r_colsus01.wad_ps3", "r_colsus02.wad_ps3",
    "r_colsus03.wad_ps3", "r_cyclop00.wad_ps3", "r_cyclop01.wad_ps3", "r_cyclop30.wad_ps3",
    "r_deadb00.wad_ps3", "r_deadbfloat00.wad_ps3", "r_deadbsp.wad_ps3", "r_fatmed.wad_ps3",
    "r_greekf00.wad_ps3", "r_greekm00.wad_ps3", "r_grifin00.wad_ps3", "r_grifin01.wad_ps3",
    "r_grifin02.wad_ps3", "r_grifin10.wad_ps3", "r_harpy00.wad_ps3", "r_harpy10.wad_ps3",
    "r_harpy20.wad_ps3", "r_harpy30.wad_ps3", "r_harpy40.wad_ps3", "r_hero00.wad_ps3",
    "r_hero01.wad_ps3", "r_hero02.wad_ps3", "r_hero10.wad_ps3", "r_hero11.wad_ps3",
    "r_hero12.wad_ps3", "r_hero13.wad_ps3", "r_hero14.wad_ps3", "r_hero15.wad_ps3",
    "r_hero16.wad_ps3", "r_icarus.wad_ps3", "r_kraken.wad_ps3", "r_kraken10.wad_ps3",
    "r_lglsca.wad_ps3", "r_m_earth0.wad_ps3", "r_m_earth1.wad_ps3", "r_m_earth2.wad_ps3",
    "r_m_elctrc0.wad_ps3", "r_m_elctrc1.wad_ps3", "r_m_elctrc2.wad_ps3", "r_m_lghtn2.wad_ps3",
    "r_m_medusa0.wad_ps3", "r_m_medusa1.wad_ps3", "r_m_medusa2.wad_ps3", "r_m_wind0.wad_ps3",
    "r_m_wind1.wad_ps3", "r_m_wind2.wad_ps3", "r_medusa00.wad_ps3", "r_medusa10.wad_ps3",
    "r_medusa20.wad_ps3", "r_mintar00.wad_ps3", "r_mintar30.wad_ps3", "r_mintar40.wad_ps3",
    "r_mintar41.wad_ps3", "r_mrhand00.wad_ps3", "r_orderl00.wad_ps3", "r_orderl10.wad_ps3",
    "r_orderp00.wad_ps3", "r_orders00.wad_ps3", "r_orders01.wad_ps3", "r_orders02.wad_ps3",
    "r_orders03.wad_ps3", "r_orders05.wad_ps3", "r_orders10.wad_ps3", "r_pegasus.wad_ps3",
    "r_perma.wad_ps3", "r_perseus.wad_ps3", "r_phoenix.wad_ps3", "r_phoenix10.wad_ps3",
    "r_priest10.wad_ps3", "r_prome00.wad_ps3", "r_rabdog00.wad_ps3", "r_raven00.wad_ps3",
    "r_rharch00.wad_ps3", "r_rhsold00.wad_ps3", "r_rider00.wad_ps3", "r_rider10.wad_ps3",
    "r_rock00.wad_ps3", "r_rock01.wad_ps3", "r_rock10.wad_ps3", "r_s_bone0.wad_ps3",
    "r_s_bone1.wad_ps3", "r_s_bone2.wad_ps3", "r_s_hammer0.wad_ps3", "r_s_hammer1.wad_ps3",
    "r_s_hammer2.wad_ps3", "r_s_olympus0.wad_ps3", "r_s_olympus1.wad_ps3", "r_s_olympus2.wad_ps3",
    "r_s3hand00.wad_ps3", "r_s3hand01.wad_ps3", "r_s3hand02.wad_ps3", "r_s3hand03.wad_ps3",
    "r_s3hand04.wad_ps3", "r_s3hand05.wad_ps3", "r_s3hand06.wad_ps3", "r_satyr00.wad_ps3",
    "r_satyr10.wad_ps3", "r_savept.wad_ps3", "r_shella.wad_ps3", "r_siren00.wad_ps3",
    "r_siren10.wad_ps3", "r_sister01.wad_ps3", "r_sister02.wad_ps3", "r_sister3a.wad_ps3",
    "r_sister3b.wad_ps3", "r_sister3c.wad_ps3", "r_skelly00.wad_ps3", "r_skelly10.wad_ps3",
    "r_spartan.wad_ps3", "r_spirebell00.wad_ps3", "r_spsold10.wad_ps3", "r_theseus.wad_ps3",
    "r_train00.wad_ps3", "r_trold00.wad_ps3", "r_tryng00.wad_ps3", "r_twin00.wad_ps3",
    "r_twin01.wad_ps3", "r_weapon0_0.wad_ps3", "r_weapon0_1.wad_ps3", "r_weapon0_2.wad_ps3",
    "r_weapon0_3.wad_ps3", "r_weapon0_4.wad_ps3", "r_weapon0_5.wad_ps3", "r_weapon10_0.wad_ps3",
    "r_weapon10_1.wad_ps3", "r_weapon10_2.wad_ps3", "r_weapon10_3.wad_ps3", "r_weapon10_4.wad_ps3",
    "r_weapon10_5.wad_ps3", "r_weapon13_0.wad_ps3", "r_weapon13_1.wad_ps3", "r_weapon13_2.wad_ps3",
    "r_weapon13_3.wad_ps3", "r_weapon13_4.wad_ps3", "r_weapon13_5.wad_ps3", "r_weapon15_0.wad_ps3",
    "r_weapon15_1.wad_ps3", "r_weapon15_2.wad_ps3", "r_weapon15_3.wad_ps3", "r_weapon15_4.wad_ps3",
    "r_weapon15_5.wad_ps3", "r_weapon16_0.wad_ps3", "r_weapon16_1.wad_ps3", "r_weapon16_2.wad_ps3",
    "r_weapon16_3.wad_ps3", "r_weapon16_4.wad_ps3", "r_weapon16_5.wad_ps3", "r_wraith00.wad_ps3",
    "r_wraith10.wad_ps3", "r_zeus.wad_ps3", "r_zeusbig.wad_ps3", "r_zeusswd.wad_ps3",
    "rhod10.wad_ps3", "rhod15.wad_ps3", "rhod16.wad_ps3", "rhod20.wad_ps3",
    "rhod23.wad_ps3", "rhod24.wad_ps3", "rhod25.wad_ps3", "rhod27.wad_ps3",
    "rhod30.wad_ps3", "rhod40.wad_ps3", "rhod45.wad_ps3", "rhod50.wad_ps3",
    "rhod55.wad_ps3", "spir10.wad_ps3", "spir15.wad_ps3", "spir20.wad_ps3",
    "spir22.wad_ps3", "spir30.wad_ps3", "spir35.wad_ps3", "spir37.wad_ps3",
    "spir38.wad_ps3", "spir40.wad_ps3", "spir50.wad_ps3", "zeus10.wad_ps3",
    "world.wad_ps3",
#endif
};

namespace {

fios::scheduler* sched() { return reinterpret_cast<MediaState*>(g_006d0730)->scheduler; }
u8* movie_bytes() { return reinterpret_cast<u8*>(&g_movie); }   // the movie player's state (movie.cpp)

// @gow1 001bee6c @gow2 002b3830  completion callback of the asynchronous close: the op deletes itself
s32 close_done(void*, fios::op* o, s32 event, void*) {
    if (event == fios::kOpEventComplete) {
        bep<fios::op> one = o;
        fios::op_wait_multiple(1, &one, 0);
        fios::scheduler_delete_op(sched(), o);
    }
    return 0;
}

}  // namespace

// @gow1 001bf028 @gow2 002b39ec  a disc error: nothing more is read; the system callbacks run (0.5 ms apart) until the
// system asks the game to quit, then the game shuts down
void media_fatal_error(u32 err) {
    // (port) no system menu sends the quit event here, so the wait would never end: report and stop
    if (!platform::g_sysutil->exit_requested) gowc::fatal("media: disc read error 0x%08x", err);
    while (!platform::g_sysutil->exit_requested) {
        cellSysutilCheckCallback();
        sys_timer_usleep(500);
    }
    engine::main_shutdown();
}

// @gow1 001bf094 @gow2 002b3a58  the file `path` (lower-cased) exists; a stat error other than "not found" is fatal
bool media_file_exists(const char* path) {
    char p[0x104];
    std::memset(p, 0, sizeof p);
    std::strcpy(p, path);
    path_to_lower(p);
    u8 result = 0;
    fios::op* o = fios::scheduler_stat_op(sched(), nullptr, p, &result, fios::kStatFileExists);
    const s32 err = fios::op_sync_wait(o, nullptr);
    if (u32(err) == 0x80010705u) return false;
    if (err != 0) {
        media_fatal_error(u32(err));
        return false;
    }
    return result != 0;
}

// @gow1 001bf168 @gow2 002b3b2c  the op in flight is dropped, the file closed in the background
void file_close(File* f) {
    if (f->op) {
        fios::scheduler_delete_op(sched(), f->op);
        f->op = nullptr;
    }
    if (f->fh) {
        // the PS3 clears only the first 0x20 bytes of the attributes (the rest is stack garbage)
        fios::opattr_t attr{};
        attr.callback = close_done;
        fios::scheduler_close_file(sched(), &attr, f->fh);
        f->fh = nullptr;
    }
}

// @gow1 001bf20c @gow2-open 002a9f00 @gow2 002b3bd0
void file_destroy(File* f) {
    f->vt = &g_file_vt;
    file_close(f);
    mem::free_checked(f);
}

// @gow1 001bf330 @gow2 002b3cf4  true once the open finished (opened or failed); a missing file is not fatal
bool file_poll_open(File* f) {
    fios::op* o = f->op;
    if (!o) return (u32(f->flags) & (kFileOpened | kFileFailed)) != 0;
    if (!u32(o->done)) return false;
    bep<fios::op> one = o;
    const s32 err = fios::op_wait_multiple(1, &one, 0);
    if (err == fios::kErrNoMem || err == fios::kErrNotFound) {
        f->flags = u32(f->flags) | kFileFailed;
    } else if (err == fios::kErrOk) {
        const s64 size = f->fh->size;
        f->flags = u32(f->flags) | kFileOpened;
        f->size = s32(size);
    } else {
        media_fatal_error(u32(err));
    }
    fios::scheduler_delete_op(sched(), f->op);
    f->op = nullptr;
    return true;
}

// @gow1 001bf44c @gow2 002b3e10  "/wad/<name>.wad_ps3" or "/_movies/<name>.m2v"; with kFileSync it waits for the open and
// tells whether the file exists
bool file_open_asset(File* f, const char* name, u32 flags) {
    char path[0x110];
    f->flags = flags;
    f->pos = 0;
    if (flags & (kFileWad | kFileMovie)) {   // otherwise nothing is opened
        if (flags & kFileWad)
            std::sprintf(path, "/wad/%s%s", name, ".wad_ps3");
        else
            std::sprintf(path, "/_movies/%s.m2v", name);
        path_to_lower(path);
        f->op = fios::scheduler_open_file(sched(), nullptr, path, fios::kO_RDONLY, &f->fh);
    }
    if (!(flags & kFileSync)) return true;
    while (!file_poll_open(f)) {
    }
    return f->fh.get() != nullptr;
}

// @gow1 001bf59c @gow2 002b3f60  a file by its path (lower-cased); a synchronous open of a must-exist file (0x80000000)
// also gets 0x8000; with kFileSync it waits for the open and tells whether the file exists
bool file_open(File* f, const char* path, u32 flags) {
    if ((flags & 0x80000200u) == 0x80000200u) flags |= 0x8000u;
    char p[0x104];
    f->pos = 0;
    f->flags = flags;
    std::memset(p, 0, sizeof p);
    std::strcpy(p, path);
    path_to_lower(p);
    f->op = fios::scheduler_open_file(sched(), nullptr, p, fios::kO_RDONLY, &f->fh);
    if (!(flags & kFileSync)) return true;
    while (!file_poll_open(f)) {
    }
    return f->fh.get() != nullptr;
}

// @gow1 001bf6dc @gow2 002b40a0  true when no asynchronous read is in flight (it is finished off here)
bool file_poll_read(File* f) {
    const u32 flags = f->flags;
    if ((flags & kFileSync) || !(flags & kFileReading)) return true;
    if (!u32(f->op->done)) return false;
    bep<fios::op> one = f->op;
    if (const s32 err = fios::op_wait_multiple(1, &one, 0)) media_fatal_error(u32(err));
    f->flags = u32(f->flags) & ~kFileReading;
    fios::scheduler_delete_op(sched(), f->op);
    f->op = nullptr;
    return true;
}

// @gow1 001bf7a0 @gow2 002b4164  reads the next bytes (at most to the end of the file); asynchronous unless kFileSync.
// Returns the byte count requested.
u32 file_read(File* f, void* buf, u32 size) {
    if (size == 0) return 0;
    const u32 pos = f->pos;
    const u32 left = u32(s32(f->size)) - pos;
    if (size >= left) {
        if (left == 0) return 0;
        size = left;
    }
    f->pos = pos + size;
    const u32 flags = f->flags;
    if (!(flags & kFileSync)) {
        f->flags = flags | kFileReading;
        f->op = fios::scheduler_read_file(sched(), nullptr, f->fh, buf, size, -1);
        return size;
    }
    fios::op* o = fios::scheduler_read_file(sched(), nullptr, f->fh, buf, size, -1);
    if (const s32 err = fios::op_sync_wait(o, nullptr)) media_fatal_error(u32(err));
    return size;
}

// ---- the snd_stream file functions (the FileIo 0x5316ac the game gives SCREAM's streams: the movies'
// .wav sound and the streamed music). The stream's "fd" is the FIOS file handle; every call waits.

// @gow1 001bf8fc @gow2 002b42c0  slot 2: the file `name` (lower-cased) opened read-only; -2 (and *fd 0) when it fails
s32 stream_file_open(const char* name, s32* fd, s32, s32, u32) {
    char path[0x104];
    std::memset(path, 0, sizeof path);
    std::strcpy(path, name);
    path_to_lower(path);
    bep<fios::filehandle> fh = nullptr;
    fios::op* o = fios::scheduler_open_file(sched(), nullptr, path, fios::kO_RDONLY, &fh);
    *fd = s32(addr_of(fh.get()));
    if (fios::op_sync_wait(o, nullptr) != 0) {
        *fd = 0;
        return -2;
    }
    *fd = s32(addr_of(fh.get()));
    return 0;
}

// @gow1 001bf2d4 @gow2 002b3c98  slot 4: seeks (whence 0 / 1 / 2: set / current / end); the new position, -3 on failure
s64 stream_file_seek(u32 fd, s64 offset, s32 whence, u32) {
    be<s64> pos = 0;
    if (fios::scheduler_seek_file_sync(sched(), nullptr, ptr<fios::filehandle>(fd), offset, u8(whence), &pos) != 0)
        return -3;
    return s64(pos);
}

// @gow1 001beee8 @gow2 002b38ac  slot 5: reads `size` bytes at the current position, due `ms` milliseconds from now;
// -4 on failure, else 0 and *got = size
s32 stream_file_read(u32 fd, void* buf, s32 size, s32* got, s32 ms, s32, u32) {
    fios::opattr_t attr{};
    // the PS3 multiplies the nanoseconds by its ticks-per-nanosecond double (0x8102a8)
    const u64 ns = u64(s64(ms)) * 1000000u;
    const f64 ticks = f64(ns) * (f64(platform::timebase_freq()) / 1e9);
    attr.deadline = s64(platform::timebase() + u64(ticks));
    fios::op* o = fios::scheduler_read_file(sched(), &attr, ptr<fios::filehandle>(fd), buf, s64(u32(size)), -1);
    if (fios::op_sync_wait(o, nullptr) != 0) {
        return -4;
    }
    *got = size;
    return 0;
}

// @gow1 001bf26c @gow2 002b3c30  slot 7: closed; -5 on failure
s32 stream_file_close(u32 fd, u32) {
    fios::op* o = fios::scheduler_close_file(sched(), nullptr, ptr<fios::filehandle>(fd));
    return fios::op_sync_wait(o, nullptr) == 0 ? 0 : -5;
}

// @gow1 004d68d8
const FileVt g_file_vt = {
    file_destruct, file_destroy, file_close, file_read, file_poll_read, nullptr,
};

// @gow1 001beb6c @gow2 002b3530  @gow1 001beb90 @gow2 002b3554
void file_construct(File* f) {
    f->op = nullptr;
    f->vt = &g_file_vt;
    f->size = -1;
    f->flags = 0;
    f->fh = nullptr;
}

// @gow1 001bf25c @gow2 002b3c20  @gow1 001bf24c @gow2-open 002a9f40 @gow2-open 002a9f50 @gow2 002b3c10
void file_destruct(File* f) {
    f->vt = &g_file_vt;
    file_close(f);
}

// The movie player's state (0x6d0cd0; GOW2 0x822958, these fields 8 bytes later): +0x614 its stage (0: none, 1..10 playing), +0x61c the movie may be
// skipped, +0x61d a skip was asked for.
namespace {
be<s32>& movie_stage() { return *reinterpret_cast<be<s32>*>(movie_bytes() + GOWC_PICK(0x614, 0x61c)); }
}

// @gow1 001d2370 @gow2 002bf4bc  1 when no movie plays (computed as (|stage| - 1) >> 31: only stage 0)
u32 movie_idle() {
    const s32 st = movie_stage();
    const u32 mag = u32(st < 0 ? -st : st);   // (INT_MIN stays INT_MIN, as with the PS3's xor / subtract)
    return (mag - 1) >> 31;
}

// @gow1 001d2394 @gow2 002bf4e0
void movie_set_skippable(u8 on) { movie_bytes()[GOWC_PICK(0x61c, 0x624)] = on; }

// @gow1 001d23a0 @gow2 002bf4ec  the skip request, read and cleared
u8 movie_take_skip() {
    const u8 v = movie_bytes()[GOWC_PICK(0x61d, 0x625)];
    movie_bytes()[GOWC_PICK(0x61d, 0x625)] = 0;
    return v;
}

// @gow1 001d23bc @gow2 002bf508  (P24: a File inside the stream state at 0x6d0cd0 + 0x620; GOW2 0x822958 + 0x628)
static void stream_file_init_and_destruction(int initialize, int priority) {
    File* f = reinterpret_cast<File*>(movie_bytes() + GOWC_PICK(0x620, 0x628));
    if (initialize == 1) {
        if (priority == 0xffff) file_construct(f);
    } else if (initialize == 0 && priority == 0xffff) {
        file_destruct(f);
    }
}
// @gow1 001d2450 @gow2 002bf59c
void stream_file_static_init() { stream_file_init_and_destruction(1, 0xffff); }
// @gow1 001d2440 @gow2-open 002b98e4 @gow2 002bf58c
void stream_file_static_term() { stream_file_init_and_destruction(0, 0xffff); }

// @gow1 001bec60 @gow2 002b3624  copies up to size bytes; the count copied
s32 memstream_read(MemStream* s, void* buf, u32 size) {
    s32 n = 0;
    auto* out = static_cast<u8*>(buf);
    while (s32(s->remaining) != 0 && u32(n) < size) {
        out[n++] = *s->cursor.get();
        s->remaining = s32(s->remaining) - 1;
        s->cursor = s->cursor.get() + 1;
    }
    return n;
}

// @gow1 001becd8 @gow2 002b369c
bool memstream_at_end(MemStream* s) { return s32(s->remaining) == 0; }

// @gow1 001becf8 @gow2 002b36bc  copies up to size bytes in; the count copied
s32 memstream_write(MemStream* s, const void* buf, s32 size) {
    if (s32(s->remaining) == 0 || size <= 0) return 0;
    const auto* in = static_cast<const u8*>(buf);
    s32 n = 0;
    do {
        *s->cursor.get() = in[n++];
        s->remaining = s32(s->remaining) - 1;
        s->cursor = s->cursor.get() + 1;
    } while (s32(s->remaining) != 0 && n < size);
    return n;
}

// @gow1 00393958 @gow2 0042b1a8
void memstream_destruct(MemStream* s) {
    s->vt = &g_memstream_vt;
    file_destruct(s);
}

// @gow1 00393918 @gow2 0042b168
void memstream_destroy(MemStream* s) {
    memstream_destruct(s);
    mem::free_checked(s);
}

const FileVt g_memstream_vt = {
    reinterpret_cast<void (*)(File*)>(memstream_destruct),
    reinterpret_cast<void (*)(File*)>(memstream_destroy),
    file_close,
    reinterpret_cast<u32 (*)(File*, void*, u32)>(memstream_read),
    reinterpret_cast<bool (*)(File*)>(memstream_at_end),
    reinterpret_cast<s32 (*)(File*, const void*, s32)>(memstream_write),
};

// the name a file without one reports
// @gow1 001bebb4 @gow2 002b3578
const char* media_file_no_name() { return "?"; }

// true unless the open failed
// @gow1 001bebbc @gow2 002b3580
bool file_found(const File* f) { return (u32(f->flags) & kFileFailed) == 0; }

// ---- the open C file table (0x52b630, 32 slots)
// @gow1 001bebcc @gow2 002b3590  into the first free slot (none free: dropped)
void open_files_add(s32 f) {
    for (u32 i = 0; i < 0x20; ++i) {
        if (s32(g_0052b630[i]) < 0) {
            g_0052b630[i] = f;
            return;
        }
    }
}
// @gow1 001bec14 @gow2 002b35d8
void open_files_remove(s32 f) {
    for (u32 i = 0; i < 0x20; ++i) {
        if (s32(g_0052b630[i]) == f) {
            g_0052b630[i] = -1;
            return;
        }
    }
}
// @gow1 001bedec @gow2 002b37b0  the sound unit's SMPD update, then every open file closed
void open_files_close_all() {
    sound::smpd_update();
    for (u32 i = 0; i < 0x20; ++i) {
        if (s32(g_0052b630[i]) >= 0) {
            fn_0031b150(ptr<void>(u32(g_0052b630[i])));
            g_0052b630[i] = -1;
        }
    }
}

// fn(name, arg) for each of the game's 223 wad names
// @gow1 001bed70 @gow2 002b3734
void wad_names_each(void* arg, void (*fn)(const char* name, void* arg)) {
    for (u32 i = 0; i < GOWC_PICK(0xdf, 0x125); ++i) fn(k_wad_names[i], arg);
}

}  // namespace gowc::media
