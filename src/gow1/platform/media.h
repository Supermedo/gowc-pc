// SuperMedo God of War Collection PC - decompiled GOW1: Bluepoint's media layer on top of FIOS
// (0x1be778-0x1c0058, globals at 0x6d0730 / 0x52b62c).
//
// At boot (main -> media_init 0x1be98c) the media type is chosen from argv: 0 cdrom ("cdrom..." argv[0]),
// 1 host (any other argv[0]), 2 path mode (argc 0: the path comes from the boot arguments). The path builder
// (0x1be7a4) turns game paths into "cdrom0:\PATH;1", "host0:path" or "<root>path" names (PS2 heritage; FIOS
// paths are used as they are). media_fios_init (0x1bfb34, through 0x1c0024) then builds the FIOS stack
// ps3media("/dev_bdvd/PS3_GAME/USRDIR/GOW1/exec/") -> dearchiver(".psarc", the EDGE zlib decompressor) ->
// scheduler, makes it the default scheduler and opens "/gow1.psarc" (which mounts the archive).
//
// File (vtable 0x4d68d8) is the game's asynchronous file object: open (wad/movie by name or by path), poll,
// read in pieces, close. MemStream (vtable 0x4d68b8) reads/writes a memory block through the same interface.
#pragma once
#include "gowc/types.h"
#include "sdk/fios/fios.h"

namespace gowc::mem { struct Heap; }

namespace gowc::media {

// ---- file object (vtable 0x4d68d8)
struct File;
struct FileVt {
    void (*dtor)(File* self);                             // 0x00 0x1bf24c
    void (*destroy)(File* self);                          // 0x04 0x1bf20c (dtor + free)
    void (*close)(File* self);                            // 0x08 0x1bf168
    u32 (*read)(File* self, void* buf, u32 size);         // 0x0c 0x1bf7a0
    bool (*poll)(File* self);                             // 0x10 0x1bf6dc
    s32 (*write)(File* self, const void* buf, s32 size);  // 0x14 the memory stream's (0 in the file's table)
};

// File::flags
enum : u32 {
    kFileWad = 0x10,          // name is a wad: "/wad/<name>.wad_ps3"
    kFileMovie = 0x20,        // name is a movie: "/_movies/<name>.m2v"
    kFileSync = 0x200,        // wait for the open / every read
    kFileReading = 0x4000,    // an asynchronous read is in flight
    kFileOpened = 0x10000,    // the open completed, size is valid
    kFileFailed = 0x20000,    // the open failed (file not found)
};

struct File {
    bep<const FileVt> vt;                 // 0x00
    bep<fios::filehandle> fh;             // 0x04
    bep<fios::op> op;                     // 0x08 the open/read in flight
    be<u32> flags;                        // 0x0c
    be<s32> size;                         // 0x10 file size once opened (-1 before)
    be<u32> pos;                          // 0x14 bytes requested so far
};
GOWC_SIZE(File, 0x18);
extern const FileVt g_file_vt;            // 0x4d68d8

void file_construct(File* f);                                   // 0x1beb6c (copy 0x1beb90)
void file_destruct(File* f);                                    // 0x1bf25c (copy 0x1bf24c)
void file_destroy(File* f);                                     // 0x1bf20c
void file_close(File* f);                                       // 0x1bf168
bool file_open_asset(File* f, const char* name, u32 flags);     // 0x1bf44c wad / movie by name
bool file_open(File* f, const char* path, u32 flags);           // 0x1bf59c
bool file_poll_open(File* f);                                   // 0x1bf330 true once the open finished
bool file_poll_read(File* f);                                   // 0x1bf6dc true when no read is pending
u32 file_read(File* f, void* buf, u32 size);                    // 0x1bf7a0
// the snd_stream FileIo (0x5316ac) slots 2 / 4 / 5 / 7 (fd: the FIOS file handle)
s32 stream_file_open(const char* name, s32* fd, s32 mode, s32 flags, u32 user);                 // 0x1bf8fc
s64 stream_file_seek(u32 fd, s64 offset, s32 whence, u32 user);                                  // 0x1bf2d4
s32 stream_file_read(u32 fd, void* buf, s32 size, s32* got, s32 ms, s32 b, u32 user);            // 0x1beee8
s32 stream_file_close(u32 fd, u32 user);                                                          // 0x1bf26c

// ---- memory stream (vtable 0x4d68b8): File's interface over a memory block
struct MemStream : File {
    be<s32> remaining;                    // 0x18
    bep<u8> cursor;                       // 0x1c
};
GOWC_SIZE(MemStream, 0x20);
s32 memstream_read(MemStream* s, void* buf, u32 size);          // 0x1bec60
bool memstream_at_end(MemStream* s);                            // 0x1becd8
s32 memstream_write(MemStream* s, const void* buf, s32 size);   // 0x1becf8
void memstream_destruct(MemStream* s);                          // 0x393958
void memstream_destroy(MemStream* s);                           // 0x393918
extern const FileVt g_memstream_vt;       // 0x4d68b8

// ---- media state (0x6d0730): the game's fios::allocator subclass (vtable 0x4d69b0) holding the FIOS stack
struct MediaState {
    bep<const fios::AllocatorVt> vt;      // 0x00
    bep<fios::ps3media> ps3media;         // 0x04
    be<u32> _08;
    bep<fios::decompressor> decompressor; // 0x0c the EDGE zlib decompressor
    bep<fios::dearchiver> dearchiver;     // 0x10
    bep<fios::scheduler> scheduler;       // 0x14
    bep<fios::filehandle> psarc;          // 0x18 "/gow1.psarc"
};
GOWC_SIZE(MediaState, 0x1c);
extern MediaState g_media;                // 0x6d0730
extern be<s32> g_media_type;              // 0x52b62c 0 cdrom, 1 host, 2 path mode

s32 media_type();                                               // 0x1be778
const char* media_build_path(const char* name, char* out, s32 type);   // 0x1be7a4 (out 0: static buffer, type -1: current)
const char* media_path(const char* name);                       // 0x1be980
s32 media_init(s32 argc, char** argv, void* boot_args);         // 0x1be98c
void path_to_lower(char* s);                                    // 0x1beac8
const char* media_root();                                       // 0x1beabc
const char* data_root();                                        // 0x10694c
void set_data_root(const char* path);                           // 0x106a10
void media_fios_init();                                         // 0x1c0024 (0x1bfb34 on g_media)
void media_fios_term(MediaState* m);                            // 0x1bf9bc
void media_fatal_error(u32 arg);                                // 0x1bf028 disc error: wait for the system to quit
bool media_file_exists(const char* path);                       // 0x1bf094
s32 media_open_sync(const char* path, bep<fios::filehandle>* fh);   // 0x1bf8fc 0 or -2
s32 media_close_sync(fios::filehandle* fh);                     // 0x1bf26c 0 or -5
s32 media_seek(fios::filehandle* fh, s64 offset, u8 whence);    // 0x1bf2d4 0 or -3
s32 media_read_sync(fios::filehandle* fh, void* buf, u32 size, be<u32>* nread);   // 0x1beee8 0 or -4

// the movie player (0x6d0cd0, movie.cpp; these three in media_file.cpp)
struct MoviePlayer;
extern MoviePlayer g_movie;       // 0x6d0cd0
void movie_start(const char* name, mem::Heap* heap, u32 groups, u32 widescreen);   // 0x1d33c4
void movie_play(u8 run_now);      // 0x1d2828
void movie_stop();                // 0x1d28b0
void movie_frame();               // 0x1d2a04 the frame end hook while a movie is on
f32 movie_sound_time();           // 0x1d2884
u32 movie_reading();              // 0x1d2340 1: stage 10 and the file is being read
u32 movie_idle();                 // 0x1d2370 1: no movie plays
void movie_set_skippable(u8 on);  // 0x1d2394
u8 movie_take_skip();             // 0x1d23a0 the skip request (read and cleared)

u32 pad_code_entered(void* pad, u32 code);   // 0x1c06a0 (pad_state.cpp)

}  // namespace gowc::media
