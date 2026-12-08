// SuperMedo God of War Collection PC - decompiled GOW1 (P23): building the FIOS stack at boot
// (media_fios_init 0x1bfb34, called through 0x1c0024) and the game's EDGE zlib decompressor it registers
// with the dearchiver (vtable 0x4d68f8, 0x2f00 bytes: an SPU inflate task on its own taskset in "BP_Misc").
#include <atomic>
#include <bit>
#include <cstring>

#include "gowc/game.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/media.h"
#include "sdk/edge_zlib.h"
#include "sdk/fios/fios.h"
#include "sdk/cxxrt.h"
#include "sdk/libc.h"
#include "sdk/spurs.h"

extern "C" gowc::u8 g_006d0730[];
extern "C" gowc::bep<gowc::u8> g_00810340;   // the SPURS manager (spurs_manager.cpp)

namespace gowc::media {

using namespace ps3;

// the game's decompressor: fios::decompressor plus the EDGE zlib inflate machinery
struct ZlibDecompressor {
    fios::decompressor base;              // 0x00 vt 0x4d68f8 (base class 0x4d6930), type 'zlib'
    u8 _18[0x80 - 0x18];
    u8 context_save[0xc00];               // 0x80 the inflate task's saved context
    u8 _c80[0x1080 - 0xc80];
    CellSpursTaskset taskset;             // 0x1080 "edgeDecompressorTaskset"
    CellSpursEventFlag event_flag;        // 0x2980
    u8 queue_buffer[0x200];               // 0x2a00 the inflate queue (header + 12 entries)
    be<u32> busy_mask;                    // 0x2c00 bit n: jobs[n] in use (0xffff: all)
    fios::decompress_request jobs[16];    // 0x2c04 the started requests (busy: being inflated)
    bep<CellSpurs> spurs;                 // 0x2ec4
    bep<CellSpursTaskset> taskset_ptr;    // 0x2ec8 0 when the taskset could not be created
    bep<CellSpursLFQueue> queue;          // 0x2ecc
    be<u32> queue_entries;                // 0x2ed0
    be<s32> task_id;                      // 0x2ed4 -1: none
    u8 ready;                             // 0x2ed8
    u8 _2ed9[0x2f00 - 0x2ed9];
};
GOWC_OFFSET(ZlibDecompressor, taskset, 0x1080);
GOWC_OFFSET(ZlibDecompressor, event_flag, 0x2980);
GOWC_OFFSET(ZlibDecompressor, task_id, 0x2ed4);
GOWC_SIZE(ZlibDecompressor, 0x2f00);

// the decompressor constructor's fields (inlined twice in media_fios_init, the second time with the SPURS
// instance and taskset); capability bits 0x8000/0x2000/0x800 set, 0x4000/0x1000/0x400 cleared
static void zlib_decompressor_fields(ZlibDecompressor* d, CellSpurs* spurs, CellSpursTaskset* taskset) {
    u8* raw = reinterpret_cast<u8*>(&d->base.caps);
    std::memset(raw, 0, 6);
    d->base.max_block = 0x10000;
    d->base.max_compressed = 0x10000;
    d->base.caps = (u64(d->base.caps) & 0x3ff) | 0xa800;
    d->busy_mask = 0;
    d->task_id = -1;
    d->spurs = spurs;
    d->taskset_ptr = taskset;
    d->queue = nullptr;
    d->queue_entries = 0;
    d->ready = 0;
}

// vtable 0x4d68f8 slot 6
// @gow1 00393a60 @gow2 0042b2b0
static u32 zlib_context_save_size(ZlibDecompressor*) { return edge::zlib_inflate_task_context_save_size(); }
// slot 7
// @gow1 00393a34 @gow2 0042b284
static u32 zlib_queue_size(ZlibDecompressor*, u32 entries) { return edge::zlib_inflate_queue_size(entries); }
// slot 8
// @gow1 003939f8 @gow2 0042b248
static CellSpursLFQueue* zlib_create_queue(ZlibDecompressor* d) {
    return edge::zlib_create_inflate_queue(d->spurs, d->queue_entries, d->queue_buffer, sizeof(d->queue_buffer));
}
// slot 9
// @gow1 003939c0 @gow2 0042b210
static s32 zlib_create_task(ZlibDecompressor* d) {
    return s32(edge::zlib_create_inflate_task(d->taskset_ptr, d->context_save, d->queue));
}

// slot 10: the request queued for the inflate task (the 2-byte zlib header skipped), work flag 1
// @gow1 00393968 @gow2 0042b1b8
static void zlib_queue_add(ZlibDecompressor* d, const u8* in, u32 in_size, void* out, u16 skip_before, u32 out_size,
                           u16 skip_after, be<u32>* counter, CellSpursEventFlag* ef, u16 bits) {
    edge::zlib_add_inflate_queue_element(d->queue, in + 2, in_size - 2, out, skip_before, out_size, skip_after, counter,
                                         ef, bits, 1);
}

// the vtables: cell::fios::object (0x4d69a0, its copy 0x4d6988), cell::fios::decompressor (0x4d6968), the EDGE
// zlib base (0x4d6930) and the game's one (0x4d68f8) with five more slots
struct ZlibDecompressorVt : fios::DecompressorVt {
    u32 (*context_save_size)(ZlibDecompressor* d);                       // 0x18
    u32 (*queue_size)(ZlibDecompressor* d, u32 entries);                 // 0x1c
    CellSpursLFQueue* (*create_queue)(ZlibDecompressor* d);              // 0x20
    s32 (*create_task)(ZlibDecompressor* d);                             // 0x24
    void (*queue_add)(ZlibDecompressor* d, const u8* in, u32 in_size, void* out, u16 skip_before, u32 out_size,
                      u16 skip_after, be<u32>* counter, CellSpursEventFlag* ef, u16 bits);   // 0x28
};
struct FiosObjectVt {
    void (*dtor)(fios::decompressor* self);      // 0x00
    void (*destroy)(fios::decompressor* self);   // 0x04
};
extern const FiosObjectVt g_fios_object_vt;
extern const fios::DecompressorVt g_fios_decompressor_vt;
extern const ZlibDecompressorVt g_edge_zlib_base_vt, g_zlib_decompressor_vt;

static ZlibDecompressor* zd(fios::decompressor* d) { return reinterpret_cast<ZlibDecompressor*>(d); }
static const ZlibDecompressorVt* zvt(ZlibDecompressor* d) {
    return static_cast<const ZlibDecompressorVt*>(d->base.vt.get());
}
static void set_vt(fios::decompressor* d, const void* vt) {
    d->vt = static_cast<const fios::DecompressorVt*>(vt);
}

// @gow1 003938a0 @gow2 0042b0f0 @gow1 00394008 @gow2 0042b858  cell::fios::object's destructor (two copies)
static void fios_object_dtor(fios::decompressor* d) { set_vt(d, &g_fios_object_vt); }
// @gow1 00393870 @gow2 0042b0c0 @gow1 00393fd8 @gow2 0042b828
static void fios_object_destroy(fios::decompressor* d) {
    set_vt(d, &g_fios_object_vt);
    mem::free_checked(d);
}
// @gow1 00394050 @gow2 0042b8a0  cell::fios::decompressor's destructor
static void fios_decompressor_dtor(fios::decompressor* d) {
    set_vt(d, &g_fios_decompressor_vt);
    set_vt(d, &g_fios_object_vt);
}
// @gow1 00394014 @gow2 0042b864
static void fios_decompressor_destroy(fios::decompressor* d) {
    set_vt(d, &g_fios_decompressor_vt);
    set_vt(d, &g_fios_object_vt);
    mem::free_checked(d);
}

// the EDGE base's teardown: not ready, the event flag off its queue (when there is a SPURS), the taskset shut
// down and joined
static void edge_base_teardown(ZlibDecompressor* d) {
    set_vt(&d->base, &g_edge_zlib_base_vt);
    d->ready = 0;
    if (d->spurs) cellSpursEventFlagDetachLv2EventQueue(&d->event_flag);
    if (CellSpursTaskset* ts = d->taskset_ptr.get()) {
        cellSpursShutdownTaskset(ts);
        cellSpursJoinTaskset(d->taskset_ptr.get());
        d->taskset_ptr = nullptr;
    }
    set_vt(&d->base, &g_fios_decompressor_vt);
    set_vt(&d->base, &g_fios_object_vt);
}
// @gow1 00394118 @gow2 0042b968  the EDGE base's destructor
static void edge_base_dtor(fios::decompressor* d) { edge_base_teardown(zd(d)); }
// @gow1 00394064 @gow2 0042b8b4
static void edge_base_destroy(fios::decompressor* d) {
    edge_base_teardown(zd(d));
    mem::free_checked(d);
}

// the game decompressor's teardown: its queue destroyed first
static void zlib_teardown(ZlibDecompressor* d) {
    set_vt(&d->base, &g_zlib_decompressor_vt);
    if (d->queue) {
        edge::zlib_destroy_inflate_queue(d->queue);
        d->queue = nullptr;
    }
    edge_base_teardown(d);
}
// @gow1 00393e9c @gow2 0042b6ec
static void zlib_dtor(fios::decompressor* d) { zlib_teardown(zd(d)); }
// @gow1 003941c0 @gow2 0042ba10
static void zlib_destroy(fios::decompressor* d) {
    zlib_teardown(zd(d));
    mem::free_checked(d);
}

// @gow1 003937b4 @gow2 0042b004  start, then wait for it (the result size into the request)
static s32 decompressor_decompress(fios::decompressor* d, fios::decompress_request* r) {
    const fios::DecompressorVt* vt = d->vt.get();
    void* job = vt->start(d, r);
    return vt->wait(d, job, &r->dst_size);
}

// a compare-and-swap on a big-endian word
static bool cas_be(be<u32>* w, u32 have, u32 want) {
    u32 expect = __builtin_bswap32(have);
    return __atomic_compare_exchange_n(reinterpret_cast<u32*>(w), &expect, __builtin_bswap32(want), false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

// @gow1 00393c2c @gow2 0042b47c  a free job slot taken (bit n of the busy mask, searched from the slot last tried; NB with all
// 16 in use the PS3 code stores the stale value it last computed and takes the slot last tried), the request
// copied there and marked busy, its event-flag bit cleared and the inflate queued: the whole block into dst
// (with no dst_part, or with both), else (dst_part without dst) only the part's bytes of the block straight into
// dst_part. 0 when not ready.
static void* zlib_start(fios::decompressor* base, fios::decompress_request* r) {
    ZlibDecompressor* d = zd(base);
    if (!d->ready) return nullptr;
    u32 slot = 0, want = 0;
    for (;;) {
        std::atomic_thread_fence(std::memory_order_acquire);   // lwsync
        const u32 have = u32(d->busy_mask);
        if (have != 0xffff) {
            while (have & (1u << slot)) slot = (slot + 1) & 15;
            want = have | (1u << slot);
        }
        if (cas_be(&d->busy_mask, have, want)) break;
    }
    fios::decompress_request* job = &d->jobs[slot];
    std::memcpy(static_cast<void*>(job), r, 0x28);
    job->busy = 1;
    const u16 flag = u16(1u << slot);
    cellSpursEventFlagClear(&d->event_flag, flag);
    const ZlibDecompressorVt* vt = zvt(d);
    if (!r->dst_part) {
        vt->queue_add(d, r->src.get(), r->src_size, r->dst.get(), 0, r->dst_size, 0, &job->busy, &d->event_flag, flag);
    } else if (r->dst) {
        vt->queue_add(d, r->src.get(), r->src_size, r->dst.get(), 0, r->dst_size, 0, &job->busy, &d->event_flag, flag);
    } else {
        const u32 off = r->part_offset, size = r->part_size;
        vt->queue_add(d, r->src.get(), r->src_size, r->dst_part.get(), u16(off), size,
                      u16(u32(r->dst_size) - (off + size)), &job->busy, &d->event_flag, flag);
    }
    return job;
}

// @gow1 00393844 @gow2 0042b094  the job's inflate is done
static bool zlib_is_done(fios::decompressor*, void* job) {
    std::atomic_thread_fence(std::memory_order_acquire);   // lwsync
    return u32(static_cast<fios::decompress_request*>(job)->busy) == 0;
}

// @gow1 00393a88 @gow2 0042b2d8  waits (on the job's event-flag bit) until the job is done; a part asked for with a whole-block
// output is copied out of it; the size (the part's, else the block's) to *out_size; the slot cleared and freed.
// -1 for no job.
static s32 zlib_wait(fios::decompressor* base, void* job_p, be<u32>* out_size) {
    ZlibDecompressor* d = zd(base);
    if (!job_p) return -1;
    auto* job = static_cast<fios::decompress_request*>(job_p);
    const u32 slot = u32(reinterpret_cast<u8*>(job) - reinterpret_cast<u8*>(d->jobs)) / 0x2c;
    const u16 flag = u16(1u << slot);
    be<u16> bits = flag;
    while (u32(job->busy) != 0) cellSpursEventFlagWait(&d->event_flag, &bits, 1);
    u32 size = job->dst_size;
    if (job->dst_part) {
        if (job->dst) std::memcpy(job->dst_part.get(), job->dst.get() + u32(job->part_offset), job->part_size);
        if (job->dst_part) size = job->part_size;
    }
    *out_size = size;
    job->busy = 0;
    std::memset(static_cast<void*>(job), 0, 0x28);
    for (;;) {
        std::atomic_thread_fence(std::memory_order_acquire);   // lwsync
        const u32 have = u32(d->busy_mask);
        if (cas_be(&d->busy_mask, have, have & ~u32(flag))) break;
    }
    return 0;
}

static void* pure_start(fios::decompressor*, fios::decompress_request*) { sdk::pure_virtual_called(); }
static bool pure_is_done(fios::decompressor*, void*) { sdk::pure_virtual_called(); }
static s32 pure_wait(fios::decompressor*, void*, be<u32>*) { sdk::pure_virtual_called(); }
static u32 pure_context_save_size(ZlibDecompressor*) { sdk::pure_virtual_called(); }
static u32 pure_queue_size(ZlibDecompressor*, u32) { sdk::pure_virtual_called(); }
static CellSpursLFQueue* pure_create_queue(ZlibDecompressor*) { sdk::pure_virtual_called(); }
static s32 pure_create_task(ZlibDecompressor*) { sdk::pure_virtual_called(); }
static void pure_queue_add(ZlibDecompressor*, const u8*, u32, void*, u16, u32, u16, be<u32>*, CellSpursEventFlag*, u16) {
    sdk::pure_virtual_called();
}

const FiosObjectVt g_fios_object_vt = {fios_object_dtor, fios_object_destroy};                // @gow1 004d69a0 @gow2 00517470
static const FiosObjectVt k_fios_object_vt_copy = {fios_object_dtor, fios_object_destroy};   // @gow1 004d6988
const fios::DecompressorVt g_fios_decompressor_vt = {
    fios_decompressor_dtor, fios_decompressor_destroy, decompressor_decompress, pure_start, pure_is_done, pure_wait,
};   // @gow1 004d6968 @gow2 00517438
const ZlibDecompressorVt g_edge_zlib_base_vt = {
    {edge_base_dtor, edge_base_destroy, decompressor_decompress, zlib_start, zlib_is_done, zlib_wait},
    pure_context_save_size, pure_queue_size, pure_create_queue, pure_create_task, pure_queue_add,
};   // @gow1 004d6930 @gow2 00517400
const ZlibDecompressorVt g_zlib_decompressor_vt = {
    {zlib_dtor, zlib_destroy, decompressor_decompress, zlib_start, zlib_is_done, zlib_wait},
    zlib_context_save_size, zlib_queue_size, zlib_create_queue, zlib_create_task, zlib_queue_add,
};   // @gow1 004d68f8 @gow2 005173c8

// @gow1 001bfb34 @gow2 002b44f8
static void media_fios_init(MediaState* m) {
    fios::fios_parameters_t params{};
    params.size = 0x40;
    params.version = 0x01324000;
    params.alloc = reinterpret_cast<fios::allocator*>(m);
    params.shared_paths = 0;
    params.max_path = 0x100;
    params.platform = nullptr;
    static const u32 kThreadParams[11] = {0, 0x64, 0x63, 0x101, 0x3e8, 0x5dc, 0x10000, 0x8000, 0x10000, 0x8000,
                                          0x8000};   // 0x478204
    for (int i = 0; i < 11; ++i) params.thread_params[i] = kThreadParams[i];
    fios::FIOSInit(&params);

    mem::heap_push(mem::g_heaps.bp);
    const char* root = media_root();
    auto* pm = static_cast<fios::ps3media*>(fios::allocate(0x3f0, 0x10000100, 3));
    fios::ps3media_construct(pm, root);
    m->ps3media = pm;

    CellSpurs* spurs = reinterpret_cast<bep<CellSpurs>*>(g_00810340.get() + 4)->get();   // the "BP_Misc" instance
    auto* d = static_cast<ZlibDecompressor*>(mem::alloc_aligned(0x2f00, 0x80));
    d->base.vt = &g_edge_zlib_base_vt;
    zlib_decompressor_fields(d, nullptr, nullptr);
    d->base.vt = &g_zlib_decompressor_vt;
    d->base.type = 0x7a6c6962;   // 'zlib'

    CellSpursTaskset* taskset = nullptr;
    if (spurs) {
        CellSpursTasksetAttribute attr;
        static const u8 kPriority[8] = {15, 15, 15, 15, 15, 15, 15, 15};   // 0x478230
        if (_cellSpursTasksetAttributeInitialize(&attr, 1, 0x280001, 0, kPriority, 8) == 0 &&
            cellSpursTasksetAttributeSetName(&attr, "edgeDecompressorTaskset") == 0 &&
            cellSpursCreateTasksetWithAttribute(spurs, &d->taskset, &attr) == 0)
            taskset = &d->taskset;
    }
    zlib_decompressor_fields(d, spurs, taskset);
    if (spurs && taskset && zlib_context_save_size(d) <= 0x1000 &&
        _cellSpursEventFlagInitialize(d->spurs, nullptr, &d->event_flag, CELL_SPURS_EVENT_FLAG_CLEAR_AUTO,
                                      CELL_SPURS_EVENT_FLAG_SPU2PPU) == 0 &&
        cellSpursEventFlagAttachLv2EventQueue(&d->event_flag) == 0) {
        // as many queue entries as fit the 0x200-byte buffer
        do {
            d->queue_entries = u32(d->queue_entries) + 1;
        } while (zlib_queue_size(d, d->queue_entries) <= 0x200);
        d->queue_entries = u32(d->queue_entries) - 1;
        d->queue = zlib_create_queue(d);
        if (d->queue) {
            d->task_id = zlib_create_task(d);
            if (s32(d->task_id) != -1) {
                std::memset(static_cast<void*>(d->jobs), 0, sizeof(d->jobs));
                d->ready = 1;
            }
        }
    }

    m->decompressor = &d->base;
    auto* dear = static_cast<fios::dearchiver*>(fios::allocate(0xba8, 0x10000100, 3));
    fios::dearchiver_construct(dear, pm, m->decompressor, 0, 0, ".psarc");
    m->dearchiver = dear;
    m->scheduler = fios::scheduler_create_for_media(dear, nullptr);
    fios::scheduler_set_default(m->scheduler);
    fios::op* o = fios::scheduler_open_file(m->scheduler, nullptr, GOWC_PICK("/gow1.psarc", "/gow2.psarc"), 1, &m->psarc);
    fios::op_sync_wait(o, nullptr);
    mem::heap_pop();
}

// @gow1 001c0024 @gow2 002b49e8
void media_fios_init() { media_fios_init(reinterpret_cast<MediaState*>(g_006d0730)); }

// the FIOS stack taken down in reverse: the archive closed, the scheduler destroyed, then the dearchiver, the
// decompressor and the PS3 media deleted, FIOS terminated (nothing calls this in GOW1)
// @gow1 001bf9bc @gow2 002b4380
void media_fios_shutdown(MediaState* m) {
    fios::op* o = fios::scheduler_close_file(m->scheduler, nullptr, m->psarc);
    fios::op_sync_wait(o, nullptr);
    fios::scheduler_destroy(m->scheduler);
    if (fios::dearchiver* d = m->dearchiver.get()) d->vt->destroy(d);
    if (fios::decompressor* z = m->decompressor.get()) z->vt->destroy(z);
    if (fios::ps3media* p = m->ps3media.get()) p->vt->destroy(p);
    fios::FIOSTerminate();
}

}  // namespace gowc::media
