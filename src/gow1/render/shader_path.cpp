// SuperMedo God of War Collection PC - decompiled GOW1: compiled-shader paths (see shader_path.h).
// The original builds the path with inlined std::string code (assign, operator+, find, substr); the port
// builds it with host strings and stores the result in the PS3 string.
#include "gow1/render/shader_path.h"

#include <string>

#include "gow1/core/crc32.h"

namespace gowc::render {

// @gow1 00203da0 @gow2 00175d98  @gow1 00204f10 @gow2 00176f08  (0x204f10 is a second copy: the same PS3-folder / .ps3fx rewrite with
// inlined std::string assign/find/substr)
void shader_path_construct(ShaderPath* p, const char* fx_name) {
    // the name after "$/EngineSupport/Shaders" (23 characters, not checked), under the PS3 folder
    std::string path = std::string("$/enginesupport/shaders/PS3") + (fx_name + 0x17);
    // everything before the first ".fx", then the compiled extension
    const std::size_t dot = path.find(".fx");
    path = path.substr(0, dot) + ".ps3fx";
    game::construct(&p->path, path.c_str());
    p->crc = crc::crc32_name_upper(p->path.myptr());
}

}  // namespace gowc::render
