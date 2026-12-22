// SuperMedo God of War Collection PC - PC feature (request #19, our own code): texture dumps and texture packs.
//
// Each 2D texture the game uploads gets a name from its size and a 64-bit hash of its decoded first level
// ("256x128_0123456789abcdef"), the same every run.
//   - Dumping (settings.ini TextureDump=1): each texture is written once as a DDS file into
//     textures/dump/<game>/ next to the exe (gow1 or gow2), in the format the renderer uploads it in (DXT1/3/5
//     and BGRA as the usual DDS kinds, the others with the DX10 header), every mip level included. A texture
//     whose memory keeps changing (the movies, the font pages) stops being dumped after a few versions.
//   - Packs: a DDS file anywhere below textures/<game>/ (subfolders allowed; dump/ is skipped) whose name ends
//     with a texture's hash is uploaded in its place: any size (the game samples in 0..1), DXT1/3/5, BC7 or
//     8-bit RGBA / BGRA, with the mips the file holds (none: one level). The texture's channel mapping is kept.
//     Textures read with unnormalized coordinates, cube maps and volume textures are not replaced.
// The folder is read once, at the first texture; files added while the game runs count from the next start.
#pragma once
#include "platform/rsx/tex.h"

namespace gowc::rsx {

// called by decode_texture with the decoded texture: dumps it, and swaps in a pack's file
void tex_pack_apply(const TexDesc& t, DecodedTex& out);

}  // namespace gowc::rsx
