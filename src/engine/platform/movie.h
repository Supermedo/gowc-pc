// SuperMedo God of War Collection PC - the movie player's state, both games (src/engine/platform/movie.cpp; GOW2's
// start and frame hook: src/gow2/platform/movie2.cpp). GOW1 0x6d0cd0 (0x790 bytes), GOW2 0x822958 (0x7a8 bytes).
// GOW2 puts the global object's movie list (8 bytes before the stage) in, and orders the tail differently: the
// next movie's name, the file flags and the three flags before the decoder's type, then the clock.
#pragma once
#include "gowc/game.h"
#include "gowc/types.h"
#include "gow1/platform/media.h"
#include "sdk/ps3_api.h"

namespace gowc::mem { struct Heap; }

namespace gowc::media {

// one access unit in the decoder's ring
struct MovieAu {
    be<u32> addr;   // 0x00 in the ring
    be<u32> size;   // 0x04
    be<u32> end;    // 0x08 its end's offset in the ring (the ring is free up to here once it is taken)
};

// GOW2: an entry of the global object's movie list (game_level_system_init2 hands it over): a movie by its name
// hash, how its subtitles show (mode, +4) and whether +0x6f4 becomes 3 (+7 zero)
struct MovieListEntry2 {
    be<u32> hash;   // 0x00 engine::name_hash(name, 0)
    u8 mode;        // 0x04 0: no subtitles, 1: subtitles without the language's value, 2: with it
    u8 _05[2];
    u8 flag;        // 0x07 0: +0x6f4 = 3
};

// the movie player's state (offsets GOW1 / GOW2)
struct MoviePlayer {
    be<u32> aus_done;              // 0x000 access units the decoder took
    be<u32> ring_free_end;         // 0x004 the ring may be written up to here (1 MB at start)
    MovieAu aus[128];              // 0x008 by unit number % 128
    be<u32> pictures_out;          // 0x608 pictures the decoder made
    u8 seq_done;                   // 0x60c the decoder finished the sequence
    u8 _60d[3];
    be<s32> error;                 // 0x610 the decoder's last error message
#if GOWC_GAME == 2
    bep<MovieListEntry2> list;     //  -    / 0x614 the global object's movie list
    be<u32> list_count;            //  -    / 0x618
#endif
    be<s32> stage;                 // 0x614 / 0x61c 0 none, 1..10 starting, 11 playing
    be<u32> read_total;            // 0x618 / 0x620 bytes of the file read
    u8 skippable;                  // 0x61c / 0x624 a button may end the movie
    u8 skip_requested;             // 0x61d / 0x625 it ended by triangle
    u8 _61e[2];
    File file;                     // 0x620 / 0x628 the .m2v
    u8 read_pending;               // 0x638 / 0x640 a read is in flight
    u8 _639[3];
    be<u32> read_size;             // 0x63c / 0x644 the read's size
    be<u32> buf_fill;              // 0x640 / 0x648 bytes in the read buffer
    be<u32> file_size;             // 0x644 / 0x64c
    be<u32> parse_pos;             // 0x648 / 0x650 the split's position in the read buffer
    bep<u8> buf;                   // 0x64c / 0x654 the read buffer (4 MB)
    be<u32> ring_pos;              // 0x650 / 0x658 where the next unit goes in the ring
    bep<u8> ring;                  // 0x654 / 0x65c the decoder's ring (1 MB)
    be<u32> au_count;              // 0x658 / 0x660 units handed to the decoder
    be<u32> vdec;                  // 0x65c / 0x664 the decoder
    be<u32> consumed;              // 0x660 / 0x668 bytes of the file split into units
    char name[0x80];               // 0x664 / 0x66c the movie's name without extension
    be<u32> _6e4;                  // 0x6e4 / 0x6ec 3 while playing
    be<u32> _6e8;                  // 0x6e8 / 0x6f0
    be<u32> _6ec;                  // 0x6ec / 0x6f4 GOW2: 2, 3 for a listed movie whose +7 is 0
    be<u32> _6f0;                  // 0x6f0 / 0x6f8 1
    u8 _6f4[0x08];                 // 0x6f4 / 0x6fc
    be<u32> _6fc;                  // 0x6fc / 0x704 GOW2: the subtitles (1 off, 2 on)
    be<u32> _700;                  // 0x700 / 0x708 GOW2: the language's subtitle value (0x56b8b8) or 0
    bep<mem::Heap> heap;           // 0x704 / 0x70c the caller's heap (kept only)
    be<u32> go;                    // 0x708 / 0x710 movie_play was called: the sound groups fade, stage 11
    be<u32> fade_groups;           // 0x70c / 0x714 the sound groups faded out while it plays
    u8 run_now;                    // 0x710 / 0x718 play the whole movie inside the hook call
    u8 _711[3];
    be<u32> sound;                 // 0x714 / 0x71c the sound stream (0: none)
    bep<u8> buf_block;             // 0x718 / 0x720 the read buffer's allocation
    bep<u8> vdec_mem;              // 0x71c / 0x724 the decoder's memory
    bep<u8> ring_block;            // 0x720 / 0x728 the ring's allocation
#if GOWC_GAME == 1
    u8 no_video;                   // 0x724 (never set here)
    u8 no_sound;                   // 0x725 "bonus20" has no .wav
    u8 _726[2];
    ps3::CellVdecAttr attr;        // 0x728
    ps3::CellVdecTypeEx type;      // 0x738
    be<u32> _744;
    be<u64> start_time;            // 0x748 the timebase when playing started
    be<u32> shown;                 // 0x750 pictures drawn
    be<u32> last_wanted;           // 0x754
    be<u32> wanted;                // 0x758 the picture the clock is at
    be<f32> sound_time;            // 0x75c the stream's play time (s)
    be<f32> time;                  // 0x760 the movie's time (s)
    be<f32> fps;                   // 0x764 from the picture's frame rate code
    u8 color_set;                  // 0x768
    u8 _769[7];
    be<f32> color[4];              // 0x770 the frame's colour (white)
    u8 narrow;                     // 0x780 legacy flag; movie presentation now follows the MPEG display aspect
    u8 _781[3];
    be<u32> open_flags;            // 0x784 kFileMovie (| 0x80 for widescreen)
    ps3::CellVdecMpeg2SpecificInfo mpeg2;   // 0x788 640 x 480 at most
#else
    be<u32> _72c;                  // 0x72c
    char next_name[0x10];          // 0x730 a movie started when this one ends (nothing in GOW2 sets it)
    be<u32> open_flags;            // 0x740 kFileMovie (| 0x80 for widescreen)
    u8 no_video;                   // 0x744 (never set)
    u8 narrow;                     // 0x745 legacy flag; movie presentation now follows the MPEG display aspect
    u8 no_sound;                   // 0x746 (never set)
    u8 _747;
    ps3::CellVdecTypeEx type;      // 0x748
    ps3::CellVdecMpeg2SpecificInfo mpeg2;   // 0x754 640 x 448 at most
    ps3::CellVdecAttr attr;        // 0x75c
    be<u32> wanted;                // 0x76c the picture the clock is at
    be<u32> last_wanted;           // 0x770
    be<f32> sound_time;            // 0x774 the stream's play time (s)
    be<f32> time;                  // 0x778 the movie's time (s)
    be<f32> fps;                   // 0x77c from the picture's frame rate code
    be<u32> shown;                 // 0x780 pictures drawn
    be<u32> _784;
    be<u64> start_time;            // 0x788 the timebase when playing started
    u8 color_set;                  // 0x790
    u8 _791[7];
    be<f32> color[4];              // 0x798 the frame's colour (white)
#endif
};
GOWC_OFFSET(MoviePlayer, pictures_out, 0x608);
GOWC_OFFSET(MoviePlayer, stage, GOWC_PICK(0x614, 0x61c));
GOWC_OFFSET(MoviePlayer, file, GOWC_PICK(0x620, 0x628));
GOWC_OFFSET(MoviePlayer, name, GOWC_PICK(0x664, 0x66c));
GOWC_OFFSET(MoviePlayer, heap, GOWC_PICK(0x704, 0x70c));
GOWC_OFFSET(MoviePlayer, ring_block, GOWC_PICK(0x720, 0x728));
GOWC_OFFSET(MoviePlayer, attr, GOWC_PICK(0x728, 0x75c));
GOWC_OFFSET(MoviePlayer, type, GOWC_PICK(0x738, 0x748));
GOWC_OFFSET(MoviePlayer, start_time, GOWC_PICK(0x748, 0x788));
GOWC_OFFSET(MoviePlayer, shown, GOWC_PICK(0x750, 0x780));
GOWC_OFFSET(MoviePlayer, color, GOWC_PICK(0x770, 0x798));
GOWC_OFFSET(MoviePlayer, open_flags, GOWC_PICK(0x784, 0x740));
GOWC_OFFSET(MoviePlayer, mpeg2, GOWC_PICK(0x788, 0x754));
GOWC_SIZE(MoviePlayer, GOWC_PICK(0x790, 0x7a8));

extern MoviePlayer g_movie;

u32 movie_vdec_message(u32 handle, u32 type, s32 data, void* arg);   // the decoder's callback
void movie_read();    // the file's reading
void movie_split();   // the read data cut into access units
#if GOWC_GAME == 2
void movie_start2(const char* name, u32 heap, u32 groups, u32 widescreen, u32 unused);   // 0x2bfb50 (movie2.cpp)
void movie_frame2();   // 0x2bfeec the frame end hook while a movie is on
#endif

}  // namespace gowc::media

namespace gowc::render { struct Texture; }
namespace gowc::media {
render::Texture* movie_texture_create(s32 width, s32 height);   // 0x21f8f8 / 0x1812f0
void movie_fit_quad(be<f32>* corners, u16 width, u16 height, u8 aspect_ratio_information);
bool movie_cross_skip_hold(u32 held, u32 previous, u32 stale, u64 now, u64& hold_started, u64& prompt_expires);
void movie_draw_skip_hint(u64 prompt_expires);
}
