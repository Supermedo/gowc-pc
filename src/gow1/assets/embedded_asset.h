// SuperMedo God of War Collection PC - decompiled GOW1: assets built into the executable as gzip files (the
// console font and its texture, the legal screen, the engine's 18 shader effects).
#pragma once
#include "gow1/assets/asset_handle.h"

namespace gowc::assets {

struct PackageLoader;

// what an asset factory (the functions registered per type in the asset manager) is given
struct AssetFactoryParams {
    bep<game::StdString> name;     // 0x00
    bep<u8> data;                  // 0x04 the uncompressed file
    be<u32> size;                  // 0x08
    be<u32> _0c;                   // 0x0c 0
    bep<PackageLoader> loader;     // 0x10 (null for the effects)
};
using AssetFactoryFn = void (*)(const AssetFactoryParams* params, bep<AssetObject>* result);

// zlib uncompress() for gzip data: Z_OK, or Z_DATA_ERROR / Z_BUF_ERROR / Z_MEM_ERROR as zlib reports
s32 gzip_uncompress(u8* dest, be<u32>* dest_len, const u8* source, u32 source_len);   // 0x10683c

// uncompresses the file (into the system memory container when it is free, else the C heap) and has the
// factory make the asset from it
AssetObject* create_embedded_asset(const u8* gz, u32 gz_size, AssetFactoryFn factory, PackageLoader* loader,
                                   game::StdString* name);   // 0x2c6a88

}  // namespace gowc::assets
