// SuperMedo God of War Collection PC - decompiled GOW1: the VFS, the engine's tree of named objects
// ("/System/Sound", "/System/Flash", "/Debug", "VFS/Game"): directories holding variables and other nodes,
// walked with a cursor like a file system. Names are kept as hashes (h = h*127 + c; case-folded for
// directories). Everything lives in a 5 MB "VFS" heap, in pools by size class.
#pragma once
#include "gowc/types.h"
#include "gow1/mem/heap.h"

namespace gowc::media { struct File; }

namespace gowc::vfs {

// object types (flags bits 27..30)
enum : u32 { kTypeVar = 4, kTypeDir = 3, kTypeDir5 = 5, kTypeGroup = 6 };

struct Object;
struct Dir;
struct ObjectVt {
    void (*dtor)(Object* self);                        // 0x00
    void (*destroy)(Object* self);                     // 0x04
    void (*set_name)(Object* self, const char* name);  // 0x08
    void (*set_hash)(Object* self, u32 hash);          // 0x0c
    // directories
    void (*remove_at)(Dir* self, s32 i);               // 0x10 (and destroy the child)
    s16 (*remove)(Dir* self, Object* child);           // 0x14
    void (*open)(Dir* self);                           // 0x18
    Object* (*child)(Dir* self, s32 i);                // 0x1c
    s16 (*count)(Dir* self);                           // 0x20
    void (*erase_at)(Dir* self, s32 i);                // 0x24 (marks the path dirty)
    void (*erase_at_quiet)(Dir* self, s32 i);          // 0x28
};

struct Object {
    bep<const ObjectVt> vt;   // 0x00
    be<u32> hash;             // 0x04 the name's hash (-1 without a name)
    bep<Dir> parent;          // 0x08
    be<u32> flags;            // 0x0c bit 31: constructed; bits 27..30 the type
    u32 type() const { return (u32(flags) >> 27) & 0xf; }
};
static_assert(sizeof(Object) == 0x10);

// a singly linked list of objects (8-byte nodes)
struct ListNode {
    bep<ListNode> next;
    bep<Object> value;
};

struct Dir : Object {
    bep<bep<ListNode>> owner;   // 0x10 the registration list it was created under
    bep<bep<Object>> children;  // 0x14 from the child pools (4, 8, 16 ... 650 entries)
    be<u32> dirty;              // 0x18 bit 0: changed
    be<s16> _1c;                // 0x1c -1
    be<s16> cursor;             // 0x1e the remembered child (-1 none)
    be<u16> child_count;        // 0x20
    be<u16> capacity;           // 0x22
};
static_assert(sizeof(Dir) == 0x24);

// where a walk is: the current child, its directory and the root
struct Cursor {
    bep<Object> current;   // 0x00
    bep<Dir> dir;          // 0x04
    bep<Dir> root;         // 0x08
};
static_assert(sizeof(Cursor) == 0xc);

// the VFS state at 0x6d0924
struct State {
    bep<mem::Pool> pools[12];   // 0x00 by size class (12 .. 53100 bytes), made on first use
    bep<mem::Heap> heap;        // 0x30 "VFS"
    bep<Cursor> cursor;         // 0x34
    bep<ListNode> owner;        // 0x38 the list new directories register on (null: none)
    bep<Dir> root;              // 0x3c
};
static_assert(sizeof(State) == 0x40);
extern State g_vfs;
extern be<u32> g_vfs_loading;   // 0x6d0964

u32 name_hash(const char* s, u32 h);          // 0x1b6928
u32 name_hash_nocase(const char* s, u32 h);   // 0x1b695c

void object_set_name(Object* o, const char* name);   // 0x1c757c
void object_set_hash(Object* o, u32 hash);          // 0x1c755c
mem::Pool* pool_for(u32 size);                // 0x1c42ec
void list_push(bep<ListNode>* list, Object* o);   // 0x1c5154
void object_construct(Object* o, const char* name, u32 type);   // 0x1c74d4
void dir_construct(Dir* d, Dir* parent, const char* name, u32 type);
void object_construct_hashed(Object* o, u32 hash, u32 type);   // 0x1c754c / 0x1c74e4
extern const ObjectVt g_object_vt;   // 0x4d6dc0
extern const ObjectVt g_dir_vt;      // 0x4d6d70
void dir_open(Dir* d);               // 0x34d024 nothing
Object* dir_child(Dir* d, s32 i);    // 0x34d028
s16 dir_count(Dir* d);               // 0x34d040
void dir_add(Dir* d, Object* child);          // 0x1c61a8
void mark_dirty(Dir* d);                      // 0x396850 the directory and its parents
void list_remove(bep<ListNode>* list, Object* o);   // 0x1c5060
void object_destruct(Object* o);              // 0x1c7460
s16 dir_index_of(Dir* d, Object* child);      // 0x1c557c
void dir_erase_at(Dir* d, s32 i);             // 0x1c66ac
void dir_remove_at(Dir* d, s32 i);            // 0x1c53f8
s16 dir_remove(Dir* d, Object* child);        // 0x1c5688
void dir_clear(Dir* d);                       // 0x1c54cc
void dir_erase_quiet(Dir* d, s32 i);          // 0x1c5b8c
void dir_free_children(Dir* d);               // 0x1c57ac
void dir_destruct(Object* o);                 // 0x3966f0
void dir_destroy(Object* o);                  // 0x39694c
Object* dir_find(Dir* d, const char* name, s16 start, be<u16>* index);   // 0x1c58f0
Dir* dir_create(Dir* parent, const char* name);          // 0x1c65d4 type 3
Dir* group_create(Dir* parent, const char* name);        // 0x1c6744 type 6

void cursor_set_dir(Cursor* c, Dir* d);       // 0x1c7628
void cursor_set_root(Cursor* c, Dir* d);      // 0x1c77ac
const char* cursor_walk(Cursor* c, const char* path, bool last);   // 0x1c7b18
const char* cursor_walk_all(Cursor* c, const char* path);           // 0x1c7c50 last = true
void cursor_enter(Cursor* c, const char* name);                     // 0x1c7ad4
Dir* cursor_make_dir(Cursor* c, const char* path);                  // 0x1c8124
Dir* cursor_make_group(Cursor* c, const char* path);                // 0x1c804c

Object* cursor_find(Cursor* c, const char* path);   // 0x1c7e48
Object* find(const char* path);     // 0x1c4448
Dir* make_dir(const char* path);     // 0x1c4644
Dir* make_group(const char* path);   // 0x1c4610
void change_dir(const char* path);   // 0x1c4418

void init();   // 0x1c4678
void frame_add_instance(ListNode* frame, void* tmpl, void* instance);   // 0x1c50f0
void frame_release(ListNode* frame);                                   // 0x1c4f58

const char* path_element(char* out, const char* path);   // 0x1c795c
// the object at 'path' from 'from' ('/' first: from the cursor's root), each element searched from 'start'
Object* cursor_find_from(Cursor* c, const char* path, Object* from, s16 start, be<u16>* index);   // 0x1c79c0

// ---- byte streams the VFS data loader reads through (base vtable 0x4d7bc0: read and peek pure)
struct Stream;
struct StreamVt {
    void (*dtor)(Stream* self);                       // 0x00
    void (*destroy)(Stream* self);                    // 0x04
    void (*read)(Stream* self, void* out, u32 n);     // 0x08
    u8 (*peek)(Stream* self);                         // 0x0c
};
struct Stream {
    bep<const StreamVt> vt;   // 0x00
    be<u32> writing;          // 0x04 set: the stream is written (read then sends what the caller holds)
};
static_assert(sizeof(Stream) == 8);
extern const StreamVt g_stream_vt;   // 0x4d7bc0
void stream_destruct(Stream* s);     // 0x1e7f00 / 0x1e7f0c

// a media File read through the one 0x1000-byte buffer at 0x6d2148 (vtable 0x4d7ba8); an optional header
// {0x98badcfe, size (little-endian)} gives the data's size
struct FileStream : Stream {
    be<s32> size;              // 0x08 from the header (0: none)
    be<s32> pos;               // 0x0c in the buffer
    be<s32> count;             // 0x10 bytes in the buffer
    bep<media::File> file;     // 0x14
    bep<u8> buf;               // 0x18
};
static_assert(sizeof(FileStream) == 0x1c);
extern const StreamVt g_file_stream_vt;   // 0x4d7ba8
void file_stream_construct(FileStream* s, media::File* f);   // 0x1e8140
void file_stream_destruct(FileStream* s);                    // 0x3a6e80
bool file_stream_at_end(const FileStream* s);                // 0x1e7e88

// a value's bytes, held in the memory scratch block (vtable 0x4d6da8)
struct ScratchStream : Stream {
    be<u16> pos;               // 0x08
    be<u16> size;              // 0x0a
    bep<u8> data;              // 0x0c
};
static_assert(sizeof(ScratchStream) == 0x10);
extern const StreamVt g_scratch_stream_vt;   // 0x4d6da8
void scratch_stream_destruct(ScratchStream* s);   // 0x39680c gives its bytes back

// VFS data (directories entered and left, variables' values) applied under the cursor: the data's size,
// or -1 for a path it cannot follow
s32 load(media::File* f, Cursor* c, const char* name, s32 limit);   // 0x1c681c
s32 load_tweaks(const char* name, const char* dir, s32 limit);      // 0x1c4c08 "TWK_<name>" into dir

}  // namespace gowc::vfs
