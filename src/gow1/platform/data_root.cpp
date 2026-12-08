// SuperMedo God of War Collection PC - decompiled GOW1: the game-data root ("<media root>../bp", set by the
// engine init; "/app_home/bp" until then). The asset manager mounts it for asynchronous reads.
#include <cstring>

#include "gow1/platform/media.h"

namespace gowc::media {

// 0xff in the first byte: not set yet
u8 g_data_root[0x104] = {0xff};   // @gow1 0052ae10 @gow2 0056b290

// @gow1 0010694c @gow2 001e7764
const char* data_root() {
    char* r = reinterpret_cast<char*>(g_data_root);
    if (g_data_root[0] == 0xff) std::memcpy(r, "/app_home/bp", 13);
    return r;
}

// @gow1 00106a10 @gow2 001e7828
void set_data_root(const char* path) { std::strcpy(reinterpret_cast<char*>(g_data_root), path); }

}  // namespace gowc::media
