// SuperMedo God of War Collection PC - decompiled GOW1 (P23): the media layer's path functions. The media
// type picks how game paths are named (see media.h); media_init chooses it from argv at boot.
#include <cstdio>
#include <cstring>

#include "gowc/game.h"
#include "gow1/platform/media.h"
#include "sdk/libc.h"

namespace gowc::media {

be<s32> g_media_type{-1};                      // @gow1 0052b62c @gow2 0056ba5c
static char g_path_buffer[0x200];              // @gow1 006d04b0 media_build_path's default output
static char g_root[0x80];                      // @gow1 006d06b0 path mode root (from the boot arguments)
static const char* g_fios_root = GOWC_PICK("/dev_bdvd/PS3_GAME/USRDIR/GOW1/exec/", "/dev_bdvd/PS3_GAME/USRDIR/GOW2/exec/");   // @gow1 004d08d8

// the boot arguments main hands over (never set in this build): +4 the path-mode root, "root,..."
struct BootArgs {
    be<u32> _00;
    bep<const char> root;
};

// @gow1 001be778 @gow2 002b31cc
s32 media_type() { return g_media_type; }

// @gow1 001be7a4 @gow2 002b31f8
const char* media_build_path(const char* name, char* out, s32 type) {
    if (type == -1) type = g_media_type;
    if (!out) out = g_path_buffer;
    if (sdk::strnicmp(name, "host0:", 6) == 0) {
        std::strcpy(out, name);
    } else if (type == 0) {   // cdrom: ISO 9660 style, upper case with backslashes
        char tmp[0x200];
        std::strcpy(tmp, name);
        for (char* p = tmp; *p; ++p) {
            if (*p == '/') *p = '\\';
            else if (static_cast<u8>(*p - 'a') <= 25) *p = char(*p - 0x20);
        }
        std::sprintf(out, "cdrom0:\\%s;1", tmp);
    } else if (type == 1) {
        std::sprintf(out, "host0:%s", name);
#if GOWC_GAME == 1   // GOW2 (0x2b31f8) has no path mode: types 2 and -2 leave out as it is
    } else if (type == 2) {
        std::sprintf(out, "%s%s", g_root, name);
    } else if (type == -2) {
        std::strcpy(out, name);
#endif
    }
    return out;
}

// @gow1 001be980 @gow2 002b33dc
const char* media_path(const char* name) { return media_build_path(name, nullptr, -1); }

// @gow1 001be98c
s32 media_init(s32 argc, char** argv, void* boot_args) {
    g_root[0] = 0;
    if (argc == 0) {
        g_media_type = 2;
        std::strncpy(g_root, static_cast<BootArgs*>(boot_args)->root.get(), 0x7f);
        g_root[0x7f] = 0;
        if (char* comma = std::strchr(g_root, ',')) comma[1] = 0;
    } else {
        g_media_type = std::strncmp(argv[0], "cdrom", 5) == 0 ? 0 : 1;
    }
    return g_media_type;
}

// @gow1 001beabc @gow2 00393f3c @gow2 002b3480
const char* media_root() { return g_fios_root; }

// @gow1 001beac8 @gow2 002b348c
void path_to_lower(char* s) {
    for (; *s; ++s)
        if (*s >= 'A' && *s <= 'Z') *s = char(*s + 0x20);
}

// a word kept next to the path buffer (0x6d04a8): its getter and setter (unused in this build)
static be<s32> g_media_word;   // @gow1 006d04a8 @gow2 008224a0
// @gow1 001be788 @gow2 002b31dc
s32 media_word() { return g_media_word; }
// @gow1 001be798 @gow2 002b31ec
void media_set_word(s32 v) { g_media_word = v; }

}  // namespace gowc::media
