// SuperMedo God of War Collection PC - decompiled GOW1: AsyncLoad destructor pair + sibling.
#include "gow1/assets/async_load.h"

#include "gow1/mem/heap.h"
#include "gow1/render/shared_count.h"
#include "sdk/ps3_api.h"

namespace gowc::xml { struct StdString; }
namespace gowc::xpath {
struct NamedStringObj; struct SharedBlockWords; struct XPathStreamFlags;
void named_string_destruct(NamedStringObj* self);   // 0x3140bc / 0x3142c0
}  // namespace gowc::xpath

namespace gowc::assets {

// Close the fd if open, then named-string base dtor.
// @gow1 002c6de4 @gow2 001ebbe4 @gow1 002c6f04 @gow2 001ebd04
void async_load_destruct(AsyncLoad* self) {
    self->vt = &g_async_load_vt;
    if (s32(self->fd) >= 0) {
        cellFsClose(self->fd);
        self->fd = -1;
    }
    xpath::named_string_destruct(reinterpret_cast<xpath::NamedStringObj*>(self));   // releases shared + string
}

// @gow1 002c6cb8 @gow2 001ebab8
void async_load_destroy(AsyncLoad* self) {
    async_load_destruct(self);
    mem::free_checked(self);
}

}  // namespace gowc::assets
