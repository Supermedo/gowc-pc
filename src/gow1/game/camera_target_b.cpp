// SuperMedo God of War Collection PC - decompiled GOW1: next to camera_target.cpp, the
// used camera target that follows a given object at a given joint (nothing in GOW1 calls it).
#include "gow1/game/camera_target.h"

extern "C" gowc::bep<void> g_0053a6b4;   // the object handle table (level_loader.cpp)

namespace gowc::game {

// @gow1 0005d8f8  the first used target whose handle still names `obj` (a stale handle: object 0) and whose
// joint is `joint`; null if none
CamTarget* cam_target_find(u32 obj, s32 joint) {
    const u32 table = addr_of(g_0053a6b4.get());
    for (CamTarget& t : g_cam_targets.slots) {
        if (t.used == 0) continue;
        u32 o = 0;
        const u32 h = t.handle;
        const u32 e = table + 8 + (h & 0x1ff) * 12;
        if (u32(*ptr<be<u32>>(e)) == h) o = *ptr<be<u32>>(e + 4);
        if (o == obj && s32(t.joint) == joint) return &t;
    }
    return nullptr;
}

}  // namespace gowc::game
