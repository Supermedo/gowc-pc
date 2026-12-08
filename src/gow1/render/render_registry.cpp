// SuperMedo God of War Collection PC - decompiled GOW1 (P28): a lazily created name-hash registry
// (0x7fd4d0) owned by the last unit of the package, and the one entry the next unit puts in it.
#include "gowc/types.h"
#include "gow1/assets/asset_path.h"
#include "gow1/component/component_type_base.h"
#include "gow1/core/reader.h"
#include "gow1/engine/lazy_registry.h"
#include "gow1/mem/heap.h"
#include "gow1/render/default_shader.h"
#include "sdk/cxxrt.h"

extern "C" {
extern gowc::engine::LazyRegistry g_007fd4d0;
extern gowc::engine::LazyRegistrar g_007fd4e0;
extern gowc::u8 g_00810300[];
}

namespace gowc::render {

namespace {

constexpr u32 kCgShaderComponent = 0x283f6879;

// @gow1 0021f32c @gow2 003209d4  the ICGLdrShader component loader: {u32 id, u16 size} then the component's bytes
// (registry_call passes the chunk reader's arguments, reader first, and owner 0)
DefaultShader* load_cg_shader_component(bep<core::Reader>* args, void* owner) {
    core::Reader* r = args->get();
    be<u32> id;
    be<u16> size;
    core::reader_read(r, &id, 4);
    core::reader_read(r, &size, 2);
    if (u32(id) == 0) {
        core::reader_read(r, nullptr, u16(size));
        return nullptr;
    }
    if (u32(id) != kCgShaderComponent) {
        assets::debug_log("Unknown component 0x%08x in component loader ICGLdrShader.\n", u32(id));
        core::reader_read(r, nullptr, u16(size));
        return nullptr;
    }
    auto* c = static_cast<DefaultShader*>(mem::alloc(sizeof(DefaultShader)));   // tagged with the id
    default_shader_construct(c);
    if (!owner) owner = c->base_38;
    c->vt->read(c, reinterpret_cast<ComponentReadArgs*>(args), owner);
    c->vt->finish(c);
    return c;
}

}  // namespace

// ---- the "Shader" component class (vtable 0x4d8240): the abstract base of the Cg shader component
// ("DefaultShader", vtable 0x4d8330), itself on the engine's component base (vtable 0x4d8270)
// @gow1 0022c7a8 @gow2 00320cc8  @gow1 0022c7e4 @gow2 00320d04  the component base constructed with the shader component type record
void component_base_construct(ShaderComponent* c) {
    component::component_type_base_construct(reinterpret_cast<component::ComponentType*>(c),
                                             reinterpret_cast<const be<u64>*>(g_00810300));
    c->vt = reinterpret_cast<const ShaderComponentVt*>(&component::g_component_engine_base_vt);
}

void shader_component_destruct(ShaderComponent* c);
void shader_component_destroy(ShaderComponent* c);
// @gow1 0021f268 @gow2 00320910
u32 shader_component_base_type(ShaderComponent*) { return 0xf85f9b1eu; }
// @gow1 0021f260 @gow2 00320908
const char* shader_component_base_name(ShaderComponent*) { return "Shader"; }

namespace {
[[noreturn]] void pure(ShaderComponent*) { sdk::pure_virtual_called(); }
[[noreturn]] u32 pure_u32(ShaderComponent*) { sdk::pure_virtual_called(); }
[[noreturn]] const char* pure_name(ShaderComponent*) { sdk::pure_virtual_called(); }
}  // namespace

const ShaderComponentVt g_shader_component_vt = {   // @gow1 004d8240 @gow2 005184b0
    shader_component_destruct, shader_component_destroy, pure, pure, pure_u32, shader_component_base_type,
    pure, shader_component_base_name, pure_name,
};

// @gow1 0021f520 @gow2 00320bc8  @gow1 0021f558 @gow2 00320c00
void shader_component_construct(ShaderComponent* c) {
    component_base_construct(c);
    c->vt = &g_shader_component_vt;
}

// @gow1 0021f4e4 @gow2 00320b8c  @gow1 0021f590 @gow2 00320c38  (the base destructor 0x3c8250 inlined)
void shader_component_destruct(ShaderComponent* c) {
    c->vt = &g_shader_component_vt;
    c->vt = reinterpret_cast<const ShaderComponentVt*>(&component::g_component_engine_base_vt);
    component::component_type_base_destruct(reinterpret_cast<component::ComponentType*>(c));
}

// @gow1 0021f5cc @gow2 00320c74
void shader_component_destroy(ShaderComponent* c) {
    shader_component_destruct(c);
    mem::free_checked(c);
}

// @gow1 0021f278 @gow2 00320920
static void entry_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority == 0xffff)
            engine::registrar_construct(&g_007fd4e0, &g_007fd4d0, 0xf85f9b1e,
                                        reinterpret_cast<engine::RegistryFn*>(load_cg_shader_component), 0);
    } else if (initialize == 0 && priority == 0xffff) {
        engine::registrar_destruct(&g_007fd4e0);
    }
}
// @gow1 0021f31c @gow2 003209c4
void entry_static_init() { entry_init_and_destruction(1, 0xffff); }
// @gow1 0021f30c @gow2 003209b4
void entry_static_term() { entry_init_and_destruction(0, 0xffff); }

}  // namespace gowc::render
