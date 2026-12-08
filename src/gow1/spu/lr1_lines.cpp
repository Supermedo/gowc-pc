// SuperMedo God of War Collection PC - the effects DSP SPU program's delay lines (see lr1_spu.h): the job's
// local store heap, the tap line (the early reflections) and the feedback lines. Decompiled from the SPU code
// with tools/spudis.py and checked against it with tools/spuemu.py.
//
// The lines live in main memory (the effect's delay memory); each block the program DMAs a window of a line
// into a heap block, reads and writes the window and puts it back. Here a DMA is a copy between game memory
// and the heap block, and the windows are the program's: 128-byte aligned (so a put also writes back the
// frames around the block that came in with it), zeroed instead of loaded while the line is not full yet.
// The delay memory holds host-order floats (on the PS3 big-endian ones; only this program reads it).
#include "gow1/spu/lr1_spu.h"

#include <cmath>
#include <cstring>

namespace gowc::spu::lr1 {

namespace {

u8* main_mem(u32 ea) { return ptr<u8>(ea); }

void dma_get(void* ls, u32 ea, u32 size) {
    if (size) std::memcpy(ls, main_mem(ea), size);
}
void dma_put(const void* ls, u32 ea, u32 size) {
    if (size) std::memcpy(main_mem(ea), ls, size);
}

u8* heap_block(Ctx& ctx, u32 size, bool high) { return high ? alloc_high(*ctx.heap, size) : alloc_low(*ctx.heap, size); }
void heap_release(Ctx& ctx, u32 size, bool high) {
    if (high) free_high(*ctx.heap, size);
    else free_low(*ctx.heap, size);
}

// the program's floor and ceiling (cflts / csflt with the 2^23 check; the same as floorf / ceilf)
f32 floor_f(f32 x) { return std::floor(x); }
f32 ceil_f(f32 x) { return std::ceil(x); }
f32 trunc_f(f32 x) { return std::trunc(x); }

}  // namespace

// ---------------------------------------------------------------- the heap

// @spu lr1 0d820
void heap_init(Heap& h, u8* base, u32 size, u32 align) {
    h.base = base;
    h.low = base;
    h.high = base + size;
    h.used = 0;
    h.capacity = size;
    h.align = align;
}

// @spu lr1 0d930  a zeroed block from the low end (null when it does not fit)
u8* alloc_low(Heap& h, u32 size) {
    size = (size + h.align - 1) & ~(h.align - 1);
    if (size > h.capacity - h.used) return nullptr;
    u8* p = h.low;
    h.low += size;
    h.used += size;
    std::memset(p, 0, size);
    return p;
}

// @spu lr1 0da88  a zeroed block from the high end
u8* alloc_high(Heap& h, u32 size) {
    size = (size + h.align - 1) & ~(h.align - 1);
    if (size > h.capacity - h.used) return nullptr;
    h.high -= size;
    h.used += size;
    std::memset(h.high, 0, size);
    return h.high;
}

// @spu lr1 0d8c8
void free_low(Heap& h, u32 size) {
    if (size > u32(h.low - h.base)) return;
    h.low -= size;
    h.used -= size;
}

// @spu lr1 0d858
void free_high(Heap& h, u32 size) {
    if (size > u32(h.base + h.capacity - h.high)) return;
    h.high += size;
    h.used -= size;
}

// ---------------------------------------------------------------- the tap line

// @spu lr1 04828  the taps' setting: at most 16, each time clamped into [lo, hi]
void taps_set(TapDesc& t, u32 memory, u32 count, f32 lo, f32 hi, const f32* times, u32 flags) {
    if (count > 16) count = 16;
    t.memory = memory;
    t.count = count;
    t.flags = flags;
    t.lo = lo;
    t.hi = hi;
    if (!times || !count) return;
    for (u32 i = 0; i < count; ++i) {
        const f32 v = times[i];
        const f32 m = v > hi ? hi : v;
        t.time[i] = lo > v ? lo : m;
    }
}

// @spu lr1 04ca0  the taps' windows for the block. On the first use the line is set up (hi seconds rounded
// up to whole blocks, from the start of the delay memory); a tap whose time changed gets its delay (whole
// frames, rounded up) and read position again. Each window runs from the tap's read position (aligned down
// to 128 bytes) over the block; it comes in by DMA (two parts at the line's end) or zeroed while the line
// has not been filled that far yet.
void taps_load(const TapDesc& t, DelayTaps& d, const Info& info, Ctx& ctx) {
    if (u32(d.base) == 0) {
        std::memset(&d, 0, sizeof(d));
        const u32 frames = info.frames;
        const u32 n = u32(s32(ceil_f(f32(info.rate) * f32(t.hi))));
        const u32 len = (frames + n - 1) & u32(-s32(frames));
        d.frames = len;
        d.size = len * 4;
        d.base = t.memory;
        d.write = t.memory;
        d.end = u32(t.memory) + len * 4;
        for (u32 i = 0; i < u32(t.count); ++i) d.read[i] = t.memory;
    }
    d.count = t.count;
    if (u32(t.count) == 0) return;
    const u32 bytes = info.frames * 4;
    const f32 rate = f32(info.rate);
    for (u32 i = 0; i < u32(t.count); ++i) {
        if (!(f32(d.time[i]) == f32(t.time[i]))) {
            const f32 time = t.time[i];
            d.time[i] = time;
            const f32 dl = time * rate;
            d.frac[i] = 1.0f - (dl - trunc_f(dl));
            const u32 delay = u32(s32(ceil_f(dl)));
            d.delay[i] = delay;
            u32 read = u32(d.write) - delay * 4;
            if (u32(d.base) > read) read += u32(d.size);
            d.read[i] = read;
            d.misalign[i] = read & 15;
            d.offset[i] = read & 127;
        }
        u32 size = (bytes + 127 + u32(d.offset[i])) & ~127u;
        if (size > u32(d.size)) size = d.size;
        u8* buf = heap_block(ctx, size, !(u32(t.flags) & 1));
        d.window[i] = buf;
        d.window_size[i] = size;
        d.data[i] = reinterpret_cast<f32*>(buf + u32(d.offset[i]));
        if (u32(d.delay[i]) > u32(d.filled)) {
            std::memset(buf, 0, size);
        } else {
            const u32 ea = u32(d.read[i]) - u32(d.offset[i]);
            u32 first = u32(d.end) - ea;
            if (size < first) first = size;
            dma_get(buf, ea, first);
            if (size - first) dma_get(buf + first, d.base, size - first);
        }
        u32 read = u32(d.read[i]) + bytes;
        if (!(u32(d.end) > read)) read -= u32(d.size);
        d.read[i] = read;
    }
}

// @spu lr1 048e0  a tap's frames of the block
void taps_read(const DelayTaps& d, u32 tap, f32* dst, u32 frames) {
    std::memmove(dst, d.data[tap].get(), frames * 4);
}

// @spu lr1 04810  the block taps_store puts into the line
void taps_set_block(DelayTaps& d, f32* block) { d.block = block; }

// @spu lr1 04a70  the block into the line at the write position, the taps' windows freed
void taps_store(const TapDesc& t, DelayTaps& d, u32 frames, Ctx& ctx) {
    const u32 bytes = frames * 4;
    dma_put(d.block.get(), d.write, bytes);
    u32 w = u32(d.write) + bytes;
    if (!(u32(d.end) > w)) w -= u32(d.size);
    d.write = w;
    u32 filled = u32(d.filled) + frames;
    if (filled > u32(d.frames)) filled = d.frames;
    d.filled = filled;
    d.block = nullptr;
    for (u32 i = 0; i < u32(t.count); ++i) {
        heap_release(ctx, d.window_size[i], !(u32(t.flags) & 1));
        d.window[i] = nullptr;
        d.data[i] = nullptr;
        d.window_size[i] = 0;
    }
}

// ---------------------------------------------------------------- the feedback lines

// @spu lr1 056e8  the line's window for the block: from the write position (aligned down to 128 bytes) to the
// end of the frames read `whole` frames back (the line read ahead by its length less the delay), in two
// parts when it passes the line's end. On the first use the line is set up from its descriptor.
void line_load(const LineDesc& q, Line& l, const Info& info, Ctx& ctx) {
    const bool in_frames = (u32(q.flags) & 2) != 0;
    const f32 rate = f32(info.rate);
    if (u32(l.base) == 0) {
        std::memset(&l, 0, sizeof(l));
        const f32 dmax = in_frames ? f32(q.max_delay) : rate * f32(q.max_delay);
        const u32 n = u32(floor_f(dmax));
        l.frames = n;
        l.size = n * 4;
        l.alloc = (n * 4 + 127) & ~127u;
        l.max_delay = dmax;
        l.base = q.memory;
        l.end = u32(q.memory) + n * 4;
        l.write = q.memory;
        l.filled = 0;
        l.index = u32(q.flags) >> 24;
    }
    const f32 dmax = l.max_delay;
    const f32 lo = dmax - 128.0f;
    f32 dl = in_frames ? f32(q.delay) : f32(q.delay) * rate;
    {
        const f32 m = dl > dmax ? dmax : dl;
        dl = lo > dl ? lo : m;
    }
    l.delay = dl;
    l.frac = dl - trunc_f(dl);
    const u32 whole = u32(floor_f(dl));
    l.whole = whole;
    const u32 write = l.write;
    u32 read = write - whole * 4;
    if (u32(l.base) > read) read += u32(l.size);
    l.read = read;

    const u32 frames = info.frames;
    const u32 bytes = frames * 4;
    const u32 ahead = u32(l.size) - whole * 4;     // the read position ahead of the write position
    const u32 span = ahead + bytes;                // write .. the end of the block read
    const u32 to_end = u32(l.end) - write;
    const u32 skew = write & 127;
    const u32 part = (u32(l.frames) - whole) + frames;
    u32 read_off;
    l.ea1 = write & ~127u;
    if (!(span > to_end)) {
        l.bytes1 = (skew + span + 127) & ~127u;
        l.part1 = part;
        l.ea2 = 0;
        l.bytes2 = 0;
        l.part2 = 0;
        l.read1 = frames;
        l.read2 = 0;
        read_off = ahead + skew;
    } else {
        l.bytes1 = (skew + to_end + 127) & ~127u;
        l.part1 = to_end / 4;
        l.ea2 = l.base;
        l.bytes2 = (span - to_end + 127) & ~127u;
        l.part2 = part - to_end / 4;
        if (to_end > ahead) {
            const u32 r1 = to_end / 4 - (u32(l.frames) - whole);
            l.read1 = r1;
            l.read2 = frames - r1;
            read_off = ahead + skew;
        } else {
            // the read frames are all in the second part; the program takes their offset from the read
            // position's misalignment in the line (not the second part's start)
            l.read1 = 0;
            l.read2 = frames;
            read_off = u32(l.bytes1) + (read & 127);
        }
    }
    const u32 size = u32(l.bytes1) + u32(l.bytes2);
    u8* buf = heap_block(ctx, size, !(u32(q.flags) & 1));
    // while the line is not full the first part is zeroed instead of loaded; the second always comes in
    if (u32(l.frames) > u32(l.filled)) std::memset(buf, 0, size);
    else dma_get(buf, l.ea1, l.bytes1);
    if (u32(l.bytes2)) dma_get(buf + u32(l.bytes1), l.ea2, l.bytes2);
    l.window = buf;
    l.read_ptr = reinterpret_cast<f32*>(buf + read_off);
    l.write_ptr = reinterpret_cast<f32*>(buf + skew);
    l.window_size = size;
}

// @spu lr1 05e68  the block's delayed frames
void line_read(const Line& l, f32* dst, u32 frames) {
    (void)frames;
    const u32 r1 = l.read1, r2 = l.read2;
    std::memmove(dst, l.read_ptr.get(), r1 * 4);
    const f32* second = r1 == 0 ? l.read_ptr.get() : reinterpret_cast<const f32*>(l.window.get() + u32(l.bytes1));
    std::memmove(dst + r1, second, r2 * 4);
}

// @spu lr1 061a8  the block's input at the write position (into the second part past the line's end)
void line_write(const Line& l, const f32* src, u32 frames) {
    u32 first = frames < u32(l.part1) ? frames : u32(l.part1);
    std::memmove(l.write_ptr.get(), src, first * 4);
    u32 second = frames - first;
    if (second > u32(l.part2)) second = l.part2;
    std::memmove(l.window.get() + u32(l.bytes1), src + first, second * 4);
}

// @spu lr1 05448  the window back into the line, the write position on by the block, the window freed
void line_store(const LineDesc& q, Line& l, const Info& info, Ctx& ctx) {
    dma_put(l.window.get(), l.ea1, l.bytes1);
    if (u32(l.bytes2)) dma_put(l.window.get() + u32(l.bytes1), l.ea2, l.bytes2);
    u32 filled = u32(l.filled) + info.frames;
    if (filled > u32(l.frames)) filled = l.frames;
    l.filled = filled;
    u32 w = u32(l.write) + info.frames * 4;
    if (!(u32(l.end) > w)) w -= u32(l.size);
    l.write = w;
    heap_release(ctx, l.window_size, !(u32(q.flags) & 1));
    l.window = nullptr;          // (the frame counts part1, part2, read1, read2 stay)
    l.read_ptr = nullptr;
    l.write_ptr = nullptr;
    l.window_size = 0;
    l.ea1 = 0;
    l.bytes1 = 0;
    l.ea2 = 0;
    l.bytes2 = 0;
}

}  // namespace gowc::spu::lr1
