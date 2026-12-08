// SuperMedo God of War Collection PC - decompiled GOW1: the compiled-shader path of an effect source name
// ("$/EngineSupport/Shaders/X.fx" -> "$/enginesupport/shaders/PS3/X.ps3fx") with its name hash.
#pragma once
#include "gowc/types.h"
#include "gow1/game/std_string.h"

namespace gowc::render {

struct ShaderPath {
    game::StdString path;   // 0x00
    be<u32> crc;            // 0x1c crc32 of the upper-cased path (0x2be050)
};
static_assert(sizeof(ShaderPath) == 0x20);

void shader_path_construct(ShaderPath* p, const char* fx_name);   // 0x203da0 / 0x204f10

}  // namespace gowc::render
