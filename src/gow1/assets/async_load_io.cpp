// SuperMedo God of War Collection PC - decompiled GOW1: AsyncLoad::complete (vtable slot 4).
#include "gow1/assets/async_load.h"
#include "gow1/assets/asset_manager.h"
#include "gow1/assets/embedded_asset.h"

#include "gow1/platform/sysutil_manager.h"
#include "sdk/libc.h"
#include "sdk/ps3_api.h"

namespace gowc::assets {
struct AssetObject;
}

namespace gowc::render {
void asset_result_init(bep<assets::AssetObject>* r);       // 0x2c0d94
void asset_result_destruct(bep<assets::AssetObject>* r);   // 0x2c0da4
}  // namespace gowc::render

namespace gowc::assets {

void asset_timed_build(AssetFactory* factory, const game::StdString* name, void* data, s32 size, u32 field_30,
                       void* out);   // 0x2c11fc

// The factory sits at +0x20 (its shared owner at +0x28/+0x2c).
static AssetFactory* factory_of(AsyncLoad* self) { return reinterpret_cast<AssetFactory*>(&self->w0); }

// Once the read finished (build_done) on a request that is ready and neither done nor cancelled: close the
// file, gunzip when flag bit 29 says so (the uncompressed size is the gzip trailer's little-endian ISIZE;
// the buffer comes from the sysutil memory container, else malloc), run the timed factory build into the
// word at field_34, then mark it done (bit 31).
// @gow1 002c7f90 @gow2 001ecd90
void async_load_complete(AsyncLoad* self) {
    if (async_flag_31(self) != 0) return;
    if (async_flag_30(self) != 0 || async_flag_28(self) == 0 || self->build_done == 0) return;

    cellFsClose(s32(self->fd));
    u8* data = self->data.first.get();
    const u32 size = self->buffer_size;
    self->fd = -1;

    bep<AssetObject> result;
    if (((u32(self->flags) >> 29) & 1) == 0) {
        render::asset_result_init(&result);
        asset_timed_build(factory_of(self), &self->name, data, s32(size), self->field_30, &result);
        *ptr<bep<AssetObject>>(u32(self->field_34)) = result;
    } else {
        const u8* t = data + size - 4;
        be<u32> unc_size = u32(t[0]) | (u32(t[1]) << 8) | (u32(t[2]) << 16) | (u32(t[3]) << 24);
        auto* sysutil = static_cast<platform::SysutilManager*>(platform::g_sysutil.get());
        void* container_buf = platform::sysutil_container_alloc(sysutil, u32(unc_size));
        void* heap_buf = nullptr;
        u8* dest;
        if (container_buf) {
            dest = static_cast<u8*>(container_buf);
        } else {
            heap_buf = sdk::malloc(u32(unc_size));
            dest = static_cast<u8*>(heap_buf);
        }
        gzip_uncompress(dest, &unc_size, data, size);
        if (self->data.last.get() != self->data.first.get()) self->data.last = self->data.first.get();   // clear()
        render::asset_result_init(&result);
        asset_timed_build(factory_of(self), &self->name, dest, s32(u32(unc_size)), self->field_30, &result);
        *ptr<bep<AssetObject>>(u32(self->field_34)) = result;
        if (container_buf) {
            platform::sysutil_container_free(static_cast<platform::SysutilManager*>(platform::g_sysutil.get()),
                                             container_buf);
        } else if (heap_buf) {
            sdk::free(heap_buf);
        }
    }
    render::asset_result_destruct(&result);
    self->flags = u32(self->flags) | 0x80000000u;
}

}  // namespace gowc::assets
