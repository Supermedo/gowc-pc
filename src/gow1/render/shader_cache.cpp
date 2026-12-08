// SuperMedo God of War Collection PC - decompiled GOW1: the compiled-shader cache (the object at gfx+0xbc,
// its map at +0x14): shader path crc -> technique id -> CompiledTechnique. A miss loads the effect (.cfx)
// and compiles every technique of it.
#include <cstring>
#include <string>

#include "gow1/assets/asset_handle.h"
#include "gow1/assets/asset_manager.h"
#include "gow1/core/log.h"
#include "gow1/engine/stopwatch.h"
#include "gow1/mem/heap.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/shader_maps.h"
#include "gow1/render/shader_path.h"

namespace gowc::render {

namespace {

// map::operator[]: the inner map for a key; when absent insert(value_type(key, mapped_type())) (an empty map,
// a pair holding a copy of it, the node a copy of the pair; both temporaries destroyed after)
TechniqueMap* techniques_of(ShaderMap* m, u32 key) {
    ShaderMap::Node* where = m->lower_bound(key);
    if (where == m->head.get() || key < u32(where->value.first)) {
        TechniqueMap empty;
        ShaderEntry v{key, empty};
        where = shader_map_insert(m, &v);
    }
    return &where->value.second;
}

}  // namespace

// @gow1 0020ce38 @gow2 00162cb0
CompiledTechnique* shader_cache_get(void* cache, ShaderPath* path, u32 hash, const char* error) {
    auto* shaders = reinterpret_cast<ShaderMap*>(static_cast<u8*>(cache) + 0x14);
    TechniqueMap* techniques = techniques_of(shaders, path->crc);
    if (TechniqueTree::Node* n = techniques->find(hash); n != techniques->head.get()) return n->value.second.get();

    engine::Stopwatch timer;
    engine::stopwatch_construct(&timer);
    // "<path without .ps3fx>.cfx"
    std::string name(path->path.myptr(), u32(path->path.size));
    if (const size_t at = name.find(".ps3fx"); at != std::string::npos) name.resize(at);
    name += ".cfx";
    game::StdString key;
    game::construct(&key, name.c_str());
    assets::AssetHandle found, cfx;
    assets::PackageLoader* loader = assets::g_package_loader.get();
    loader->vt->find(&found, loader, &key);
    assets::handle_copy(&cfx, &assets::g_handle_cfx_vt, found);
    assets::handle_destruct(&found);
    game::destruct(&key);

    CompiledTechnique* result = nullptr;
    if (assets::AssetEntry* e = cfx.entry.get()) {
        if (!cfx.locked) {
            assets::entry_lock(e);
            cfx.locked = 1;
        }
        auto* effect = reinterpret_cast<EffectFile*>(assets::entry_get(e));
        if (!effect_find_technique(effect, hash)) {
            core::game_log("ERROR: Invalid shader combination: %s (%s)\n", path->path.myptr(), error);
        } else {
            for (EffectTechnique* t = effect->techniques.begin_ptr(); t != effect->techniques.end_ptr(); ++t) {
                auto* c = static_cast<CompiledTechnique*>(mem::alloc(sizeof(CompiledTechnique)));
                compiled_technique_construct(c, t);
                ps3std::MapPair<be<u32>, bep<CompiledTechnique>> v;
                v.first = t->id;
                v.second = c;
                technique_map_insert(techniques, &v);
            }
            result = shader_cache_get(cache, path, hash, error);
        }
    }
    core::game_log("time to load/compile shader (%s %s) %.f ms\n", path->path.myptr(), error,
                   double(engine::stopwatch_elapsed(&timer) * 1000.0f));
    assets::handle_destruct(&cfx);
    return result;
}

}  // namespace gowc::render
