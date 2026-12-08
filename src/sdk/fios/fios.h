// SuperMedo God of War Collection PC - SDK replacement: Sony's FIOS 1.3.2 (File I/O Scheduler, "cell::fios"),
// linked statically into GOW1. Re-implemented natively, not decompiled.
//
// What the game uses FIOS for
//   Bluepoint's media layer (0x1be158-0x1c0058, globals at 0x6d0730) builds, at boot, the stack
//     scheduler -> dearchiver(".psarc", the game's 'zlib' decompressor) -> ps3media("/dev_bdvd/PS3_GAME/
//     USRDIR/GOW1/exec/")
//   opens "/gow1.psarc" through the scheduler (which mounts the archive: its ~3200 files, "/wad/*.wad_ps3",
//   "/_movies/*", sound streams..., then appear at their absolute paths) and from then on opens, reads,
//   seeks, closes and stats game files by path. Calls are asynchronous: each returns an op that the game
//   either waits for (op_sync_wait), polls through op::done (+0x90), or gets a completion callback for
//   (the fire-and-forget close at 0x1bf168). The game reads filehandle::size (+0x48) after an open.
//
// How the PC version works
//   * The objects the game sees keep their PS3 layout where the game touches them (op::done, the
//     filehandle size, the media vtables' slot 1); everything else in them is FIOS-private and native.
//   * Ops, filehandles and the scheduler are allocated through the game's fios::allocator (FIOSInit
//     parameters) with the PS3 sizes and allocation flags, kept in free lists and given back at shutdown.
//   * One worker thread per scheduler executes queued ops: earliest deadline first (deadline 0 = as soon as
//     possible), then higher priority, then submission order; ops on one filehandle stay in order; reads
//     run in 1 MB steps so urgent ops can overtake a long read. Completion sets op::done (release store),
//     wakes op_wait_multiple callers and calls the op's callback (kOpEventComplete) on the worker thread.
//     A callback may delete its op. Ops with opattr flag 0x80 run synchronously in the caller.
//   * ps3media reads files with cellFs* (src/sdk/ps3_api.h); the dearchiver mounts PSARC archives (header,
//     TOC, MD5 name lookup, manifest for directory queries), reads their blocks from the lower media and
//     inflates them on the CPU with zlib (raw deflate after the 2-byte zlib header, what EDGE zlib did on
//     SPU). The registered decompressor is only used for the PS3's algorithm check (its type tag must
//     match the archive's compression); the last inflated block is cached.
//   * Not reproduced: the disk/RAM caches, prefetching, the timing model, directory/write ops, the
//     SPU decompression jobs, PS3 thread priorities and stack sizes. The game uses none of them.
//
// FIOS spans 0x23fae0-0x264508 (the dearchiver at 0x23fae0-0x248e5c is part of it) plus inline functions
// emitted at 0x3fa788-0x3faac0. 0x264508-0x264d40 is EDGE zlib's inflate queue (called only by the game's
// decompressor, not FIOS) and 0x264d40-0x2719e0 is other code; neither is tagged here.
#pragma once
#include "gowc/types.h"

namespace gowc::fios {

// ---- error codes (err_t). Names are ours; values and meanings from the code that produces them.
enum : s32 {
    kErrOk = 0,
    kErrRetry = s32(0x80010701),      // internal: the dearchiver must reissue a block request
    kErrTimeout = s32(0x80010704),    // op_wait_multiple's deadline passed
    kErrNotFound = s32(0x80010705),   // no such file / empty or invalid path (cellFs EINVAL, ENOENT, ENAMETOOLONG)
    kErrBadHandle = s32(0x80010706),  // invalid filehandle (cellFs EBADF)
    kErrBadParam = s32(0x80010707),   // bad flags / arguments
    kErrCancelled = s32(0x80010708),  // the op was cancelled (deleted before it ran)
    kErrEof = s32(0x80010709),        // short read (cellFs ERANGE)
    kErrNoMem = s32(0x8001070a),      // allocation failed (cellFs ENOMEM); also a null op passed to a wait
    kErrBadOffset = s32(0x8001070b),  // seek/read offset out of range
    kErrAccess = s32(0x8001070e),     // file not open for reading (cellFs EPERM, EACCES)
    kErrReadOnly = s32(0x80010710),   // cellFs EROFS
    kErrMedia = s32(0x80010713),      // I/O error, media gone (cellFs ENOSYS, EIO, ENODEV, ENXIO, ENOTMOUNTED)
};

// open flags (filehandle::flags)
enum : u32 {
    kO_RDONLY = 1, kO_WRONLY = 2, kO_RDWR = 3, kO_CREAT = 4, kO_TRUNC = 8, kO_APPEND = 0x10,
    kO_NOPOOL = 0x80,   // filehandle allocated on its own (freed on close), not from the scheduler's pool
};
enum : s32 { kSEEK_SET = 0, kSEEK_CUR = 1, kSEEK_END = 2 };
enum : s32 { kOpEventComplete = 1 };   // callback events (the only one this port raises)
// stat-op kinds (scheduler_stat_op)
enum : u32 { kStatFull = 1, kStatFileSize = 3, kStatFileExists = 4, kStatDirExists = 5, kStatItemExists = 6 };

// ---- interfaces the game implements

// cell::fios::allocator (the game's subclass: vtable 0x4d69b0, heap 0x69952c). flags: bits 0-4 log2 of
// the alignment, bits 16-27 the purpose (0x1010 scheduler, 0x1030 filehandle, 0x1040 op, ...).
struct allocator;
struct AllocatorVt {
    void* (*allocate)(allocator* self, u32 size, u32 flags, const char* file, s32 line);           // 0x00
    void (*deallocate)(allocator* self, void* p, u32 flags, const char* file, s32 line);           // 0x04
    void* (*reallocate)(allocator* self, void* p, u32 size, u32 flags, const char* file, s32 line);  // 0x08
    void (*dtor)(allocator* self);                                                                 // 0x0c
    void (*destroy)(allocator* self);                                                              // 0x10
};
struct allocator {
    bep<const AllocatorVt> vt;
};

// cell::fios decompressor interface (root vtable 0x4d6968; the game's EDGE zlib one is 0x4d68f8).
struct decompress_request {          // 0x2c bytes
    bep<allocator> alloc;            // 0x00
    be<u32> _04, _08;                // 0x04 not set by FIOS
    bep<const u8> src;               // 0x0c compressed block
    be<u32> src_size;                // 0x10
    bep<u8> dst;                     // 0x14 whole-block output (0: decompress straight into dst_part)
    be<u32> dst_size;                // 0x18 uncompressed block size; receives the result size
    bep<u8> dst_part;                // 0x1c caller's buffer for one slice of the block
    be<u32> part_offset;             // 0x20 slice offset in the block
    be<u32> part_size;               // 0x24
    be<u32> busy;                    // 0x28
};
GOWC_SIZE(decompress_request, 0x2c);
struct decompressor;
struct DecompressorVt {
    void (*dtor)(decompressor* self);                                        // 0x00
    void (*destroy)(decompressor* self);                                     // 0x04
    s32 (*decompress)(decompressor* self, decompress_request* r);           // 0x08 start + wait
    void* (*start)(decompressor* self, decompress_request* r);              // 0x0c job handle, 0 = failed
    bool (*is_done)(decompressor* self, void* job);                          // 0x10
    s32 (*wait)(decompressor* self, void* job, be<u32>* out_size);           // 0x14
};
struct decompressor {
    bep<const DecompressorVt> vt;    // 0x00
    be<u32> type;                    // 0x04 compression four-cc ('zlib'), matched against the archive's
    be<u32> max_block;               // 0x08 0x10000
    be<u32> max_compressed;          // 0x0c 0x10000
    be<u64> caps;                    // 0x10 capability bits (bytes 0x14/0x15 read by the PS3 dearchiver)
};
GOWC_OFFSET(decompressor, caps, 0x10);

// ---- FIOSInit parameters (fios_parameters_t, copied to 0x52b8bc on the PS3)
struct fios_parameters_t {
    be<u32> size;                    // 0x00 must be 0x40
    be<u32> version;                 // 0x04 must be 0x01324000 (1.3.2)
    bep<allocator> alloc;            // 0x08 required
    u8 shared_paths;                 // 0x0c 0: every op/filehandle carries its own path buffer
    u8 _0d;
    be<u16> max_path;                // 0x0e path buffer size (clamped to 2..0x100, even)
    bep<void> platform;              // 0x10 platform function table (memcpy...), 0 = built-in
    be<u32> thread_params[11];       // 0x14 PS3 thread priorities/stack sizes (unused on PC)
};
GOWC_SIZE(fios_parameters_t, 0x40);

// ---- ops
struct scheduler;
struct filehandle;
struct op;
using callback_proc = s32(void* context, op* o, s32 event, void* param);

struct opattr_t {
    be<s64> deadline;                // 0x00 timebase ticks (platform::timebase); 0 = as soon as possible
    s8 priority;                     // 0x08 higher runs first among equal deadlines
    u8 _09[3];
    bfn<callback_proc> callback;     // 0x0c called on completion (kOpEventComplete)
    bep<void> callback_context;      // 0x10
    be<u32> opflags;                 // 0x14 valid mask 0x38ff; 0x80 = execute in the calling thread
    be<u32> user_tag;                // 0x18
    bep<void> user_ptr;              // 0x1c
    bep<void> license;               // 0x20 required by opens with flag 0x100 and by opflags 0x1000
    be<u32> _24;
};
GOWC_SIZE(opattr_t, 0x28);

struct op {                          // 0xe0 bytes + the path buffer
    bep<op> next;                    // 0x00
    be<u32> _04;
    opattr_t attr;                   // 0x08 copy of the caller's attributes
    be<u32> state;                   // 0x30 0x100 delete requested, 0x200 cancel requested
    bep<char> path;                  // 0x34 canonical path (buffer right after the op)
    be<u32> path_hash;               // 0x38 (PS3 path hash; unused here)
    be<u32> serial;                  // 0x3c submission number
    be<u32> type;                    // 0x40 kOpStat 8, kOpOpen 9, kOpRead 10, kOpClose 13
    be<s32> err;                     // 0x44
    be<u32> _48;                     // 0x48 PS3: the requested path (PC: canonicalised into path at submit)
    be<u32> _4c;                     // 0x4c PS3: its hash
    u8 _50[0x20];                    // 0x50 PS3: media identity of the file
    be<s64> pos;                     // 0x70 next file offset of a read
    be<s64> remaining;               // 0x78 bytes still to transfer
    u8* cursor;                      // 0x80 PC: where the next byte of a read goes (PS3: 32-bit, at 0x88)
    be<u32> _88;
    be<u16> mode;                    // 0x8c open flags; stat result (bit 0: directory)
    be<u16> _8e;
    be<u32> done;                    // 0x90 1 once complete: the game polls it
    bep<scheduler> sched;            // 0x94
    bep<filehandle> fh;              // 0x98
    be<u32> _9c;
    be<s64> requested;               // 0xa0
    be<s64> fulfilled;               // 0xa8 bytes transferred (op_sync_wait reports it)
    be<s64> offset;                  // 0xb0 file offset the op started at
    be<u32> _b8;                     // 0xb8 PS3: the caller's buffer / result variable (PC: result)
    be<u32> _bc;
    void* result;                    // 0xc0 PC: caller's buffer / result variable. Native pointers here
                                     //      because callers may pass stack addresses (not below 4 GB)
    be<u32> action;                  // 0xc8 completion action: 1 plain, 2-6 stat kinds, 7 open, 8 close
    be<s32> err_override;            // 0xcc reported instead of err when non-zero
    be<u32> pc_flags;                // 0xd0 PC bookkeeping (PS3: waiter list)
    be<u32> magic[2];                // 0xd4 'FIOS' 'obj '
    be<u32> _dc;
};
GOWC_OFFSET(op, attr, 0x08);
GOWC_OFFSET(op, err, 0x44);
GOWC_OFFSET(op, done, 0x90);
GOWC_OFFSET(op, fulfilled, 0xa8);
GOWC_OFFSET(op, action, 0xc8);
GOWC_OFFSET(op, magic, 0xd4);
GOWC_OFFSET(op, err_override, 0xcc);
GOWC_SIZE(op, 0xe0);

struct filehandle {                  // 0x58 bytes + the path buffer
    be<u32> magic[2];                // 0x00 'FIOS' 'fh  '
    bep<scheduler> sched;            // 0x08
    bep<filehandle> next;            // 0x0c free list
    be<s32> media_fd;                // 0x10 PC: lower media's handle (-1: none). PS3: media identity 0x10-0x2b
    be<u32> archive;                 // 0x14 PC: mounted archive id (0: not an archive member)
    be<u32> entry;                   // 0x18 PC: entry index in that archive
    be<u32> _1c;
    be<u64> _20;
    be<u32> opened;                  // 0x28 PC: 1 once an open completed (PS3: identity != the null one)
    be<u32> _2c;
    bep<char> path;                  // 0x30
    be<u32> path_hash;               // 0x34
    be<s64> _38;
    be<s64> pos;                     // 0x40 current position
    be<s64> size;                    // 0x48 file size: the game reads it after the open completes
    be<u32> flags;                   // 0x50 open flags | kO_NOPOOL
    be<u32> busy;                    // 0x54 reads in flight
};
GOWC_OFFSET(filehandle, pos, 0x40);
GOWC_OFFSET(filehandle, size, 0x48);
GOWC_SIZE(filehandle, 0x58);

// ---- media: a layer that executes requests (ps3media at the bottom, the dearchiver on top of it)
struct media;
struct MediaRequest;
struct MediaVt {
    void (*dtor)(media* self);                        // 0x00
    void (*destroy)(media* self);                     // 0x04 dtor + free: the game deletes media through it
    // PC slot (the PS3's slots 2.. were FIOS-internal and are not reproduced)
    void (*execute)(media* self, MediaRequest* r);    // open/close/read/stat
};
struct media {
    bep<const MediaVt> vt;           // 0x00
    be<u32> magic[2];                // 0x04 'FIOS' 'mdia'
    bep<scheduler> sched;            // 0x0c the scheduler driving this media (0: none)
    bep<media> lower;                // 0x10 the media this one reads from (dearchiver)
    bep<media> upper;                // 0x14
    u8 _18[8];
};
GOWC_SIZE(media, 0x20);

struct ps3media : media {            // the game allocates 0x3f0 bytes
    char root[0x100];                // 0x20 mount path every request path is appended to
    void* impl;                      // 0x120 native state
};
struct dearchiver : media {          // the game allocates 0xba8 bytes
    be<u32> n_decompressors;         // 0x20
    bep<decompressor> decompressors[8];   // 0x24
    be<u32> n_extensions;            // 0x44
    bep<const char> extensions[8];   // 0x48 archive file extensions (".psarc")
    be<u32> _68;                     // ctor argument 4 (0 in GOW1)
    u8 _6c;                          // ctor argument 5 (0 in GOW1)
    u8 _6d[3];
    void* impl;                      // 0x70 native state (mounted archives)
};
static_assert(sizeof(ps3media) <= 0x3f0 && sizeof(dearchiver) <= 0xba8);

struct scheduler_attr_t {
    bep<allocator> alloc;            // 0x00 0 = the FIOSInit allocator
    be<u32> _04;
};

// ---- API (the game calls these directly)
void FIOSInit(const fios_parameters_t* params);                       // 0x248938
void FIOSTerminate();                                                 // 0x248858
void* allocate(u32 size, u32 flags, u32 align_log2);                  // 0x23fc20 (flags | 0x100)
void deallocate(void* p, u32 flags, u32 align_log2);                  // 0x23fb18 (flags | 0x100)

scheduler* scheduler_create_for_media(media* m, const scheduler_attr_t* attr);   // 0x24d7d0
void scheduler_destroy(scheduler* s);                                 // 0x2537e0
void scheduler_set_default(scheduler* s);                             // 0x24caf0
op* scheduler_open_file(scheduler* s, const opattr_t* attr, const char* path, u32 flags,
                        bep<filehandle>* pfh);                         // 0x2524e0
op* scheduler_close_file(scheduler* s, const opattr_t* attr, filehandle* fh);   // 0x252014
op* scheduler_read_file(scheduler* s, const opattr_t* attr, filehandle* fh, void* buf, s64 size,
                        s64 offset);                                   // 0x254b68 (offset -1: current position)
op* scheduler_stat_op(scheduler* s, const opattr_t* attr, const char* path, void* result, u32 kind);  // 0x2513ac
s32 scheduler_seek_file_sync(scheduler* s, const opattr_t* attr, filehandle* fh, s64 offset, u8 whence,
                             be<s64>* result);                         // 0x24cb44
void scheduler_delete_op(scheduler* s, op* o);                         // 0x24fdc0
s32 op_wait_multiple(u32 count, bep<op>* ops, s64 deadline);           // 0x24b578 (deadline 0: forever)
s32 op_sync_wait(op* o, be<s64>* bytes);                               // 0x24b744 wait, report, delete

void static_init();                                                   // .ctors 0x248e4c 0x24ac70 0x24da64 0x2559c0 0x25903c
void static_term();                                                   // .dtors 0x248e5c 0x2559b0 (both no-ops)

void ps3media_construct(ps3media* m, const char* root);                // 0x255bc0
void dearchiver_construct(dearchiver* d, media* lower, decompressor* dec, u32 arg4, u8 arg5,
                          const char* extension);                      // 0x240ed0

}  // namespace gowc::fios

// Replaced internals: FIOS functions no code outside FIOS calls (checked against every direct call and
// every data word holding their descriptor); this design makes them unnecessary.
// BEGIN GENERATED LIST (fios_internals)
// @lib gow1 0023fae0 fios @lib gow2 002fa4b0 fios object base constructor (magic words)
// @lib gow1 0023fafc FIOS @lib gow2 002fa4cc FIOS object / allocation helper
// @lib gow1 0023fba8 FIOS @lib gow2 002fa578 FIOS object / allocation helper
// @lib gow1 0023fbe4 FIOS @lib gow2 002fa5b4 FIOS object / allocation helper
// @lib gow1 0023fcb4 deallocate @lib gow2 002fa684 deallocate through the FIOSInit allocator (flags without 0x100)
// @lib gow1 0023fd40 allocate @lib gow2 002fa710 allocate through the FIOSInit allocator (flags without 0x100)
// @lib gow1 0023fdd0 dearchiver @lib gow2 002fa7a0 dearchiver vtable slot 3: profiling label of a request (PSARC_DECOMPRESS*_64K)
// @lib gow1 0023fe94 dearchiver @lib gow2 002fa864 dearchiver vtable slot 2
// @lib gow1 0023fed8 dearchiver @lib gow2 002fa8a8 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 0023ffa0 dearchiver @lib gow2 002fa970 dearchiver: aligned buffer allocation (checks the allocator honoured the alignment)
// @lib gow1 00240100 dearchiver @lib gow2 002faad0 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00240168 dearchiver @lib gow2 002fab38 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00240280 dearchiver @lib gow2 002fac50 dearchiver vtable slot 8: execute a media request
// @lib gow1 00240370 dearchiver @lib gow2 002fad40 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00240510 dearchiver @lib gow2 002faee0 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 0024061c dearchiver @lib gow2 002fafec dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002407ec dearchiver @lib gow2 002fb1bc dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00240a64 dearchiver @lib gow2 002fb434 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00240bb0 dearchiver @lib gow2 002fb580 dearchiver constructor variant (named locks: rwlock, readgroup, buffer lock/cond, lookup cache)
// @lib gow1 00240d40 dearchiver @lib gow2 002fb710 dearchiver constructor variant (named locks)
// @lib gow1 00241054 dearchiver @lib gow2 002fba24 dearchiver constructor variant (named locks)
// @lib gow1 002411d8 dearchiver @lib gow2 002fbba8 dearchiver constructor variant (named locks)
// @lib gow1 00241378 dearchiver @lib gow2 002fbd48 dearchiver constructor variant (named locks)
// @lib gow1 00241518 dearchiver @lib gow2 002fbee8 dearchiver vtable slot 9
// @lib gow1 002415e4 dearchiver @lib gow2 002fbfb4 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002418dc dearchiver @lib gow2 002fc2ac dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002419b0 dearchiver @lib gow2 002fc380 dearchiver vtable slot 7
// @lib gow1 00241a88 dearchiver @lib gow2 002fc458 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00241b58 dearchiver @lib gow2 002fc528 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00241be0 dearchiver @lib gow2 002fc5b0 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00241d20 dearchiver @lib gow2 002fc6f0 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00241d9c dearchiver @lib gow2 002fc76c dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00241e98 dearchiver @lib gow2 002fc868 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002420fc dearchiver @lib gow2 002fcacc dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002421ac dearchiver @lib gow2 002fcb7c dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002422a0 dearchiver @lib gow2 002fcc70 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002423b4 dearchiver @lib gow2 002fcd84 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002425cc dearchiver @lib gow2 002fcf9c dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002427e4 dearchiver @lib gow2 002fd1b4 dearchiver: read a "special" (PSARC-MSELF) member
// @lib gow1 00242e9c dearchiver @lib gow2 002fd86c dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 0024310c dearchiver @lib gow2 002fdadc dearchiver: archive read for a member (fails if its archive is closed)
// @lib gow1 00243448 dearchiver @lib gow2 002fde18 dearchiver: allocate and read an archive TOC
// @lib gow1 002436a8 dearchiver @lib gow2 002fe078 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00243824 dearchiver @lib gow2 002fe1f4 dearchiver: read file data from an archive (block lookup, read buffer, decompression)
// @lib gow1 00244760 dearchiver @lib gow2 002ff130 dearchiver::loadArchiveManifest
// @lib gow1 00244bd4 dearchiver @lib gow2 002ff5a4 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002450b8 dearchiver @lib gow2 002ffa88 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002455c4 dearchiver @lib gow2 002fff94 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00245dac dearchiver @lib gow2 0030077c dearchiver: close a member file
// @lib gow1 00245f88 dearchiver @lib gow2 00300958 dearchiver: close an archive (remove from the open-archive list)
// @lib gow1 00246280 dearchiver @lib gow2 00300c50 dearchiver: archive extension test (".sdat" special case)
// @lib gow1 00246564 dearchiver @lib gow2 00300f34 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00246828 dearchiver @lib gow2 003011f8 dearchiver::executeReadDirectory
// @lib gow1 00246a00 dearchiver @lib gow2 003013d0 dearchiver: archive readdir through the manifest
// @lib gow1 00246d08 dearchiver @lib gow2 003016d8 dearchiver: archive readdir through the manifest (path table rebuild)
// @lib gow1 00247340 dearchiver @lib gow2 00301d10 dearchiver: open an archive (header, tracker, decompressor check, TOC)
// @lib gow1 00247de4 dearchiver @lib gow2 003027b4 dearchiver vtable slot 5
// @lib gow1 002483e0 FIOS @lib gow2 00302db0 FIOS initialised? (reads 0x7fda04)
// @lib gow1 002483ec dearchiver @lib gow2 00302dbc dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 002483f8 dearchiver @lib gow2 00302dc8 dearchiver internal (PSARC mount, TOC, lookup, block reads, decompression jobs)
// @lib gow1 00248400 path @lib gow2 00302dd0 path hash
// @lib gow1 00248564 FIOS @lib gow2 00302f34 FIOS core utility (init state, paths, strings)
// @lib gow1 00248618 FIOS @lib gow2 00302fe8 FIOS core utility (init state, paths, strings)
// @lib gow1 00248650 FIOS @lib gow2 00303020 FIOS core utility (init state, paths, strings)
// @lib gow1 00248724 FIOS @lib gow2 003030f4 FIOS core utility (init state, paths, strings)
// @lib gow1 002487e0 bounded @lib gow2 003031b0 bounded string copy (strlcpy)
// @lib gow1 00248b60 FIOS @lib gow2 00303530 FIOS core utility (init state, paths, strings)
// @lib gow1 00248c3c FIOS @lib gow2 0030360c FIOS core utility (init state, paths, strings)
// @lib gow1 00248d0c FIOS @lib gow2 003036dc FIOS core utility (init state, paths, strings)
// @lib gow1 00248e0c static @lib gow2 003037dc static initialisation/destruction body of the dearchiver unit
// @lib gow1 00248e6c media @lib gow2 0030383c media / media-layer base internal
// @lib gow1 00248edc media @lib gow2 003038ac media list lock (s_mediaListLock) setup
// @lib gow1 00248fd4 media @lib gow2 003039a4 media base constructor (m_objectLock)
// @lib gow1 002491bc media @lib gow2 00303b8c media base constructor variant (m_objectLock)
// @lib gow1 002493a4 media @lib gow2 00303d74 media / media-layer base internal
// @lib gow1 002493fc media @lib gow2 00303dcc media layer constructor (links lower/upper media)
// @lib gow1 00249454 path @lib gow2 00303e24 path canonicalisation (replaced by canonical_path in core.cpp)
// @lib gow1 00249654 media @lib gow2 00304024 media / media-layer base internal
// @lib gow1 0024979c media @lib gow2 0030416c media / media-layer base internal
// @lib gow1 00249824 media @lib gow2 003041f4 media / media-layer base internal
// @lib gow1 0024988c media @lib gow2 0030425c media / media-layer base internal
// @lib gow1 00249914 media @lib gow2 003042e4 media / media-layer base internal
// @lib gow1 002499b0 media @lib gow2 00304380 media: the scheduler that drives it
// @lib gow1 00249a58 media @lib gow2 00304428 media / media-layer base internal
// @lib gow1 00249ba0 media @lib gow2 00304570 media / media-layer base internal
// @lib gow1 00249c84 media @lib gow2 00304654 media / media-layer base internal
// @lib gow1 00249d88 media @lib gow2 00304758 media base deleting destructor (vtable 0x4d83f8 slot 1)
// @lib gow1 00249f20 media @lib gow2 003048f0 media base destructor (vtable 0x4d83f8 slot 0)
// @lib gow1 0024a098 media @lib gow2 00304a68 media / media-layer base internal
// @lib gow1 0024a210 media @lib gow2 00304be0 media layer deleting destructor (vtable 0x4d83d0 slot 1)
// @lib gow1 0024a274 media @lib gow2 00304c44 media layer destructor (vtable 0x4d83d0 slot 0)
// @lib gow1 0024a29c media @lib gow2 00304c6c media / media-layer base internal
// @lib gow1 0024a2c4 media @lib gow2 00304c94 media virtual shared by the media vtables (default request handler)
// @lib gow1 0024a39c media @lib gow2 00304d6c media / media-layer base internal
// @lib gow1 0024a404 media @lib gow2 00304dd4 media / media-layer base internal
// @lib gow1 0024a470 media @lib gow2 00304e40 media / media-layer base internal
// @lib gow1 0024a4dc media @lib gow2 00304eac media I/O thread body
// @lib gow1 0024a5a0 media @lib gow2 00304f70 media thread start
// @lib gow1 0024a71c media @lib gow2 003050ec media thread stop
// @lib gow1 0024a848 media @lib gow2 00305218 media / media-layer base internal
// @lib gow1 0024a8fc media @lib gow2 003052cc media / media-layer base internal
// @lib gow1 0024a970 media @lib gow2 00305340 media / media-layer base internal
// @lib gow1 0024ac44 static @lib gow2 00305614 static initialisation/destruction body of the media unit
// @lib gow1 0024ac80 op @lib gow2 00305650 op / opWait / path pool internal
// @lib gow1 0024acb4 opWait @lib gow2 00305684 opWait: register a waiter on an op
// @lib gow1 0024adf4 op @lib gow2 003057c4 op / opWait / path pool internal
// @lib gow1 0024af74 opWait @lib gow2 00305944 opWait constructor (named "opWait")
// @lib gow1 0024b230 op @lib gow2 00305c00 op / opWait / path pool internal
// @lib gow1 0024b2a4 op @lib gow2 00305c74 op reset
// @lib gow1 0024b340 op @lib gow2 00305d10 op constructor
// @lib gow1 0024b3b4 op @lib gow2 00305d84 op completion: set done, wake waiters, call the callback
// @lib gow1 0024b814 op @lib gow2 003061e4 op / opWait / path pool internal
// @lib gow1 0024b934 op @lib gow2 00306304 op / opWait / path pool internal
// @lib gow1 0024b988 op @lib gow2 00306358 op / opWait / path pool internal
// @lib gow1 0024b9e4 op @lib gow2 003063b4 op / opWait / path pool internal
// @lib gow1 0024ba2c op @lib gow2 003063fc op / opWait / path pool internal
// @lib gow1 0024bab8 op @lib gow2 00306488 op / opWait / path pool internal
// @lib gow1 0024bdc0 op @lib gow2 00306790 op path hash
// @lib gow1 0024be18 op @lib gow2 003067e8 op / opWait / path pool internal
// @lib gow1 0024be5c op @lib gow2 0030682c op / opWait / path pool internal
// @lib gow1 0024bf3c op @lib gow2 0030690c op / opWait / path pool internal
// @lib gow1 0024bf6c path @lib gow2 0030693c path pool constructor (path lock / cond)
// @lib gow1 0024c048 op @lib gow2 00306a18 op / opWait / path pool internal
// @lib gow1 0024c1cc path @lib gow2 00306b9c path pool: release a path
// @lib gow1 0024c3b0 op @lib gow2 00306d80 op / opWait / path pool internal
// @lib gow1 0024c434 path @lib gow2 00306e04 path pool: allocate a path (retries when full)
// @lib gow1 0024c6dc op @lib gow2 003070ac op: set its path
// @lib gow1 0024c7c0 scheduler @lib gow2 00307190 scheduler: its allocator
// @lib gow1 0024c7e4 scheduler @lib gow2 003071b4 scheduler: idle check
// @lib gow1 0024c808 op @lib gow2 003071d8 op / opWait / path pool internal
// @lib gow1 0024c868 op @lib gow2 00307238 op / opWait / path pool internal
// @lib gow1 0024c87c op @lib gow2 0030724c op / opWait / path pool internal (GOW2 also keeps a max-latency stat)
// @lib gow1 0024c990 op/scheduler helper (two false-positive "callers" in .rodata at 0x4ac4b8, 0x4bda38)
// @lib gow1 0024c9c0 op @lib gow2 00307390 op / opWait / path pool internal
// @lib gow1 0024ca48 op @lib gow2 00307418 op / opWait / path pool internal
// @lib gow1 0024ca78 op @lib gow2 00307448 op / opWait / path pool internal
// @lib gow1 0024cbf4 scheduler @lib gow2 003075c4 scheduler: allocate and set up an op (opattr_t.opflags check)
// @lib gow1 0024cf34 scheduler @lib gow2 00307904 scheduler constructor (named locks, I/O thread)
// @lib gow1 0024d9f0 op @lib gow2 003083c0 op / opWait / path pool internal
// @lib gow1 0024da38 static @lib gow2 00308408 static initialisation/destruction body of the op unit
// @lib gow1 0024da74 scheduler @lib gow2 00308444 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 0024dcc0 scheduler @lib gow2 00308690 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 0024e168 scheduler @lib gow2 00308b38 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 0024e394 scheduler @lib gow2 00308d64 scheduler constructor variant (named locks)
// @lib gow1 0024ec30 scheduler @lib gow2 00309600 scheduler: free an op
// @lib gow1 0024ed8c scheduler @lib gow2 0030975c scheduler deleting destructor (vtable 0x4d8420 slot 1; statistics print)
// @lib gow1 0024f408 scheduler @lib gow2 00309dd8 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 0024f6d8 @lib gow2 0030a0a8 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 0024fa00 scheduler @lib gow2 0030a3d0 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 0024fd54 scheduler @lib gow2 0030a724 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 0024ff38 scheduler @lib gow2 0030a908 scheduler: complete an op immediately in the calling thread
// @lib gow1 0024ffc0 scheduler @lib gow2 0030a990 scheduler: submit an op (path check, inline or queued)
// @lib gow1 002502ec scheduler @lib gow2 0030acbc scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 002504bc scheduler @lib gow2 0030ae8c scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00250620 scheduler @lib gow2 0030aff0 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 0025080c scheduler @lib gow2 0030b1dc scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00250970 scheduler @lib gow2 0030b340 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00250aa4 scheduler @lib gow2 0030b474 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00250b9c scheduler @lib gow2 0030b56c scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00250d98 scheduler @lib gow2 0030b768 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00250ea8 scheduler @lib gow2 0030b878 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00250fb8 scheduler @lib gow2 0030b988 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 002511a8 scheduler @lib gow2 0030bb78 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 002515b8 scheduler @lib gow2 0030bf88 scheduler: release a filehandle
// @lib gow1 00251760 scheduler @lib gow2 0030c130 scheduler: finish an op (completion actions for open/close/stat)
// @lib gow1 00251cb0 scheduler @lib gow2 0030c680 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00251dec scheduler @lib gow2 0030c7bc scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00252204 scheduler @lib gow2 0030cbd4 scheduler: allocate a filehandle
// @lib gow1 00252740 scheduler @lib gow2 0030d110 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00252c9c scheduler @lib gow2 0030d66c scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00252cac scheduler @lib gow2 0030d67c scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00252f80 scheduler @lib gow2 0030d950 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 002530e4 scheduler @lib gow2 0030dab4 scheduler destructor (vtable 0x4d8420 slot 0; statistics print)
// @lib gow1 00253748 scheduler @lib gow2 0030e118 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 002539cc scheduler @lib gow2 0030e39c scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00253ab0 scheduler @lib gow2 0030e480 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00253bfc scheduler @lib gow2 0030e5cc scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00253cd0 scheduler @lib gow2 0030e6a0 scheduler I/O thread (EDF queue, prefetch queue, shutdown checks)
// @lib gow1 00254b60 scheduler @lib gow2 0030f530 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00254e70 scheduler @lib gow2 0030f840 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00254fa4 scheduler @lib gow2 0030f974 scheduler statistics print at shutdown
// @lib gow1 00255608 scheduler @lib gow2 0030ffd8 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00255620 scheduler @lib gow2 0030fff0 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00255644 ps3media @lib gow2 00310014 ps3media vtable slot 3: profiling label of a media request (MEDIA_*)
// @lib gow1 00255724 cellFs @lib gow2 003100f4 cellFs error -> FIOS error (replaced by map_cellfs_error in core.cpp)
// @lib gow1 002558a4 scheduler @lib gow2 00310274 scheduler internal (queues, actions, filehandle pool, I/O thread)
// @lib gow1 00255918 static @lib gow2 003102e8 static initialisation/destruction body of the ps3media unit (ps3HDDLock)
// @lib gow1 002559d0 ps3media @lib gow2 003103a0 ps3media vtable slot 4
// @lib gow1 00255a18 ps3media @lib gow2 003103e8 ps3media internal (cellFs requests, fd table, media readiness)
// @lib gow1 00255a7c ps3media @lib gow2 0031044c ps3media internal (cellFs requests, fd table, media readiness)
// @lib gow1 00255e3c ps3media @lib gow2 0031080c ps3media constructor variant (dir/fd locks, /dev_hdd0 /dev_hdd1 check)
// @lib gow1 002560b8 ps3media @lib gow2 00310a88 ps3media internal (cellFs requests, fd table, media readiness)
// @lib gow1 0025619c ps3media @lib gow2 00310b6c ps3media internal (cellFs requests, fd table, media readiness)
// @lib gow1 00256218 ps3media @lib gow2 00310be8 ps3media internal (cellFs requests, fd table, media readiness)
// @lib gow1 0025677c ps3media @lib gow2 0031114c ps3media internal (cellFs requests, fd table, media readiness)
// @lib gow1 002567ec ps3media @lib gow2 003111bc ps3media: wait for the media, reopen files after a disc swap (size check)
// @lib gow1 00256da8 ps3media @lib gow2 00311778 ps3media vtable slot 5: execute a request with cellFs (short read/write reports)
// @lib gow1 00258db8 ps3media @lib gow2 00313788 ps3media internal (cellFs requests, fd table, media readiness)
// @lib gow1 00258dfc ps3media @lib gow2 003137cc ps3media internal (cellFs requests, fd table, media readiness)
// @lib gow1 00258e10 ps3media @lib gow2 003137e0 ps3media internal (cellFs requests, fd table, media readiness)
// @lib gow1 00258e30 ps3media @lib gow2 00313800 ps3media internal (cellFs requests, fd table, media readiness)
// @lib gow1 00258f30 static @lib gow2 00313900 static initialisation/destruction body of the platform unit
// @lib gow1 0025904c platform @lib gow2 00313a1c platform: the debug print hook (params platform table)
// @lib gow1 002590c4 FIOS @lib gow2 00313a94 FIOS debug print (replaced by debug_print in core.cpp)
// @lib gow1 0025910c rwlock @lib gow2 00313adc rwlock write-unlock
// @lib gow1 002591b8 rwlock @lib gow2 00313b88 rwlock write-lock
// @lib gow1 00259268 rwlock @lib gow2 00313c38 rwlock read-unlock
// @lib gow1 00259314 rwlock @lib gow2 00313ce4 rwlock read-lock
// @lib gow1 002593c4 thread @lib gow2 00313d94 thread join
// @lib gow1 00259458 rwlock @lib gow2 00313e28 rwlock destroy
// @lib gow1 002594fc thread @lib gow2 00313ecc thread destructor (warns if still running)
// @lib gow1 00259560 thread @lib gow2 00313f30 thread deleting destructor
// @lib gow1 002595c4 rwlock @lib gow2 00313f94 rwlock create
// @lib gow1 002596b8 cond @lib gow2 00314088 cond destroy
// @lib gow1 0025976c cond @lib gow2 0031413c cond create
// @lib gow1 00259890 mutex @lib gow2 00314260 mutex destroy
// @lib gow1 00259940 mutex @lib gow2 00314310 mutex create
// @lib gow1 00259a48 mutex @lib gow2 00314418 mutex create (recursive)
// @lib gow1 00259b50 thread @lib gow2 00314520 thread get priority
// @lib gow1 00259c24 thread @lib gow2 003145f4 thread set priority
// @lib gow1 00259cf8 current @lib gow2 003146c8 current thread id
// @lib gow1 00259d6c platform @lib gow2 0031473c platform wrapper (lwmutex / lwcond / rwlock / thread)
// @lib gow1 00259d94 platform @lib gow2 00314764 platform wrapper (lwmutex / lwcond / rwlock / thread)
// @lib gow1 00259de4 thread @lib gow2 003147b4 thread create
// @lib gow1 00259edc platform @lib gow2 003148ac platform wrapper (lwmutex / lwcond / rwlock / thread)
// @lib gow1 00259fb4 platform @lib gow2 00314984 platform wrapper (lwmutex / lwcond / rwlock / thread)
// @lib gow1 0025a08c platform @lib gow2 00314a5c platform wrapper (lwmutex / lwcond / rwlock / thread)
// @lib gow1 0025a1b0 cond @lib gow2 00314b80 cond destroy (variant)
// @lib gow1 0025a264 cond @lib gow2 00314c34 cond broadcast
// @lib gow1 0025a314 cond @lib gow2 00314ce4 cond signal
// @lib gow1 0025a3c4 mutex @lib gow2 00314d94 mutex unlock
// @lib gow1 0025a47c mutex @lib gow2 00314e4c mutex lock
// @lib gow1 0025a538 mutex @lib gow2 00314f08 mutex destroy (variant)
// @lib gow1 0025a5e8 cond @lib gow2 00314fb8 cond create (variant)
// @lib gow1 0025a70c cond @lib gow2 003150dc cond wait
// @lib gow1 0025a868 rwlock @lib gow2 00315238 rwlock create (variant)
// @lib gow1 0025a95c platform @lib gow2 0031532c platform wrapper (lwmutex / lwcond / rwlock / thread)
// @lib gow1 0025ab28 rwlock @lib gow2 003154f8 rwlock destroy (variant)
// @lib gow1 0025abcc platform @lib gow2 0031559c platform wrapper (lwmutex / lwcond / rwlock / thread)
// @lib gow1 0025ad58 platform @lib gow2 00315728 platform wrapper (lwmutex / lwcond / rwlock / thread)
// @lib gow1 0025ae14 load @lib gow2 003157e4 load the FIOS system modules (cellSysmoduleInitialize/LoadModule)
// @lib gow1 0025af14 FIOS @lib gow2 003158e4 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025af64 FIOS @lib gow2 00315934 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025afbc FIOS @lib gow2 0031598c FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025bb08 FIOS @lib gow2 003164d8 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025bb94 FIOS @lib gow2 00316564 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025bb98 FIOS @lib gow2 00316568 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025bb9c FIOS @lib gow2 0031656c FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025bd0c FIOS @lib gow2 003166dc FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025bdec FIOS @lib gow2 003167bc FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025becc FIOS @lib gow2 0031689c FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025bf24 FIOS @lib gow2 003168f4 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025bf7c FIOS @lib gow2 0031694c FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025bfac FIOS @lib gow2 0031697c FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025bfdc FIOS @lib gow2 003169ac FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c090 FIOS @lib gow2 00316a60 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c0c0 FIOS @lib gow2 00316a90 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c0f0 FIOS @lib gow2 00316ac0 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c160 FIOS @lib gow2 00316b30 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c3f0 FIOS @lib gow2 00316dc0 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c584 FIOS @lib gow2 00316f54 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c718 FIOS @lib gow2 003170e8 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c74c FIOS @lib gow2 0031711c FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c778 FIOS @lib gow2 00317148 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c7d8 small FIOS class deleting destructor (vtable 0x4d8458 slot 1)
// @lib gow1 0025c808 small FIOS class destructor (vtable 0x4d8458 slot 0)
// @lib gow1 0025c814 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c820 FIOS @lib gow2 003171f0 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c914 FIOS @lib gow2 003172e4 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025c96c FIOS @lib gow2 0031733c FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025ca60 FIOS @lib gow2 00317430 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025cb5c FIOS @lib gow2 0031752c FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025cbac FIOS @lib gow2 0031757c FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025cbb0 FIOS @lib gow2 00317580 FIOS utility (time, strings, lists, statistics)
// @lib gow1 0025cbc0 scheduler @lib gow2 00317590 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025cc18 cache @lib gow2 003175e8 cache: persistence accounting (kOPF_CACHEPERSIST overflow)
// @lib gow1 0025cdc8 scheduler @lib gow2 00317798 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025cee4 scheduler @lib gow2 003178b4 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025d0b0 scheduler @lib gow2 00317a80 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025d174 scheduler @lib gow2 00317b44 scheduler cache: resolve the HDD cache directory, free-space check
// @lib gow1 0025d340 scheduler @lib gow2 00317d10 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025d3d8 scheduler @lib gow2 00317da8 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025d4d8 scheduler @lib gow2 00317ea8 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025d58c cache @lib gow2 00317f5c cache constructor (index, rwlock, fill funnel)
// @lib gow1 0025d734 ramcache @lib gow2 00318104 ramcache constructor
// @lib gow1 0025d7f0 ramcache @lib gow2 003181c0 ramcache constructor variant
// @lib gow1 0025d8ac cache @lib gow2 0031827c cache constructor variant
// @lib gow1 0025da54 scheduler @lib gow2 00318424 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025db20 scheduler @lib gow2 003184f0 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025dbd4 scheduler @lib gow2 003185a4 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025ddc8 scheduler @lib gow2 00318798 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025e048 scheduler @lib gow2 00318a18 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025e208 scheduler @lib gow2 00318bd8 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025e280 cache @lib gow2 00318c50 cache: open a cache file
// @lib gow1 0025e3c0 cache @lib gow2 00318d90 cache: createDirectories
// @lib gow1 0025e5c0 scheduler @lib gow2 00318f90 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025e73c scheduler @lib gow2 0031910c scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 0025e814 cache @lib gow2 003191e4 cache statistics print
// @lib gow1 0025e94c RAM @lib gow2 0031931c RAM cache vtable slot (0x4d84c4)
// @lib gow1 0025ea38 RAM @lib gow2 00319408 RAM cache vtable slot (0x4d84c0)
// @lib gow1 0025eaec RAM @lib gow2 003194bc RAM cache method
// @lib gow1 0025eba0 cache @lib gow2 00319570 cache: load the index descriptors
// @lib gow1 0025f1b8 cache @lib gow2 00319b88 cache: write a block file
// @lib gow1 0025f458 cache @lib gow2 00319e28 cache: delete a block / update a descriptor
// @lib gow1 0025f8a4 @lib gow2 0031a274 cache: mass flush of the index
// @lib gow1 0025fbc0 cache @lib gow2 0031a590 cache: open or create the disk cache files
// @lib gow1 00260448 scheduler @lib gow2 0031ae18 scheduler cache constructor (cache.idx/cache.dat, I/O buffers)
// @lib gow1 00260720 scheduler @lib gow2 0031b0f0 scheduler cache constructor variant
// @lib gow1 002609f8 scheduler @lib gow2 0031b3c8 scheduler cache deleting destructor (vtable 0x4d8468 slot 1)
// @lib gow1 00260ba8 scheduler @lib gow2 0031b578 scheduler cache destructor (vtable 0x4d8468 slot 0)
// @lib gow1 00260d68 scheduler @lib gow2 0031b738 scheduler cache method
// @lib gow1 00260f28 scheduler @lib gow2 0031b8f8 scheduler cache: read through the cache (validity checks)
// @lib gow1 00261400 scheduler @lib gow2 0031bdd0 scheduler cache: fill a block
// @lib gow1 002623b8 scheduler @lib gow2 0031cd88 scheduler cache: block validity at read
// @lib gow1 002626f0 scheduler @lib gow2 0031d0c0 scheduler cache internal (RAM cache, HDD cache)
// @lib gow1 00262d1c scheduler @lib gow2 0031d6ec scheduler cache: auto-flush at open when the file changed
// @lib gow1 002640ac filehandle @lib gow2 0031ea7c filehandle method
// @lib gow1 0026410c filehandle @lib gow2 0031eadc filehandle constructor
// @lib gow1 002641ec filehandle @lib gow2 0031ebbc filehandle method
// @lib gow1 002642cc filehandle @lib gow2 0031ec9c filehandle method
// @lib gow1 00264360 filehandle @lib gow2 0031ed30 filehandle::seek (folded into scheduler_seek_file_sync)
// @lib gow1 002644a8 filehandle @lib gow2 0031ee78 filehandle destructor
// @lib gow1 003fa788 isFiosObject @lib gow2 00464a58 isFiosObject (magic check)
// @lib gow1 003fa7b0 media @lib gow2 00464a80 media layer default virtual (dearchiver vtable slot 4)
// @lib gow1 003fa80c media @lib gow2 00464adc media layer default virtual (dearchiver vtable slot 6)
// @lib gow1 003fa874 media @lib gow2 00464b44 media default virtual (ps3media vtable slot 2)
// @lib gow1 003fa8c4 media @lib gow2 00464b94 media default virtual
// @lib gow1 003fa924 isValidMedia @lib gow2 00464bf4 isValidMedia
// @lib gow1 003fa94c isValidOp @lib gow2 00464c1c isValidOp
// @lib gow1 003fa974 isValidFilehandle @lib gow2 00464c44 isValidFilehandle
// @lib gow1 003fa99c isValidScheduler @lib gow2 00464c6c isValidScheduler
// @lib gow1 003fa9c4 isValidRwlock @lib gow2 00464c94 isValidRwlock
// @lib gow1 003fa9ec isValidCond @lib gow2 00464cbc isValidCond
// @lib gow1 003faa14 isValidMutex @lib gow2 00464ce4 isValidMutex
// @lib gow1 003faa3c isValidThread @lib gow2 00464d0c isValidThread
// @lib gow1 003faa64 cache @lib gow2 00464d34 cache default virtual (shared by the cache vtables)
// @lib gow1 003faab0 cache @lib gow2 00464d80 cache default virtual (empty)
// @lib gow1 003faab4 cache @lib gow2 00464d84 cache default virtual (empty)
// @lib gow1 003faab8 cache @lib gow2 00464d88 cache default virtual (empty)
// END GENERATED LIST
