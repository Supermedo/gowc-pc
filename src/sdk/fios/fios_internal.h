// SuperMedo God of War Collection PC - FIOS replacement: declarations shared by the FIOS sources only.
#pragma once
#include "sdk/fios/fios.h"

namespace gowc::fios {

// What a media layer is asked to do. The scheduler fills it from an op and copies the results back.
enum : u32 { kMediaOpen = 1, kMediaClose, kMediaRead, kMediaStat };
struct MediaRequest {
    u32 kind = 0;
    const char* path = nullptr;   // open/stat: canonical path
    u32 flags = 0;                // open flags
    s32 fd = -1;                  // the lowest media's handle (in for close/read, out for open)
    u32 archive = 0;              // dearchiver: archive id of a member file (0: not a member)
    u32 entry = 0;
    void* buf = nullptr;          // read
    s64 offset = 0;
    s64 size = 0;
    // results
    s32 err = kErrOk;
    s64 transferred = 0;          // read
    s64 file_size = 0;            // open/stat
    bool is_dir = false;          // stat
};

inline void media_execute(media* m, MediaRequest* r) { m->vt->execute(m, r); }

constexpr u32 kMagicFios = 0x46494f53;   // 'FIOS'
constexpr u32 kMagicObj = 0x6f626a20;    // 'obj '
constexpr u32 kMagicFh = 0x66682020;     // 'fh  '
constexpr u32 kMagicMedia = 0x6d646961;  // 'mdia'

// core.cpp
bool initialized();
const fios_parameters_t& params();
u32 path_buffer_size();                                    // per op / filehandle (max_path)
void* alloc_with(allocator* a, u32 size, u32 flags);
void free_with(allocator* a, void* p, u32 flags);
bool canonical_path(const char* in, char out[0x100]);      // 0x249454
s32 map_cellfs_error(s32 cellfs_err);                      // 0x255724
void debug_print(const char* fmt, ...);                    // 0x2590c4
void media_base_construct(media* m, const MediaVt* vt, u32 magic2, media* lower);
void media_base_destruct(media* m);
bool media_valid(const media* m);

// psarc.cpp
void md5(const void* data, u32 size, u8 out[16]);

}  // namespace gowc::fios
