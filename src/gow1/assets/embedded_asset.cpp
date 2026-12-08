// SuperMedo God of War Collection PC - decompiled GOW1: assets built into the executable (see
// embedded_asset.h). zlib is linked into GOW1 (inflateInit2_ 0x1146fc, inflate 0x1129f8, inflateEnd
// 0x11227c); the port uses the host zlib.
//
// The rest of the game's zlib 1.2.3 (inflate side, adler32, crc32, zutil), all replaced by the host zlib:
// @lib gow1 00112188 inflateReset @lib gow2 00208c78 inflateReset       @lib gow1 00112214 inflatePrime @lib gow2 00208d04 inflatePrime        @lib gow1 0011227c inflateEnd @lib gow2 00208d6c inflateEnd
// @lib gow1 0011233c inflateGetHeader @lib gow2 00208e2c inflateGetHeader   @lib gow1 00112384 inflateSyncPoint @lib gow2 00208e74 inflateSyncPoint    @lib gow1 001123c8 inflateCopy @lib gow2 00208eb8 inflateCopy
// @lib gow1 0011262c updatewindow @lib gow2 0020911c updatewindow       @lib gow1 00112874 inflateSetDictionary @lib gow2 00209364 inflateSetDictionary
// @lib gow1 001129f8 inflate @lib gow2 002094e8 inflate            @lib gow1 001146fc inflateInit2_ @lib gow2 0020b1ec inflateInit2_       @lib gow1 001148c8 inflateInit_ @lib gow2 0020b3b8 inflateInit_
// @lib gow1 001148d8 inflateSync @lib gow2 0020b3c8 inflateSync        @lib gow1 00114ba8 inflate_table @lib gow2 0020b698 inflate_table       @lib gow1 00116688 inflate_fast @lib gow2 0020db58 inflate_fast
// @lib gow1 001155f0 zlibVersion        @lib gow1 001155f8 zlibCompileFlags @lib gow2 0020c0e8 zlibCompileFlags    @lib gow1 00115600 zError @lib gow2 0020c0f0 zError
// @lib gow1 00115618 zcfree @lib gow2 0020c108 zcfree             @lib gow1 00115640 zcalloc @lib gow2 0020c130 zcalloc
// @lib gow1 00115670 adler32 @lib gow2 0020cb40 adler32            @lib gow1 00115a28 adler32_combine @lib gow2 0020cef8 adler32_combine
// @lib gow1 00115af8 get_crc_table      @lib gow1 00115b00 crc32 @lib gow2 0020cfd0 crc32               @lib gow1 00116408 crc32_combine @lib gow2 0020d8d8 crc32_combine
#include "gow1/assets/embedded_asset.h"

#include <zlib.h>

#include "gow1/platform/sysutil_manager.h"
#include "sdk/libc.h"

namespace gowc::assets {

// @gow1 0010683c @gow2 001e7654  @gow1 00106948 @gow2 001e7760
s32 gzip_uncompress(u8* dest, be<u32>* dest_len, const u8* source, u32 source_len) {
    z_stream strm = {};
    strm.next_in = const_cast<Bytef*>(source);
    strm.avail_in = source_len;
    strm.next_out = dest;
    strm.avail_out = *dest_len;
    s32 r = inflateInit2(&strm, 15 + 16);   // gzip header
    if (r != Z_OK) return r;
    r = inflate(&strm, Z_FINISH);
    if (r == Z_STREAM_END) {
        *dest_len = u32(strm.total_out);
        return inflateEnd(&strm);
    }
    inflateEnd(&strm);
    if (r == Z_NEED_DICT || (r == Z_BUF_ERROR && strm.avail_in == 0)) return Z_DATA_ERROR;
    return r;
}

// @gow1 002c6a88 @gow2 001eb888
AssetObject* create_embedded_asset(const u8* gz, u32 gz_size, AssetFactoryFn factory, PackageLoader* loader,
                                   game::StdString* name) {
    // the gzip trailer's ISIZE (little-endian): the uncompressed size
    const u8* t = gz + gz_size - 4;
    be<u32> size;
    size = u32(t[0]) | u32(t[1]) << 8 | u32(t[2]) << 16 | u32(t[3]) << 24;
    auto* sys = static_cast<platform::SysutilManager*>(platform::g_sysutil.get());
    u8* buf = static_cast<u8*>(platform::sysutil_container_alloc(sys, size));
    bep<AssetObject> result;
    AssetFactoryParams p;
    if (buf) {
        gzip_uncompress(buf, &size, gz, gz_size);
        result = nullptr;
        p.name = name;
        p.data = buf;
        p.size = u32(size);
        p._0c = 0;
        p.loader = loader;
        factory(&p, &result);
        platform::sysutil_container_free(sys, buf);
    } else {
        u8* heap = static_cast<u8*>(sdk::malloc(size));
        gzip_uncompress(heap, &size, gz, gz_size);
        result = nullptr;
        p.name = name;
        p.data = heap;
        p.size = u32(size);
        p._0c = 0;
        p.loader = loader;
        factory(&p, &result);
        if (heap) sdk::free(heap);
    }
    return result.get();
}

}  // namespace gowc::assets
