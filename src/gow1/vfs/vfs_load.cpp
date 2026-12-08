// SuperMedo God of War Collection PC - decompiled GOW1: the VFS data loader (0x1c681c) and the byte streams
// it reads through (see vfs.h).
//
// The data is a run of tokens, each a tag byte whose high nibble says what follows:
//   0x10 name    enter that child of the current directory. In a template directory a missing child
//                named by a number is made (the template's "Create Instance" action); any other missing
//                child is skipped with everything under it.
//   0x20 id      a value for the variable with that name hash (little-endian u32) in the current
//                directory; the tag's low nibble gives its size (4 .. 0x1000 bytes).
//   0x40         leave the current directory: the parent drops it (the data built it to be consumed).
//   0x80 path    from the root through each element ('/'-separated), making template instances as
//                for 0x10; the directory reached is dropped too if the data ends inside it.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/rb_tree.h"
#include "gow1/platform/media.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/vfs/variables.h"
#include "gow1/vfs/vfs.h"
#include "gowc/arena.h"

extern "C" {
extern gowc::be<gowc::u32> g_006a2508;   // what the memory scratch block holds (8: VFS values)
extern gowc::u8 g_006d08a0[0x80];        // the variables' change handlers
}

namespace gowc::engine {
struct FrameTreeNode;
}
namespace gowc::game {
engine::FrameTreeNode* frame_tree_find_current(const char* name);   // 0x1bd954 creature_ai.cpp
}

namespace gowc::vfs {

// ---- streams

namespace {

[[noreturn]] void stream_pure(Stream*) { fatal("pure virtual call (vfs::Stream)"); }
u8 stream_pure_peek(Stream* s) { stream_pure(s); }
void stream_pure_read(Stream* s, void*, u32) { stream_pure(s); }

// @gow1 001e7ed0 @gow2-twin 003171a8
void stream_destroy(Stream* s) {
    stream_destruct(s);
    mem::free_checked(s);
}

// the file streams' buffer: one stream at a time
struct FileStreamBuffer {
    u8 busy;                // 0x00
    u8 _01[7];
    u8 data[0x1000];        // 0x08
};
FileStreamBuffer g_file_stream_buffer;   // @gow1 006d2140

// @gow1 001e7f18  past the first half: the second half moves down and the file refills it
void file_stream_refill(FileStream* s) {
    if (s32(s->pos) <= 0x800) return;
    u8* buf = s->buf;
    std::memcpy(buf, buf + 0x800, 0x800);
    s->pos = s32(s->pos) - 0x800;
    media::File* f = s->file;
    const u32 got = f->vt->read(f, buf + 0x800, 0x800);
    s->count = s32(s->count) + s32(got) - 0x800;
}

// @gow1 001e7fbc
void file_stream_read(FileStream* s, void* out, u32 n) {
    std::memcpy(out, s->buf.get() + s32(s->pos), n);
    s->pos = s32(s->pos) + s32(n);
    file_stream_refill(s);
}

// @gow1 001e7ebc
u8 file_stream_peek(FileStream* s) { return s->buf.get()[s32(s->pos)]; }

// @gow1 003a6e9c
void file_stream_destroy(FileStream* s) {
    file_stream_destruct(s);
    mem::free_checked(s);
}

// the memory scratch block's bytes in use, and its base when last taken
be<u32> g_scratch_used;      // @gow1 006d099c
bep<u8> g_scratch_base;      // @gow1 006d09a0

// @gow1 00396754
void scratch_stream_read(ScratchStream* s, void* out, u32 n) {
    std::memcpy(out, s->data.get() + u16(s->pos), n);
    s->pos = u16(u16(s->pos) + n);
}

// @gow1 003966d8
u8 scratch_stream_peek(ScratchStream* s) { return s->data.get()[u16(s->pos)]; }

// @gow1 003967b4
void scratch_stream_destroy(ScratchStream* s) {
    scratch_stream_destruct(s);
    mem::free_checked(s);
}

// a value of 'size' bytes read from 'in' into the scratch block (given back by scratch_stream_destruct)
void scratch_stream_take(ScratchStream* s, FileStream* in, u16 size) {
    auto* base = static_cast<u8*>(mem::g_mem.scratch.get());
    g_006a2508 = 8;
    g_scratch_base = base;
    s->vt = &g_scratch_stream_vt;
    s->writing = 0;
    s->pos = 0;
    s->size = size;
    s->data = base + u32(g_scratch_used);
    in->vt->read(in, s->data, size);
    g_scratch_used = u32(g_scratch_used) + size;
}

}  // namespace

const StreamVt g_stream_vt = {stream_destruct, stream_destroy, stream_pure_read, stream_pure_peek};   // @gow1 004d7bc0 @gow2-twin 00518318
const StreamVt g_file_stream_vt = {
    reinterpret_cast<void (*)(Stream*)>(file_stream_destruct),
    reinterpret_cast<void (*)(Stream*)>(file_stream_destroy),
    reinterpret_cast<void (*)(Stream*, void*, u32)>(file_stream_read),
    reinterpret_cast<u8 (*)(Stream*)>(file_stream_peek),
};   // @gow1 004d7ba8
const StreamVt g_scratch_stream_vt = {
    reinterpret_cast<void (*)(Stream*)>(scratch_stream_destruct),
    reinterpret_cast<void (*)(Stream*)>(scratch_stream_destroy),
    reinterpret_cast<void (*)(Stream*, void*, u32)>(scratch_stream_read),
    reinterpret_cast<u8 (*)(Stream*)>(scratch_stream_peek),
};   // @gow1 004d6da8

// @gow1 001e7f00 @gow2-twin 003171d8  @gow1 001e7f0c @gow2-twin 003171e4
void stream_destruct(Stream* s) { s->vt = &g_stream_vt; }

// @gow1 001e8140 @gow1 001e8020  the first 0x1000 bytes are read at once
void file_stream_construct(FileStream* s, media::File* f) {
    s->vt = &g_stream_vt;
    s->writing = 0;
    s->vt = &g_file_stream_vt;
    if (g_file_stream_buffer.busy) {
        std::puts("Used!");
        std::exit(-1);
    }
    g_file_stream_buffer.busy = 1;
    s->buf = g_file_stream_buffer.data;
    s->file = f;
    s->pos = 0;
    s->count = s32(f->vt->read(f, s->buf, 0x1000));
    const auto* head = reinterpret_cast<const be<u32>*>(s->buf.get());
    if (u32(head[0]) != 0x98badcfeu) {
        s->size = 0;
        return;
    }
    s->pos = 8;
    s->size = s32(bswap(u32(head[1])));
}

// @gow1 003a6e80  @gow1 001c68a0 (inlined)
void file_stream_destruct(FileStream* s) {
    s->vt = &g_file_stream_vt;
    g_file_stream_buffer.busy = 0;
    stream_destruct(s);
}

// @gow1 001e7e88  everything read and the file had no more
bool file_stream_at_end(const FileStream* s) { return s32(s->pos) >= s32(s->count) && s32(s->count) <= 0x7ff; }

// @gow1 0039680c
void scratch_stream_destruct(ScratchStream* s) {
    s->vt = &g_scratch_stream_vt;
    g_scratch_used = u32(g_scratch_used) - u16(s->size);
    stream_destruct(s);
}

// ---- lookups

// @gow1 001c79c0
Object* cursor_find_from(Cursor* c, const char* path, Object* from, s16 start, be<u16>* index) {
    if (*path == '/') return cursor_find_from(c, path + 1, c->root, start, index);
    Object* found = c->root;
    char element[0x200];
    for (;;) {
        const char* next = path_element(element, path);
        if (!element[0]) return found;
        found = dir_find(static_cast<Dir*>(from), element, start, index);
        if (!found || !next) return found;
        from = found;
        path = next;
    }
}

namespace {

bep<Action> g_running_action;   // @gow1 006d0968

// @gow1 001c574c
void action_run(Action* a) {
    g_running_action = a;
    reinterpret_cast<void (*)(void*, u32, u32)>(a->fn.get())(a->target, a->_18, a->_1c);
    g_running_action = nullptr;
}

bool is_template(const Object* o) { return o->type() == kTypeDir5; }

// @gow1 001c8700
bool template_has_instance(TemplateDir* d, u16 ref_num) {
    auto* tree = reinterpret_cast<bep<engine::RbNode>*>(&d->tmpl->_34);
    return engine::rb_find(tree, ref_num) != nullptr;
}

// @gow1 001c86a4  an instance already there is taken again
void template_reuse(TemplateDir* d, u16 ref_num) {
    TweakTemplate* t = d->tmpl;
    TemplateInstance* inst = template_instance(t, ref_num, false);
    inst->uses = u16(u16(inst->uses) + 1);
    frame_add_instance(g_vfs.owner, t, inst);
}

// a new instance: its number goes in the template's ref number variable, then "Create Instance" runs
void template_create(TemplateDir* d, u16 ref_num) {
    Var* ref = d->ref_num;
    reinterpret_cast<void (*)(Var*, s32)>(reinterpret_cast<const VarVt*>(ref->vt.get())->set_int)(ref, ref_num);
    action_run(d->action);
}

// a variable takes its value from the stream, then its change handler runs
void var_load(Var* v, Stream* s) {
    reinterpret_cast<void (*)(Var*, Stream*, u32)>(reinterpret_cast<const VarVt*>(v->vt.get())->load)(v, s, 1);
    if (const u32 h = u32(v->kind) & 0x1f) reinterpret_cast<bfn<VarHandler>*>(g_006d08a0)[h].get()(v);
}

// the token tags
enum : u8 { kTokenEnter = 0x10, kTokenValue = 0x20, kTokenLeave = 0x40, kTokenPath = 0x80 };
const u16 kValueBytes[8] = {4, 0x20, 0x40, 0x100, 0x200, 0x400, 0x800, 0x1000};

// the dir the loader left, dropped by its parent (by the index it was found at, when that still holds)
void drop_child(Dir* parent, Object* child, be<u16>* index) {
    const s16 at = s16(u16(*index));
    if (at >= 0 && at < parent->vt->count(parent) && parent->vt->child(parent, at) == child) {
        parent->vt->remove_at(parent, at);
        return;
    }
    *index = u16(parent->vt->remove(parent, child));
}

struct Loader {
    FileStream in;
    Cursor* c;
    s32 result;
    s32 skip = 0;               // depth inside directories that do not exist
    Dir* entered = nullptr;     // the directory a path led to, until it is left
    be<u16> index = 0;          // where the last child was found: the next search starts there
    s32 next_var = 0;           // the child the next value is expected at
    be<u32> word;               // the name bytes, ids and parsed numbers pass through it
    // names are read here; a value's stream takes the same bytes (a path ending at its text's end reads
    // the byte after it, as the PS3 does)
    union {
        char name[0x100];
        ScratchStream value;
    };

    void read_name();
    bool parse_number(const char* s);
    void enter(const char* name);
    void apply_value(u8 tag);
    void leave();
    bool path();
    void finish();
};

void Loader::read_name() {
    if (u32(in.writing)) {
        in.vt->read(&in, name, u32(std::strlen(name)) + 1);
        return;
    }
    auto* byte = reinterpret_cast<u8*>(&word);
    for (s32 i = 0;; ++i) {
        in.vt->read(&in, byte, 1);
        name[i] = char(*byte);
        if (!*byte || i == 0xff) break;
    }
    name[0xff] = 0;
}

// "%d"; the word keeps its last value when the text is not a number
bool Loader::parse_number(const char* s) {
    int v;
    if (std::sscanf(s, "%d", &v) != 1) return false;
    word = u32(v);
    return true;
}

// 0x10
void Loader::enter(const char* n) {
    next_var = 0;
    if (skip) {
        ++skip;
        return;
    }
    if (Object* o = cursor_find_from(c, n, c->dir, s16(u16(index)), &index)) {
        cursor_set_dir(c, static_cast<Dir*>(o));
        return;
    }
    auto* d = static_cast<TemplateDir*>(c->dir.get());
    if (is_template(d) && parse_number(n)) {
        template_create(d, u16(u32(word)));
        cursor_walk(c, n, true);
        return;
    }
    skip = 1;
}

// 0x20
void Loader::apply_value(u8 tag) {
    Dir* d = c->dir;
    if (u32(in.writing)) word = bswap(u32(word));
    in.vt->read(&in, &word, 4);
    const u32 id = bswap(u32(word));
    word = id;
    const u32 kind = tag & 0xf;
    scratch_stream_take(&value, &in, kind < 8 ? kValueBytes[kind] : 0);
    if (!skip) {
        auto matches = [&](Object* o) { return u32(o->hash) == id && o->type() == kTypeVar; };
        const u16 count = u16(d->vt->count(d));
        Object* o = s32(count) > next_var ? d->vt->child(d, next_var) : nullptr;
        if (o && matches(o)) {
            var_load(static_cast<Var*>(o), &value);
            ++next_var;
        } else {
            for (u16 i = 0; i < count; ++i) {
                o = d->vt->child(d, i);
                if (matches(o)) {
                    var_load(static_cast<Var*>(o), &value);
                    next_var = i + 1;
                    break;
                }
            }
        }
    }
    scratch_stream_destruct(&value);
}

// 0x40
void Loader::leave() {
    Dir* left = c->dir;
    Dir* parent = left;
    if (skip) {
        --skip;
    } else {
        cursor_walk(c, "..", true);
        parent = c->dir;
    }
    if (entered == left) entered = nullptr;
    next_var = 0;
    drop_child(parent, left, &index);
}

// 0x80: false when the data cannot go on (result set)
bool Loader::path() {
    cursor_walk(c, "/", true);
    if (!name[1]) return true;
    for (char* at = name + 1;;) {
        char* end = at;
        while (*end && *end != '/') ++end;
        if (*end) *end = 0;
        auto* d = static_cast<TemplateDir*>(c->dir.get());
        if (dir_find(d, at, 0, nullptr)) {
            if (is_template(d)) {
                parse_number(at);
                const u16 n = u16(u32(word));
                if (template_has_instance(d, n)) {
                    template_reuse(d, n);
                    return false;
                }
                template_create(d, n);
            }
        } else {
            if (!parse_number(at) || !is_template(d)) {
                result = -1;
                return false;
            }
            const u16 n = u16(u32(word));
            if (template_has_instance(d, n)) {
                template_reuse(d, n);
                return false;
            }
            template_create(d, n);
        }
        cursor_walk(c, at, true);
        entered = c->dir;
        at = end + 1;
        if (!*at) return true;
    }
}

// the data ended inside the directory a path led to: it is dropped too
void Loader::finish() {
    if (!entered) return;
    if (Dir* parent = entered->parent) drop_child(parent, entered, &index);
}

// @gow1 001c8630
void instance_apply_blob(TemplateDir* d, u16 ref_num, void* data, s32 n) {
    TemplateInstance* inst = template_instance(d->tmpl.get(), ref_num, false);
    inst->vt->apply(inst, data, n);
}

// @gow1 001c5f70 @gow1-inline 001c7c50
s32 path_apply(const char* path, void* blob, s32 n) {
    Cursor c{};
    cursor_set_dir(&c, g_vfs.root.get());
    cursor_set_root(&c, g_vfs.root.get());
    char buf[0x100]{};
    std::strcpy(buf, path);
    cursor_walk(&c, "/", true);
    if (!buf[1]) return 1;
    for (char* at = buf + 1;;) {
        char* end = at;
        while (*end && *end != '/') ++end;
        const bool last = (*end == 0);
        if (*end) *end = 0;
        auto* d = static_cast<TemplateDir*>(c.dir.get());
        if (is_template(d)) {
            s32 num = 0;
            std::sscanf(at, "%d", &num);
            const u16 ref = u16(num);
            if (template_has_instance(d, ref)) {
                template_reuse(d, ref);
                return 0;
            }
            template_create(d, ref);
            instance_apply_blob(d, ref, blob, n);
        }
        cursor_walk(&c, at, true);
        at = end + 1;
        if (last || !*at) return 1;
    }
}

}  // namespace

s32 template_path_apply(const char* path, void* blob, s32 n) { return path_apply(path, blob, n); }

// @gow1 001c681c
s32 load(media::File* f, Cursor* c, const char*, s32 limit) {
    Loader l;
    file_stream_construct(&l.in, f);
    l.c = c;
    l.result = l.in.size;
    if (limit >= 0 && l.result < limit) {
        l.result = limit;
    } else {
        for (;;) {
            if (file_stream_at_end(&l.in)) {
                l.finish();
                break;
            }
            u8 tag;
            l.in.vt->read(&l.in, &tag, 1);
            switch (tag & 0xf0) {
            case kTokenEnter:
                l.read_name();
                l.enter(l.name);
                continue;
            case kTokenValue:
                l.apply_value(tag);
                continue;
            case kTokenLeave:
                l.leave();
                continue;
            case kTokenPath:
                l.read_name();
                l.next_var = 0;
                if (!l.path()) break;
                continue;
            default:
                continue;
            }
            break;
        }
    }
    file_stream_destruct(&l.in);
    return l.result;
}

// @gow1 001c4c08  the level data "TWK_<name>" (up to a '.') loaded as VFS values under 'dir' from the
// root; the data leaves the level registry and is freed. -1 if the level has none. The VFS cursor's
// directory is kept.
// @lib gow1 00324880 sprintf
s32 load_tweaks(const char* name, const char* dir, s32 limit) {
    Dir* saved = g_vfs.cursor->dir.get();
    char key[0x20];
    std::snprintf(key, sizeof key, "TWK_%s", name);
    char* end = key;
    while (*end && *end != '.') ++end;
    *end = 0;
    s32 result = -1;
    if (auto* data = static_cast<u8*>(engine::find_named(key))) {
        engine::level_forget(reinterpret_cast<u8*>(game::frame_tree_find_current(key)), key);
        media::MemStream s;
        media::file_construct(&s);
        s.vt = &media::g_memstream_vt;
        s.remaining = s32(u32(*reinterpret_cast<be<u32>*>(data)));
        s.cursor = data + 4;
        char path[0x200];
        std::strcpy(path, dir);
        if (path[std::strlen(path) - 1] != '/') std::strcat(path, "/");
        // (the PS3 code also copies the path to a second buffer it never reads)
        Cursor c{};
        cursor_set_dir(&c, g_vfs.root.get());
        cursor_set_root(&c, g_vfs.root.get());
        cursor_walk_all(&c, path);
        result = load(&s, &c, key, limit);
        media::file_close(&s);
        mem::free_checked(data);
        s.vt = &media::g_memstream_vt;
        media::file_destruct(&s);
    }
    cursor_set_dir(g_vfs.cursor.get(), saved);
    return result;
}

}  // namespace gowc::vfs
