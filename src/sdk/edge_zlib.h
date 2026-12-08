// SuperMedo God of War Collection PC - SDK replacement: Sony EDGE zlib's inflate queue (PPU side,
// edgezlib_inflate_queue.cpp, 0x264508-0x264d40 in GOW1). The queue is a SPURS lock-free queue of 0x20-byte
// requests; the inflate task (SPU ELF 0x4a2980) pops them and inflates. Only the game's 'zlib'
// decompressor (vtable 0x4d68f8) uses it; FIOS in the port inflates on the CPU itself (sdk/fios).
#pragma once
#include "gowc/types.h"
#include "sdk/spurs.h"

namespace gowc::edge {

u32 zlib_inflate_task_context_save_size();     // 0x264508 / 0x264510 (two copies): 0xc00
u32 zlib_inflate_queue_size(u32 max_entries);  // 0x264554: 128 + 32 per entry
// 0x264b48: spurs_or_taskset as passed to _cellSpursLFQueueInitialize (bit 0 set: a CellSpurs)
ps3::CellSpursLFQueue* zlib_create_inflate_queue(ps3::CellSpurs* spurs, u32 max_entries, void* buffer,
                                                u32 buffer_size);
void zlib_destroy_inflate_queue(ps3::CellSpursLFQueue* queue);   // 0x264518
// 0x264cac: the inflate task on the taskset, its context saved at context_save; returns the task id
u32 zlib_create_inflate_task(ps3::CellSpursTaskset* taskset, void* context_save, ps3::CellSpursLFQueue* queue);

// 0x2645a0 / 0x264840: a request queued unless the queue is full (false); 0x264888 / 0x264b04: waits for room.
// The partial forms inflate skip_before + out_size + skip_after bytes and keep only the middle out_size.
// `counter` (4-aligned, may be 0) is the work-to-do counter, ORed with `flags` (bits 0-1).
bool zlib_try_add_inflate_queue_element(ps3::CellSpursLFQueue* q, const void* in, u32 in_size, void* out,
                                        u16 skip_before, u32 out_size, u16 skip_after, be<u32>* counter,
                                        ps3::CellSpursEventFlag* ef, u16 bits, u32 flags);
bool zlib_try_add_inflate_queue_element(ps3::CellSpursLFQueue* q, const void* in, u32 in_size, void* out, u32 out_size,
                                        be<u32>* counter, ps3::CellSpursEventFlag* ef, u16 bits, u32 flags);
void zlib_add_inflate_queue_element(ps3::CellSpursLFQueue* q, const void* in, u32 in_size, void* out, u16 skip_before,
                                    u32 out_size, u16 skip_after, be<u32>* counter, ps3::CellSpursEventFlag* ef,
                                    u16 bits, u32 flags);
void zlib_add_inflate_queue_element(ps3::CellSpursLFQueue* q, const void* in, u32 in_size, void* out, u32 out_size,
                                    be<u32>* counter, ps3::CellSpursEventFlag* ef, u16 bits, u32 flags);

}  // namespace gowc::edge
