// SuperMedo God of War Collection PC - decompiled GOW1: AsyncLoad::start (vtable slot 2), which opens the
// asset file and starts one asynchronous read of all of it.
#include "gow1/assets/asset_path.h"
#include "gow1/assets/async_load.h"

#include <memory>

#include "gow1/core/log.h"
#include "sdk/ps3_api.h"
#include "sdk/ps3std/string.h"

namespace gowc::xpath {
struct XPathStreamFlags;
u32 stream_flag_31(XPathStreamFlags* self);   // 0x31401c: flags bit 31 (done)
}  // namespace gowc::xpath

extern "C" {
// not decompiled yet (game code): the platform path of an asset name, and a printf into a std::string
}

namespace gowc::assets {

void async_load_read_done(CellFsAio* aio, s32 err, s32 id, u64 size);   // 0x2c6a58

namespace {
constexpr s32 kCellFsErrorEnoent = s32(0x80010006);

// storage for a std::string a callee returns by value (it constructs it)
struct StringResult {
    alignas(ps3std::string) u8 storage[sizeof(ps3std::string)];
    ps3std::string* get() { return reinterpret_cast<ps3std::string*>(storage); }
};
}  // namespace

// @gow1 002c7024 @gow2 001ebe24  Marks the request ready (flags bit 28) and, unless it is done (bit 31) or cancelled
// (bit 30), opens the file under its platform path. A missing file is tried again as "<path>.gz", which
// sets the gzip flag (bit 29) whatever that open returns. A failed open logs "Asset: %s could not be
// loaded. Error: %x" and clears the result slot (field_34); otherwise the byte vector is sized to the file
// and one cellFsAioRead of the whole file is started (async_load_read_done sets build_done).
void async_load_start(AsyncLoad* self) {
    self->flags = u32(self->flags) | 0x10000000u;
    if (xpath::stream_flag_31(reinterpret_cast<xpath::XPathStreamFlags*>(self))) return;
    if ((u32(self->flags) >> 30) & 1) return;

    StringResult path;   // returned by value
    asset_platform_path(path.get(), reinterpret_cast<const ps3std::string*>(&self->name));

    s32 err = cellFsOpen(path.get()->c_str(), 0, &self->fd, nullptr, 0);
    if (err == kCellFsErrorEnoent) {
        ps3std::string gz_path;
        {
            ps3std::string gz(*path.get());
            gz.append(".gz");
            gz_path = gz;
        }
        err = cellFsOpen(gz_path.c_str(), 0, &self->fd, nullptr, 0);
        self->flags = u32(self->flags) | 0x20000000u;
    }

    if (err != 0) {
        StringResult msg;
        string_printf(msg.get(), "Asset: %s could not be loaded. Error: %x\n", path.get()->c_str(), s64(err));
        core::game_log("%s", msg.get()->c_str());
        *ptr<be<u32>>(u32(self->field_34)) = 0;
        std::destroy_at(msg.get());
    } else {
        CellFsStat st;
        cellFsFstat(s32(self->fd), &st);
        self->buffer_size = u32(st.st_size_lo);   // the 64-bit size, cut to 32 bits
        self->data.resize(self->buffer_size);

        self->aio.fd = u32(s32(self->fd));
        self->aio.offset = 0;
        self->aio.buf = self->data.first.get();
        self->aio.size = u64(u32(self->buffer_size));
        self->aio.user_data = u64(addr_of(self));
        cellFsAioRead(&self->aio, &self->aio_id, async_load_read_done);
    }
    std::destroy_at(path.get());
}

}  // namespace gowc::assets
