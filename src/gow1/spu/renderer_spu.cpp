// SuperMedo God of War Collection PC - the renderer's SPU program ("Renderer_SPU", SPU ELF 0x495500;
// "@spu renderer" addresses are its local-store addresses, entry 0x3070). Decompiled from the SPU code with
// tools/spudis.py and tools/spulift.py.
//
// The renderer runs two tasks of it (one per renderer SPURS instance), each reading 0xe0-byte jobs from its
// own queue (the task argument's first doubleword). The job the PPU sends per draw (type 0, pushed by
// 0x226ed4) applies one compiled shader pass: the PPU left a hole of the pass's command_size bytes in its
// command buffer whose first word jumps to itself, so the RSX waits there. The SPU builds the pass's RSX
// commands (vertex program and constants, the fragment program with its constants patched into a copy of
// the microcode, textures and samplers), writes the patched microcode to the frame's fragment-program ring,
// then fills the hole, its first word last: a jump to the commands that follow it.
//
// Local store is a host buffer; DMA is memcpy (PS3 addresses are host addresses). The checks the SPU code
// makes on every transfer (16-byte alignment, at most 16 KB: it halts otherwise) are kept as fatal errors.
//
// GOW2's Renderer_SPU (ELF 0x4d7d00, 0xd510 bytes) has this file's code as it is (the job loop, the pass job,
// the records; checked word by word with work/b69_spuregion.py, LS addresses past 0xa100 are 0x110 later, .bss
// 0x100 later); its few differences are in renderer_particles.cpp.
#include <algorithm>
#include <atomic>
#include <cstring>
#include <new>

#include "gowc/arena.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/rsx_program.h"
#include "sdk/gcm_inline.h"
#include "gowc/game.h"
#include "sdk/spurs.h"
#include "gow1/spu/renderer_particles.h"

namespace gowc::spu {

using namespace gowc::ps3;

namespace {

// ---------------------------------------------------------------- local store, DMA

// the program's .bss buffer at 0xfa00: the job's four input blocks, then the scratch the pass job lays out.
// type 3 (renderer_particles.cpp) also keeps its state at LS 0x2fa00, so the host buffer covers .bss from 0xfa00.
constexpr u32 kLsBss = 0xfa00;
constexpr u32 kBufferSize = 0x20300 + 0x8000;   // (+ room for 8-byte record pointers)
static_assert(kBufferSize >= kParticleBufferBytes);   // type 3's state at LS 0x2fa00

// big-endian reads at any alignment (the pass data is packed: the SPU code reads its configurations byte
// by byte)
u32 rd32(const u8* p) { return u32(p[0]) << 24 | u32(p[1]) << 16 | u32(p[2]) << 8 | p[3]; }
u16 rd16(const u8* p) { return u16(p[0] << 8 | p[1]); }
void wr32(u8* p, u32 v) {
    p[0] = u8(v >> 24);
    p[1] = u8(v >> 16);
    p[2] = u8(v >> 8);
    p[3] = u8(v);
}

u32 align16(u32 n) { return (n + 15) & ~15u; }

// the SPU's halt checks on a transfer: both addresses 16-aligned, at most 16 KB
void dma_check(const void* ls, u32 ea, u32 size) {
    if ((reinterpret_cast<uintptr_t>(ls) & 15) || (ea & 15) || size > 0x4000)
        fatal("Renderer_SPU: bad DMA (ls %p, ea %08x, size %x)", ls, ea, size);
}
void dma_get(void* ls, u32 ea, u32 size) {
    dma_check(ls, ea, size);
    std::memcpy(ls, ptr<u8>(ea), size);
}
void dma_put(u32 ea, const void* ls, u32 size) {
    dma_check(ls, ea, size);
    std::memcpy(ptr<u8>(ea), ls, size);
}

// a big-endian word to main memory that another processor polls (the RSX, the PPU)
void store_release(u32 ea, u32 value) {
    const be<u32> v = value;
    u32 raw;
    std::memcpy(&raw, &v, 4);
    std::atomic_ref<u32>(*ptr<u32>(ea)).store(raw, std::memory_order_release);
}

// ---------------------------------------------------------------- the job

struct Job {
    be<u32> type;                // 0x00 0 pass, 1 write a word, 2 quit, 3 GS/VU (0x3828)
    be<u32> pass;                // 0x04 the pass's data block (PassHeader)
    be<u32> params;              // 0x08 the shader's parameter records
    be<u32> pass_consts;         // 0x0c the records set once for the pass
    be<u32> item_consts;         // 0x10 the records set for this draw
    be<u32> fp_ucode;            // 0x14 where the patched fragment microcode goes (ring, local memory)
    be<u32> fp_offset;           // 0x18 its RSX offset
    be<u32> hole;                // 0x1c the command-buffer hole
    be<u32> hole_next;           // 0x20 the RSX offset of hole + 4
    be<u32> seq;                 // 0x24 the PPU's job counter
    be<u16> pass_size;           // 0x28 sizes of the four blocks above
    be<u16> params_size;         // 0x2a
    be<u16> pass_consts_size;    // 0x2c
    be<u16> item_consts_size;    // 0x2e
    u8 _30[0xb0];
};
static_assert(sizeof(Job) == 0xe0);

// type 1: one word to main memory (the PPU's constant ring reads back how far the SPU got)
struct WriteJob {
    be<u32> type;    // 0x00 1
    be<u32> ea;      // 0x04
    be<u32> value;   // 0x08
};


// ---------------------------------------------------------------- command buffer in local store

// the SPU's copy of a CellGcmContextData (begin, end, current, callback) over a local-store buffer
struct CommandBuffer {
    be<u32>* begin;
    be<u32>* end;
    be<u32>* current;
    u32 callback;
};

// @spu renderer 0d7b8
void command_buffer_init(CommandBuffer* c, be<u32>* buffer, u32 size, u32 callback) {
    c->begin = buffer;
    c->current = buffer;
    c->end = buffer + (size & ~3u) / 4 - 1;
    c->callback = callback;
}

void put(CommandBuffer* c, u32 word) { *c->current++ = word; }

// ---------------------------------------------------------------- constant records

// A record is {u32 hash, u32 bytes, data}. The pass job gathers the records of its four sources, the first
// one of each hash winning, and sorts them by hash; the parameter tables then merge against the list.
u32 record_hash(const u8* r) { return rd32(r); }

// @spu renderer 0a100  appends the records of [data, data + size) whose hash is not in the list yet
void gather_records(const u8* data, u32 size, const u8** list, s32* count) {
    const u8* end = data + size;
    const u8* p = data;
    while (end > p) {
        const u8* record = p;
        const u32 hash = rd32(p);
        p += 8 + rd32(p + 4);
        bool found = false;
        for (s32 i = 0; i < *count; ++i) {
            if (record_hash(list[i]) == hash) {
                found = true;
                break;
            }
        }
        if (found) continue;
        list[*count] = record;
        *count += 1;
    }
}

// @spu renderer 0af48  std::sort of the list by hash (the SPU's introsort instantiation)
void sort_records(const u8** first, const u8** last) {
    std::sort(first, last, [](const u8* a, const u8* b) { return record_hash(a) < record_hash(b); });
}

// The parameter tables are sorted by hash too: one cursor walks the list. Moves *it to the record of
// 'hash' (returns it) or stops at the first larger one (returns null).
const u8* find_record(const u8** list_end, const u8**& it, u32 hash) {
    while (list_end > it) {
        const u32 key = record_hash(*it);
        if (hash == key) return *it;
        if (!(hash > key)) return nullptr;
        ++it;
    }
    return nullptr;
}

// ---------------------------------------------------------------- the pass job's pieces

constexpr u32 kSetTextureControl2 = 0x0b00;   // NV4097_SET_TEXTURE_CONTROL2 (+4 per unit)

// @spu renderer 0a9a0  the vertex program's uniform constants: SET_TRANSFORM_CONSTANT_LOAD blocks of up to
// 32 words from the parameter's record
void put_vertex_constants(CommandBuffer* c, const u8** list, const u8** list_end, const u8* pass) {
    auto* h = reinterpret_cast<const render::PassHeader*>(pass);
    const u8* p = pass + u32(h->vertex_params);
    const u8* end = p + (u32(h->vertex_params_size) & ~3u);
    const u8** it = list;
    while (end > p) {
        auto* param = reinterpret_cast<const render::VertexParam*>(p);
        p += sizeof(render::VertexParam);
        const u8* record = find_record(list_end, it, param->hash);
        if (!record) continue;
        const be<u32>* src = reinterpret_cast<const be<u32>*>(record + 8);
        const u32 words = param->size, reg = param->reg;
        const u32 blocks = words >> 5, rest = words & 31;
        for (u32 b = 0; b < blocks; ++b) {
            put(c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TRANSFORM_CONSTANT_LOAD, 33));
            put(c, reg + b * 8);
            for (u32 i = 0; i < 32; ++i) put(c, src[i]);
            src += 32;
        }
        if (rest) {
            put(c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TRANSFORM_CONSTANT_LOAD, rest + 1));
            put(c, reg + blocks * 8);
            for (u32 i = 0; i < rest; ++i) put(c, src[i]);
        }
        ++it;
    }
}

// @spu renderer 0a1e0  patches the fragment program's constants into the microcode copy. A table entry is
// {u32 hash, u16 byte offset into the record's data, u16 count, u16 microcode offsets[count]}: the four
// words go to every offset, their halves swapped (the RSX's fragment constant layout).
void patch_fragment_constants(const u8** list, const u8** list_end, const u8* pass, u8* ucode) {
    auto* h = reinterpret_cast<const render::PassHeader*>(pass);
    const u8* p = pass + u32(h->fragment_params);
    const u8* end = p + u32(h->fragment_params_size);
    const u8** it = list;
    while (end > p) {
        const u32 hash = rd32(p);
        const u16 index = rd16(p + 4), count = rd16(p + 6);
        const u8* offsets = p + 8;
        p = offsets + 2 * count;
        const u8* record = find_record(list_end, it, hash);
        if (!record) continue;
        const u8* data = record + 8 + index;
        u32 v[4];
        for (int k = 0; k < 4; ++k) {
            const u32 w = rd32(data + 4 * k);
            v[k] = (w << 16) | (w >> 16);
        }
        for (u32 i = 0; i < count; ++i) {
            u8* at = ucode + rd16(offsets + 2 * i);
            for (int k = 0; k < 4; ++k) wr32(at + 4 * k, v[k]);
        }
    }
}

// @spu renderer 0a430  the samplers: for each sampler parameter whose texture record is set, the texture
// (cellGcmSetTexture's words, border 1) and four sampler registers. A sampler entry is 12 bytes
// (render::SamplerParam); the texture record's data is {u32 gamma, u32 clamp s, u32 clamp t,
// CellGcmTexture} (0x20e28c writes it).
void put_samplers(CommandBuffer* c, const u8** list, const u8** list_end, const u8* pass) {
    auto* h = reinterpret_cast<const render::PassHeader*>(pass);
    const u8* p = pass + u32(h->sampler_params);
    const u8* end = p + u32(h->sampler_params_size);
    const u8** it = list;
    while (end > p) {
        const u32 hash = rd32(p);
        const u32 unit = p[5];   // (the low byte of the u16 unit)
        const u32 min_filter = p[6], mag_filter = p[7], convolution = p[8];
        const u32 wrap_r = p[11];   // (s and t come from the texture record)
        p += 12;
        const u8* record = find_record(list_end, it, hash);
        if (!record) continue;
        ++it;
        const u8* data = record + 8;
        const u32 gamma = rd32(data), clamp_s = rd32(data + 4), clamp_t = rd32(data + 8);
        auto* t = reinterpret_cast<const CellGcmTexture*>(data + 12);
        const u8 mipmap = t->mipmap;

        // cellGcmSetTexture (border 1)
        put(c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEXTURE_OFFSET + 0x20 * unit, 2));
        put(c, t->offset);
        put(c, (u32(t->location) + 1) | 8 | (u32(t->cubemap) << 2) | (u32(t->dimension) << 4) |
                   (u32(t->format) << 8) | (u32(mipmap) << 16));
        put(c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEXTURE_IMAGE_RECT + 0x20 * unit, 1));
        put(c, (u32(t->width) << 16) | u32(t->height));
        put(c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEXTURE_CONTROL3 + 4 * unit, 1));
        put(c, (u32(t->depth) << 20) | u32(t->pitch));
        put(c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEXTURE_CONTROL1 + 0x20 * unit, 1));
        put(c, t->remap);

        // control 0: enabled, max lod = mipmap levels (8.8 fixed point), 4x anisotropy with mipmaps
        const bool has_mips = mipmap > 1;
        const u32 max_lod = u32(f32(mipmap) * 256.0f) & 0xffff;
        put(c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEXTURE_CONTROL0 + 0x20 * unit, 1));
        put(c, 0x80000000u | (max_lod << 7) | (has_mips ? 0x20u : 0u));
        // address: s and t repeat (1) or clamp to edge (3), r from the sampler, sRGB, zfunc 1
        put(c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEXTURE_ADDRESS + 0x20 * unit, 1));
        put(c, (clamp_s == 0 ? 1u : 3u) | (clamp_t == 0 ? 0x100u : 0x300u) | (gamma == 0 ? 0u : 0x700000u) |
                   (wrap_r << 16) | 0x10000000u);
        // filter: bias 0x1fbe; linear minification becomes linear-mipmap-linear (6) on a mipmapped texture
        const u32 min_word = (has_mips && min_filter == 2) ? 0x61fbeu : (min_filter << 16) | 0x1fbe;
        put(c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TEXTURE_FILTER + 0x20 * unit, 1));
        put(c, (mag_filter << 24) | (convolution << 13) | min_word);
        put(c, CELL_GCM_METHOD(kSetTextureControl2 + 4 * unit, 1));
        put(c, 0x2dd6);
    }
}

// @spu renderer 0c068  the pass job (see the top of the file). The input blocks are in local store; the
// scratch after them holds the microcode copy, the command buffer (128-aligned) and the record list.
void process_pass(const u8* pass, const u8* params, u32 params_size, const u8* pass_consts, u32 pass_consts_size,
                  const u8* item_consts, u32 item_consts_size, u8* scratch, u32 fp_ea, u32 fp_offset, u32 hole_ea,
                  u32 hole_next) {
    auto* h = reinterpret_cast<const render::PassHeader*>(pass);
    const u32 ucode_size = align16(h->fragment_ucode_size);
    const u32 command_size = h->command_size;
    u8* ucode = scratch;
    auto* commands =
        reinterpret_cast<be<u32>*>((reinterpret_cast<uintptr_t>(scratch + ucode_size) + 127) & ~uintptr_t(127));
    CommandBuffer c;
    command_buffer_init(&c, commands, command_size, 0);

    // the records: this draw's, the pass's, the shader's, then the pass's defaults
    auto* list = reinterpret_cast<const u8**>(reinterpret_cast<u8*>(commands) + ((command_size + 15) & ~15u));
    s32 count = 0;
    gather_records(item_consts, item_consts_size, list, &count);
    gather_records(pass_consts, pass_consts_size, list, &count);
    gather_records(params, params_size, list, &count);
    gather_records(pass + u32(h->constants), h->constants_size, list, &count);
    const u8** list_end = list + count;
    sort_records(list, list_end);

    // the hole's first word: a jump to the commands after it (stored last)
    put(&c, 0x20000000u | hole_next);

    // the vertex program (cellGcmSetVertexProgram's words): load slot, 8 instructions per method
    const u8* vp = pass + u32(h->vertex_config);
    const be<u32>* vp_ucode = reinterpret_cast<const be<u32>*>(pass + u32(h->vertex_ucode));
    const u16 slot = rd16(vp), instructions = rd16(vp + 2);
    put(&c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TRANSFORM_PROGRAM_LOAD, 2));
    put(&c, slot);
    put(&c, slot);
    const u32 blocks = instructions >> 3, rest = (instructions & 7) * 4;
    for (u32 b = 0; b < blocks; ++b) {
        put(&c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TRANSFORM_PROGRAM, 32));
        for (u32 i = 0; i < 32; ++i) put(&c, vp_ucode[i]);
        vp_ucode += 32;
    }
    if (rest) {
        put(&c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TRANSFORM_PROGRAM, rest));
        for (u32 i = 0; i < rest; ++i) put(&c, vp_ucode[i]);
    }
    put(&c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_VERTEX_ATTRIB_INPUT_MASK, 1));
    put(&c, rd16(vp + 4));
    put(&c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_TRANSFORM_TIMEOUT, 1));
    put(&c, vp[6] > 32 ? 0x0030ffffu : 0x0020ffffu);   // by register count

    put_vertex_constants(&c, list, list_end, pass);

    // the fragment program: a copy of the microcode with this draw's constants
    if (u32 n = h->fragment_ucode_size) std::memcpy(ucode, pass + u32(h->fragment_ucode), n);
    patch_fragment_constants(list, list_end, pass, ucode);

    const u8* fp = pass + u32(h->fragment_config);   // CellCgbFragmentProgramConfiguration
    put(&c, CELL_GCM_METHOD(CELL_GCM_NV4097_INVALIDATE_L2, 1));   // the RSX reads programs through the texture cache
    put(&c, 1);
    put(&c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SHADER_PROGRAM, 1));
    put(&c, (fp_offset & 0x1fffffff) | (CELL_GCM_LOCATION_LOCAL + 1));
    put(&c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_VERTEX_ATTRIB_OUTPUT_MASK, 1));
    put(&c, rd32(fp + 4));
    u32 mask = rd16(fp + 8), tc2d = rd16(fp + 10), centroid = rd16(fp + 12);
    for (u32 method = CELL_GCM_NV4097_SET_TEX_COORD_CONTROL; mask; method += 4) {
        if (mask & 1) {
            put(&c, CELL_GCM_METHOD(method, 1));
            put(&c, (tc2d & 1) | ((centroid & 1) << 4));
        }
        mask >>= 1;
        tc2d >>= 1;
        centroid >>= 1;
    }
    const u32 registers = fp[0x14];
    put(&c, CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SHADER_CONTROL, 1));
    put(&c, rd32(fp + 0x10) | (registers > 1 ? registers << 24 : 0x2000000u));

    put_samplers(&c, list, list_end, pass);

    // the rest of the hole: NOPs
    const s32 used = s32((c.current - c.begin) * 4);
    if (u32(used) > command_size) {
        log("FATAL ERROR: precalculated command buffer hole size isn't big enough: Calculated: %d Actual: %d!\n",
            command_size, used);
        return;   // (the PS3 leaves the hole unfilled too: the RSX waits there for good)
    }
    const s32 nops = (s32(command_size) - used) / 4;
    for (s32 i = 0; i < nops; ++i) put(&c, 0);

    // the microcode to the ring, fenced before the commands that point the RSX at it
    if (ucode_size) dma_put(fp_ea, ucode, ucode_size);
    std::atomic_thread_fence(std::memory_order_seq_cst);

    // The commands: everything after the hole's first 128-byte line, then that line with the jump word last
    // (the RSX polls it; one DMA of a line lands at once on the PS3, memcpy does not).
    // port diagnostic: the hole must still hold the PPU's jump to itself; anything else means its
    // command-buffer memory was reused before this job ran
    if (const u32 w = std::atomic_ref<u32>(*ptr<u32>(hole_ea)).load(std::memory_order_acquire);
        w != gowc::bswap(0x20000000u | (hole_next - 4)))
        log("[spu] pass job: hole %08x is no longer a hole (%08x)\n", hole_ea, gowc::bswap(w));
    const u8* src = reinterpret_cast<const u8*>(c.begin);
    u32 first = 128 - (hole_ea & 127);
    if (!(first > command_size)) {
        if (command_size > first) std::memcpy(ptr<u8>(hole_ea + first), src + first, command_size - first);
    } else {
        first = command_size;
    }
    std::memcpy(ptr<u8>(hole_ea + 4), src + 4, first - 4);
    store_release(hole_ea, 0x20000000u | hole_next);
}

// @spu renderer 03198  ProcessCommand: returns 1 for the quit job
u32 process_command(const Job* job, u8* buffer) {
    switch (u32(job->type)) {
    case 0: {
        // the four blocks one after another, each rounded up to 16 bytes
        u8* pass = buffer;
        const u32 pass_size = align16(job->pass_size);
        u8* params = pass + pass_size;
        const u32 params_size = align16(job->params_size);
        u8* pass_consts = params + params_size;
        const u32 pass_consts_size = align16(job->pass_consts_size);
        u8* item_consts = pass_consts + pass_consts_size;
        const u32 item_consts_size = align16(job->item_consts_size);
        if (pass_size) dma_get(pass, job->pass, pass_size);
        if (params_size) dma_get(params, job->params, params_size);
        if (pass_consts_size) dma_get(pass_consts, job->pass_consts, pass_consts_size);
        if (item_consts_size) dma_get(item_consts, job->item_consts, item_consts_size);
        process_pass(pass, params, job->params_size, pass_consts, job->pass_consts_size, item_consts,
                     job->item_consts_size, item_consts + item_consts_size, job->fp_ucode, job->fp_offset, job->hole,
                     job->hole_next);
        return 0;
    }
    case 1: {
        auto* w = reinterpret_cast<const WriteJob*>(job);
        store_release(w->ea, w->value);
        return 4;
    }
    case 2:
        return 1;
    case 3:
        particle_job(reinterpret_cast<const u8*>(job), buffer);   // (renderer_particles.cpp)
        return 0;
    default:
        log("ProcessCommand: %d\n", u32(job->type));
        return 0;
    }
}

// @spu renderer 030b8  The SPU polls its queue (a non-blocking cellSpursLFQueue pop, then a task poll and
// yield); here the pop blocks.
void renderer_task_main(const CellSpursTaskArgument& arg) {
    auto* queue = reinterpret_cast<CellSpursLFQueue*>(uintptr_t(u32(arg.u32v[1])));
    u8* ls = static_cast<u8*>(::operator new(kLsBss + kBufferSize, std::align_val_t(128)));
    u8* buffer = ls + kLsBss;
    log("Renderer_SPU: Startup\n");
    alignas(16) Job job;
    for (;;) {
        const s32 ret = spurs_task::lfqueue_pop(queue, &job, true);
        if (ret == CELL_SPURS_TASK_ERROR_SHUTDOWN) break;
        if (ret != 0) continue;
        if (process_command(&job, buffer) == 1) break;
    }
    log("Renderer_SPU: Shutdown\n");
    ::operator delete(ls, std::align_val_t(128));
    spurs_task::exit(0);
}

}  // namespace

}  // namespace gowc::spu

namespace gowc::ps3 {
const SpuProgram spu_renderer = {"Renderer_SPU", GOWC_PICK(0x00495500, 0x004d7d00), spu::renderer_task_main};
}  // namespace gowc::ps3
