// SuperMedo God of War Collection PC - decompiled GOW1: AsyncLoad construct (derived over the
// named-string base at 0x3143bc) and its vtable skeleton.
#include "gow1/assets/async_load.h"

#include <cstring>

namespace gowc::xml { struct StdString; }
namespace gowc::xpath {
struct NamedStringObj; struct SharedBlockWords; struct XPathStreamFlags;
void named_string_construct(NamedStringObj* self, const xml::StdString* src, u32 field_34,
                            const SharedBlockWords* block, u32 field_30);   // 0x3143bc
}  // namespace gowc::xpath


namespace gowc::assets {

s32 async_load_size_hint(AsyncLoad* self);
void async_load_destruct(AsyncLoad* self);
void async_load_destroy(AsyncLoad* self);
void async_load_complete(AsyncLoad* self);

// @gow1 004d99b8 @gow2 00514658
const AsyncLoadVt g_async_load_vt = {
    async_load_destruct,
    async_load_destroy,
    async_load_start,
    async_load_size_hint,
    async_load_complete,
};

// @gow1 002c82a8 @gow2 001ed0a8 @gow1 002c7f24 @gow2 001ecd24
void async_load_construct(AsyncLoad* self, const game::StdString* name, u32 field_34,
                          const AsyncLoadSharedWords* block, u32 field_30) {
    xpath::named_string_construct(reinterpret_cast<xpath::NamedStringObj*>(self),
                                  reinterpret_cast<const xml::StdString*>(name), field_34,
                                  reinterpret_cast<const xpath::SharedBlockWords*>(block), field_30);
    self->vt = &g_async_load_vt;
    self->build_done = 0;
    self->data.construct();
    self->buffer_size = 0;
    self->aio_id = -1;
    self->fd = -1;
}

// size_hint: buffer_size when flag bit4 is set, else 0.
// @gow1 002c6a68 @gow2 001eb868
s32 async_load_size_hint(AsyncLoad* self) {
    if (((u32(self->flags) >> 4) & 1) == 0) return 0;
    return s32(u32(self->buffer_size));
}

// The cellFsAioRead callback: the request (the aio's user_data, low word) has its bytes.
// @gow1 002c6a58 @gow2 001eb858
void async_load_read_done(CellFsAio* aio, s32 /*err*/, s32 /*id*/, u64 /*size*/) {
    ptr<AsyncLoad>(u32(u64(aio->user_data)))->build_done = 1;
}

}  // namespace gowc::assets
