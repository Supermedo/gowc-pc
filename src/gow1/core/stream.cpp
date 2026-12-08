// SuperMedo God of War Collection PC - decompiled GOW1: buffered output streams (see stream.h).
#include "sdk/cxxrt.h"
#include "gow1//core/stream.h"

#include <cstring>

#include "gow1/mem/heap.h"
#include "sdk/libc.h"


namespace gowc::core {

namespace {

// ---- Stream (vtable 0x4d3a38)
// @gow1 0010f2a8 @gow2 00187a20
void stream_dtor_vt(Stream* s) { stream_destruct(s); }
// @gow1 0010f260 @gow2 001879d8
void stream_destroy_vt(Stream* s) {
    stream_destruct(s);
    mem::free_checked(s);
}
const StreamVt g_stream_vt = {stream_dtor_vt, stream_destroy_vt,
                              reinterpret_cast<void (*)(Stream*, const u8*, u32)>(gowc::sdk::pure_virtual_called)};   // @gow1 004d3a38 @gow2 00513358

// ---- ByteStream (vtable 0x4d8570)
// @gow1 00265014 @gow2 00184bcc  vector::resize(size + n), then the bytes copied to the old end
void byte_stream_write_out(Stream* self, const u8* data, u32 size) {
    auto* s = static_cast<ByteStream*>(self);
    const u32 at = s->data.size();
    s->data.resize(at + size);
    std::memcpy(s->data.begin_ptr() + at, data, size);
}
void byte_stream_dtor_vt(Stream* s) { byte_stream_destruct(static_cast<ByteStream*>(s)); }
// @gow1 00264e94 @gow2 00184a4c
void byte_stream_destroy_vt(Stream* s) {
    byte_stream_destruct(static_cast<ByteStream*>(s));
    mem::free_checked(s);
}
const StreamVt g_byte_stream_vt = {byte_stream_dtor_vt, byte_stream_destroy_vt, byte_stream_write_out};   // @gow1 004d8570 @gow2 005132f8

// ---- RelocStream (vtable 0x4d8588)
void reloc_stream_dtor_vt(Stream* s) { reloc_stream_destruct(static_cast<RelocStream*>(s)); }
// @gow1 00266ca4 @gow2 00187634
void reloc_stream_destroy_vt(Stream* s) {
    reloc_stream_destruct(static_cast<RelocStream*>(s));
    mem::free_checked(s);
}
const StreamVt g_reloc_stream_vt = {reloc_stream_dtor_vt, reloc_stream_destroy_vt, byte_stream_write_out};   // @gow1 004d8588 @gow2 00513328

// basic_string::compare
s32 compare(const game::StdString* a, const game::StdString* b) {
    const u32 na = a->size, nb = b->size;
    const s32 r = std::memcmp(a->myptr(), b->myptr(), na < nb ? na : nb);
    if (r != 0) return r;
    return na < nb ? -1 : (na != nb ? 1 : 0);
}

void string_empty(game::StdString* s) {
    s->res = game::StdString::kBufSize - 1;
    s->size = 0;
    s->bx.buf[0] = 0;
}

RelocFixupNode* new_fixup_head() {
    auto* h = static_cast<RelocFixupNode*>(mem::alloc_aligned(sizeof(RelocFixupNode), 4));
    h->next = h;
    h->prev = h;
    return h;
}

// list::clear: every node's strings destroyed and the node freed
void clear_fixups(RelocFixupList* l) {
    RelocFixupNode* h = l->head.get();
    RelocFixupNode* n = h->next.get();
    l->size = 0;
    h->next = h;
    h->prev = h;
    while (n != h) {
        RelocFixupNode* next = n->next.get();
        game::destruct(&n->value.base);
        game::destruct(&n->value.name);
        mem::free_checked(n);
        n = next;
    }
}

}  // namespace

bool RelocMarkLess::operator()(const game::StdString* a, const game::StdString* b) const {
    return compare(a, b) < 0;
}

// ---- Stream
// @gow1 0010f370 @gow2 00187ae8 @gow1 0010f310 @gow2 00187a88
void stream_construct(Stream* s, u32 capacity) {
    s->vt = &g_stream_vt;
    s->used = 0;
    s->capacity = capacity;
    s->buffer = static_cast<u8*>(mem::alloc(capacity));
    s->owns_buffer = 1;
    s->total = 0;
}

// @gow1 0010f2dc @gow2 00187a54
void stream_destruct(Stream* s) {
    s->vt = &g_stream_vt;
    mem::free_checked(s->buffer.get());
}

// @gow1 0010f1f8 @gow2 00187970
void stream_flush(Stream* s) {
    if (u32 n = s->used) {
        s->vt->write_out(s, s->buffer.get(), n);
        s->used = 0;
    }
}

// @gow1 0010f3d0 @gow2 00187b48
void stream_write(Stream* s, const void* data, u32 size) {
    const u8* src = static_cast<const u8*>(data);
    s->total = u32(s->total) + size;
    if (u32(s->used) + size <= u32(s->capacity)) {
        std::memcpy(s->buffer.get() + u32(s->used), src, size);
        s->used = u32(s->used) + size;
        return;
    }
    u32 left = size;
    while (left) {
        const u32 room = u32(s->capacity) - u32(s->used);
        const u8* from = src + (size - left);
        if (room > left) {   // the rest fits
            std::memcpy(s->buffer.get() + u32(s->used), from, left);
            s->used = u32(s->used) + left;
            return;
        }
        if (room == 0) {   // full: hand the buffer on
            if (u32 n = s->used) s->vt->write_out(s, s->buffer.get(), n);
            s->used = 0;
            continue;
        }
        std::memcpy(s->buffer.get() + u32(s->used), from, room);
        s->used = u32(s->used) + room;
        left -= room;
    }
}

// ---- ByteStream
// @gow1 002652c8 @gow2 00184ff4 @gow2 00184e80  @gow1 0026543c
void byte_stream_construct(ByteStream* s, u32 capacity) {
    stream_construct(s, capacity);
    s->vt = &g_byte_stream_vt;
    s->data.construct();
}

// @gow1 00264f1c @gow2 00184ad4  @gow1 00264f98 @gow2 00184b50
void byte_stream_destruct(ByteStream* s) {
    s->vt = &g_byte_stream_vt;
    stream_flush(s);
    if (s->data.first) mem::free_checked(s->data.first.get());
    s->data.construct();
    stream_destruct(s);
}

// @gow1 00264d40 @gow2 001848f8
s32 byte_stream_tell(const ByteStream* s) { return s32(s->total); }

// @gow1 00264e2c @gow2 001849e4  @gow1 00264e60 @gow2 00184a18
u8* byte_stream_data(ByteStream* s) {
    stream_flush(s);
    return s->data.first.get();
}

// @gow1 00265498 @gow2 00185e28
void byte_stream_align(ByteStream* s, u32 align) {
    const s32 to = s32((u32(byte_stream_tell(s)) + align - 1) & u32(-s32(align)));
    while (to > byte_stream_tell(s)) stream_put(s, 0xff);
}

// ---- RelocStream
// @gow1 00265560 @gow2 00185ef0 @gow1 0026563c @gow2 00185fcc
void reloc_stream_construct(RelocStream* s, u32 capacity) {
    byte_stream_construct(s, capacity);
    s->vt = &g_reloc_stream_vt;
    s->fixups.head = new_fixup_head();
    s->fixups.size = 0;
    s->marks.construct();
}

// @gow1 00265ff0 @gow2 00186980 @gow1 00266af4 @gow2 00187484
void reloc_stream_destruct(RelocStream* s) {
    s->vt = &g_reloc_stream_vt;
    s->marks.destruct();
    clear_fixups(&s->fixups);
    mem::free_checked(s->fixups.head.get());
    s->fixups.head = nullptr;
    byte_stream_destruct(s);
}

// @gow1 00266ee4 @gow2 00187874  marks[name] = tell()
void reloc_stream_mark(RelocStream* s, const game::StdString* name) {
    using Node = RelocMarkMap::Node;
    Node* where = s->marks.lower_bound(name);
    if (where == s->marks.head.get() || compare(name, &where->value.first) < 0) {
        alignas(4) u8 raw[sizeof(RelocMark)];
        auto* v = reinterpret_cast<RelocMark*>(raw);
        game::copy_construct(&v->first, name);
        v->second = 0;
        where = s->marks.insert_unique(*v);
        game::destruct(&v->first);
    }
    where->value.second = byte_stream_tell(s);
}

// @gow1 002661c4 @gow2 00186b54  fixups.push_back({type, tell(), base.empty() ? tell() : -1, name, base})
void reloc_stream_add_fixup(RelocStream* s, u32 type, const game::StdString* name, const game::StdString* base) {
    const u32 offset = u32(byte_stream_tell(s));
    const s32 base_offset = u32(base->size) == 0 ? byte_stream_tell(s) : -1;
    auto* n = static_cast<RelocFixupNode*>(mem::alloc_aligned(sizeof(RelocFixupNode), 4));
    n->value.type = type;
    n->value.offset = offset;
    n->value.base_offset = base_offset;
    string_empty(&n->value.name);
    game::assign(&n->value.name, name);
    string_empty(&n->value.base);
    game::assign(&n->value.base, base);
    RelocFixupNode* h = s->fixups.head.get();
    n->next = h;
    n->prev = h->prev;
    h->prev->next = n;
    h->prev = n;
    s->fixups.size = u32(s->fixups.size) + 1;
}

// @gow1 00266a48 @gow2 001873d8
void reloc_stream_fixup32(RelocStream* s, const game::StdString* name, const game::StdString* base) {
    reloc_stream_add_fixup(s, 1, name, base);
    stream_write_be<u32>(s, 0xfeedbabe);
}

// @gow1 002659b4 @gow2 00186344
void reloc_stream_resolve(RelocStream* s) {
    RelocFixupNode* h = s->fixups.head.get();
    for (RelocFixupNode* n = h->next.get(); n != h; n = n->next.get()) {
        RelocFixup& f = n->value;
        auto* end = s->marks.head.get();
        auto* target = s->marks.find(&f.name);
        if (target == end) {   // an unknown name: zero
            u8* p = byte_stream_data(s) + u32(f.offset);
            if (u32(f.type) == 0) *reinterpret_cast<be<u16>*>(p) = 0;
            else if (u32(f.type) == 1) *reinterpret_cast<be<u32>*>(p) = 0;
            continue;
        }
        s32 base = f.base_offset;
        auto* b = s->marks.find(&f.base);
        if (b != end) base = b->value.second;
        if (base < 0) continue;
        const s32 delta = s32(target->value.second) - base;
        u8* p = byte_stream_data(s) + u32(f.offset);
        if (u32(f.type) == 0) *reinterpret_cast<be<u16>*>(p) = u16(delta);
        else if (u32(f.type) == 1) *reinterpret_cast<be<u32>*>(p) = u32(delta);
    }
    clear_fixups(&s->fixups);
}

}  // namespace gowc::core
