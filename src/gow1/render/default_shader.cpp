// SuperMedo God of War Collection PC - decompiled GOW1: the DefaultShader component (see default_shader.h).
#include "gow1/render/default_shader.h"

#include <cstring>
#include "gow1/assets/asset_path.h"

#include "gow1/assets/asset_manager.h"
#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"
#include "gow1/render/effect_file.h"
#include "gow1/render/effect_vectors.h"
#include "gow1/component/component_type_base.h"
#include "sdk/ps3std/string.h"


namespace gowc::core {
// core/platform_name.cpp: the texture asset name for a slot name (a copy with "****" replaced by "_ps3")
void platform_name_copy(ps3std::basic_string<char>* out, const ps3std::basic_string<char>* name);
}

namespace gowc::render {

namespace {

void slot_construct(TextureSlot* s) {
    game::tidy(&s->name, false);
    s->has_texture = 0;
}
void slot_construct(ColorTextureSlot* s, f32 r, f32 g, f32 b, f32 a) {
    slot_construct(&s->slot);
    s->color[0] = r;
    s->color[1] = g;
    s->color[2] = b;
    s->color[3] = a;
}

// the optional texture handle reset, then the name
void slot_destruct(TextureSlot* s) {
    if (s->has_texture) {
        s->texture.vt = &assets::g_handle_ctxr_vt;
        assets::handle_destruct(&s->texture);
        s->has_texture = 0;
    }
    game::destruct(&s->name);
}

void shared_destruct(SharedPtr<ShaderPart>* p) {
    if (SharedCount* pn = p->pn.get()) shared_release(pn);
}

// the slot copy: the name copy-constructed, then the texture handle when the source holds one (its lock
// taken too)
void slot_copy(TextureSlot* s, const TextureSlot* from) {
    string_copy(&s->name, &from->name);
    s->has_texture = 0;
    if (from->has_texture) {
        assets::handle_copy(&s->texture, &assets::g_handle_ctxr_vt, from->texture);
        s->has_texture = 1;
    }
}
void slot_copy(ColorTextureSlot* s, const ColorTextureSlot* from) {
    slot_copy(&s->slot, &from->slot);
    for (u32 i = 0; i < 4; ++i) s->color[i] = from->color[i];
}

// shared_ptr(const shared_ptr&): a strong reference added
void shared_copy(SharedPtr<ShaderPart>* p, const SharedPtr<ShaderPart>* from) {
    p->px = from->px;
    p->pn = from->pn;
    if (SharedCount* pn = p->pn.get()) shared_add_ref(pn);
}

u32 default_shader_base_type(DefaultShader* s) {
    return shader_component_base_type(reinterpret_cast<ShaderComponent*>(s));
}
const char* default_shader_base_name(DefaultShader* s) {
    return shader_component_base_name(reinterpret_cast<ShaderComponent*>(s));
}

}  // namespace

// @gow1 0022c828 @gow2 00320d48
u32 default_shader_type(DefaultShader*) { return 0x283f6879u; }
// @gow1 0022c820 @gow2 00320d40
const char* default_shader_name(DefaultShader*) { return "DefaultShader"; }

// @gow1 004d8330 @gow2 00518510
const DefaultShaderVt g_default_shader_vt = {
    default_shader_destruct, default_shader_destroy,  default_shader_read,  default_shader_finish,
    default_shader_type,     default_shader_base_type, default_shader_clone, default_shader_base_name,
    default_shader_name,
};

// @gow1 0023008c @gow2 003245ac  @gow1 002313fc @gow2 0032591c
void texture_set_construct(TextureSet* s) {
    for (TextureSlot& slot : s->slots) slot_construct(&slot);
}

// @gow1 00232248  @gow1 00232654 @gow2 00326768 @gow2 00326b74  (the slots in reverse)
void texture_set_destruct(TextureSet* s) {
    for (s32 i = 3; i >= 0; --i) slot_destruct(&s->slots[i]);
}

// @gow1 0022d874 @gow2 00321d94  @gow1 0022ef2c @gow2 0032344c  (the second copy writes the first two names inline)
void default_shader_construct(DefaultShader* s) {
    shader_component_construct(reinterpret_cast<ShaderComponent*>(s));
    s->vt = &g_default_shader_vt;
    slot_construct(&s->slot0, 0.0f, 0.0f, 0.0f, 1.0f);
    slot_construct(&s->slot1, 0.0f, 0.0f, 0.0f, 1.0f);
    slot_construct(&s->slot2, 0.0f, 0.0f, 0.0f, 1.0f);
    s->shared_f0.px = nullptr;
    s->shared_f0.pn = nullptr;
    slot_construct(&s->slot3, 0.0f, 0.0f, 0.0f, 1.0f);
    slot_construct(&s->slot4);
    slot_construct(&s->slot5, 0.0f, 0.0f, 0.0f, 1.0f);
    slot_construct(&s->slot6);
    s->shared_1cc.px = nullptr;
    s->shared_1cc.pn = nullptr;
    texture_set_construct(&s->set);
    // the constructor body
    s->_1d4 = 0;
    for (be<f32>& c : s->slot0.color) c = 1.0f;
    s->slot1.color[0] = 0.0f, s->slot1.color[1] = 0.0f, s->slot1.color[2] = 0.0f, s->slot1.color[3] = 1.0f;
    s->slot2.color[0] = 0.0f, s->slot2.color[1] = 0.0f, s->slot2.color[2] = 0.0f, s->slot2.color[3] = 1.0f;
    s->slot3.color[0] = 0.0f, s->slot3.color[1] = 0.0f, s->slot3.color[2] = 0.0f, s->slot3.color[3] = 1.0f;
    for (be<f32>& c : s->slot5.color) c = 1.0f;
    s->flag_1c8 = 0;
}

// @gow1 00230088 @gow2 003245a8 @gow1 0013e4e0 @gow2 00230534 @gow2 00230538 @gow1 00170678 @gow2 00266438 @gow1 0017068c @gow2 0026644c @gow1 001cb03c @gow2 002b6e5c @gow1 001cb040 @gow2 002b6e60 @gow1 001cb044 @gow2 002b6e64 @gow1 001cb2f8 @gow2 002b7168 @gow2 002b716c @gow2 002b7170 @gow1 001cb2fc @gow1 003ae1dc @gow2 003b8ef4 @gow1 0041e118 @gow2 0046d050 @gow1 00426afc @gow2 00475a34 @gow1 00307470 @gow2 00358328 @gow1 00333da8 @gow1 00339718 @gow1 0044906c @gow1 00449070 @gow1 0044c8b4 @gow1 004680fc @gow1 0025cbac @gow1 003faab0 @gow1 003faab4 @gow1 000fe348 @gow1 000fe34c  a set has nothing to pass the value on to
// @gow1 000187c4 @gow2 0001796c @gow1 000187c8 @gow2 00017970 @gow1 0004e88c @gow2 000527b8 @gow2 000527bc @gow2 000527c0 @gow2 00053c8c @gow1 0004e890 @gow2 00053ecc @gow2 00053ed0 @gow1 00063700 @gow2 0010bf10 @gow1 00063704 @gow2 0010bf14 @gow2 0010c030 @gow2 0010c034 @gow1 0006637c @gow1 00066380 @gow2 00077754 @gow1 0006bcfc @gow2 0010f3ec @gow2 0010f3f0 @gow2 0011f424 @gow1 0006dbfc @gow2 001124e0 @gow2 001124e4 @gow1 00099b10 @gow2 000a97d0 @gow2 000a9948 @gow2 000a994c @gow1 000a2ad8
// @gow1 000a6c34 @gow1 000fe354 @gow1 000fe364 @gow1 000fe368 @gow1 000fe36c @gow2 001489cc @gow2 001489d0 @gow2 001489d4 @gow2 001489d8 @gow2 001489dc @gow2 001489e0 @gow1 0010f25c @gow2 001879d4 @gow1 001361fc @gow1 001469c4 @gow2 00239094 @gow1 0018b48c @gow1 0018f5a4 @gow2 002858bc @gow1 0018f5a8 @gow2 002858c0 @gow1 0018f5ac @gow2 002858c4
// @gow1 0018f64c @gow2 00285994 @gow1 0018f8e8 @gow2 00285c30 @gow1 001aec40 @gow2 002a34a4 @gow2 002a34a8 @gow1 001aec44 @gow1 001b2730 @gow2 002a64dc @gow1 001b2820 @gow1 001b2824 @gow2 002a66a4 @gow1 001bded0 @gow2 002b07c8 @gow1 001c2590 @gow1 001c2598 @gow1 001cafd4 @gow2 002b6df4 @gow1 001cafd8 @gow2 002b6df8
// @gow1 001cafe4 @gow2 002b6e04 @gow1 001cafe8 @gow2 002b6e08 @gow1 001caff4 @gow2 002b6e14 @gow1 001caff8 @gow2 002b6e18 @gow1 001cb304 @gow2 002b71a4 @gow1 001d87e0 @gow2 002d16b4 @gow1 001d93cc @gow1 00272374 @gow2 001935c4 @gow1 00272378 @gow2 001935c8 @gow1 00272588 @gow2 00193a00 @gow1 0034d8c0 @gow1 003678bc
// @gow1 00369658 @gow1 00389004 @gow2 00421734  (more empty functions, same code)
void texture_set_visit(TextureSet*, void*) {}

// @gow1 0022c834 @gow2 00320d54  (no callers) arg passed to both shared objects and the set
void default_shader_visit(DefaultShader* s, void* arg) {
    if (ShaderPart* p = s->shared_f0.px.get()) p->vt->visit(p, arg);
    if (ShaderPart* p = s->shared_1cc.px.get()) p->vt->visit(p, arg);
    texture_set_visit(&s->set, arg);
}

// @gow1 0022d36c @gow2 0032188c  @gow1 0022c8f8 @gow2 00320e18
void default_shader_destruct(DefaultShader* s) {
    s->vt = &g_default_shader_vt;
    texture_set_destruct(&s->set);
    shared_destruct(&s->shared_1cc);
    slot_destruct(&s->slot6);
    slot_destruct(&s->slot5.slot);
    slot_destruct(&s->slot4);
    slot_destruct(&s->slot3.slot);
    shared_destruct(&s->shared_f0);
    slot_destruct(&s->slot2.slot);
    slot_destruct(&s->slot1.slot);
    slot_destruct(&s->slot0.slot);
    shader_component_destruct(reinterpret_cast<ShaderComponent*>(s));
}

// @gow1 0022ce54 @gow2 00321374
void default_shader_destroy(DefaultShader* s) {
    default_shader_destruct(s);
    mem::free_checked(s);
}

// @gow1 003d09f8 @gow2 00464e90  the copy constructor (the base classes' copies inlined: the component type id and its
// two PropEntry vectors, the buffer size word; then every member in order)
void default_shader_copy(DefaultShader* s, const DefaultShader* from) {
    component::component_type_base_copy(reinterpret_cast<component::ComponentType*>(s),
                                        reinterpret_cast<const component::ComponentType*>(from));
    s->vt = reinterpret_cast<const DefaultShaderVt*>(&g_shader_component_vt);
    std::memcpy(s->base_38, from->base_38, sizeof(s->base_38));
    s->vt = &g_default_shader_vt;
    slot_copy(&s->slot0, &from->slot0);
    slot_copy(&s->slot1, &from->slot1);
    slot_copy(&s->slot2, &from->slot2);
    shared_copy(&s->shared_f0, &from->shared_f0);
    slot_copy(&s->slot3, &from->slot3);
    slot_copy(&s->slot4, &from->slot4);
    slot_copy(&s->slot5, &from->slot5);
    slot_copy(&s->slot6, &from->slot6);
    s->flag_1c8 = from->flag_1c8;
    shared_copy(&s->shared_1cc, &from->shared_1cc);
    s->_1d4 = from->_1d4;
    for (u32 i = 0; i < 4; ++i) slot_copy(&s->set.slots[i], &from->set.slots[i]);
}

// @gow1 0022ce00 @gow2 00321320
DefaultShader* default_shader_clone(const DefaultShader* s) {
    auto* c = static_cast<DefaultShader*>(mem::alloc(sizeof(DefaultShader)));
    default_shader_copy(c, s);
    return c;
}

// ---- reading (vt slot 0x08): {u32 tag, u16 size} records

namespace {

constexpr u32 kTagSlot0Name = 0xa5b246c7;
constexpr u32 kTagSlot1Name = 0xdf3c1b89;
constexpr u32 kTagSlot2Name = 0x869c3177;
constexpr u32 kTagSlot3Name = 0xfb650c1c;
constexpr u32 kTagSlot4Name = 0x03ad47dd;
constexpr u32 kTagSlot5Name = 0x90fb6b27;
constexpr u32 kTagSlot6Name = 0xa17d747a;
constexpr u32 kTagSlot0Color = 0xbaead149;
constexpr u32 kTagSlot1Color = 0xb3c351c5;
constexpr u32 kTagSlot2Color = 0xc8b27bdd;
constexpr u32 kTagSlot3Color = 0xbf738245;
constexpr u32 kTagSlot5Color = 0xf081f2d0;
constexpr u32 kTagColorPart = 0xa9d9f354;    // shared_f0, factory slot 0x14
constexpr u32 kTagVectorPart = 0x1838a99f;   // shared_1cc, factory slot 0x10
constexpr u32 kTagFlag = 0x526e20d9;
constexpr u32 kTagLightmaps = 0x5a505511;
constexpr u32 kTagIgnored = 0x71ec4524;      // a u32 this build skips

// a string record assigned to the slot name (slots 0/1/2/5 inline operator=, 3/4/6 call assign(s, 0, npos))
void read_slot_name(TextureSlot* slot, core::Reader* r) {
    game::StdString tmp;
    read_string_into(&tmp, r);
    game::assign(&slot->name, &tmp);
    game::destruct(&tmp);
}

void read_slot_color(ColorTextureSlot* slot, core::Reader* r) {
    be<f32> rgba[4];
    core::read_vec4(rgba, r);
    for (u32 i = 0; i < 4; ++i) slot->color[i] = rgba[i];
}

// an evaluator part: made by the factory from its type id and the record, the shared pointer reset to it;
// when the loader says the parts exist (flags bit 0), the one there reads the record again
void read_part(SharedPtr<ShaderPart>* part, ComponentReadArgs* args, u16 size, void* owner, bool color) {
    if (u32(args->flags) & 1) {
        return;
    }
    EvalFactory* f = args->factory.get();
    auto* create = color ? f->vt->create_color : f->vt->create_vector;
    const u32 type = core::read_be<be<u32>>(args->reader.get());
    auto* p = static_cast<ShaderPart*>(create(f, type, size, args->reader.get(), owner));
    SharedCount* old = part->pn.get();
    part->pn = shared_count_new(p, color ? &g_shared_count_eval_color_vt : &g_shared_count_eval_vector_vt);
    part->px = p;
    if (old) shared_release(old);
}

void read_property(DefaultShader* s, ComponentReadArgs* args, u32 tag, u16 size, void* owner) {
    core::Reader* r = args->reader.get();
    switch (tag) {
    case kTagSlot0Name: read_slot_name(&s->slot0.slot, r); break;
    case kTagSlot1Name: read_slot_name(&s->slot1.slot, r); break;
    case kTagSlot2Name: read_slot_name(&s->slot2.slot, r); break;
    case kTagSlot3Name: read_slot_name(&s->slot3.slot, r); break;
    case kTagSlot4Name: read_slot_name(&s->slot4, r); break;
    case kTagSlot5Name: read_slot_name(&s->slot5.slot, r); break;
    case kTagSlot6Name: read_slot_name(&s->slot6, r); break;
    case kTagSlot0Color: read_slot_color(&s->slot0, r); break;
    case kTagSlot1Color: read_slot_color(&s->slot1, r); break;
    case kTagSlot2Color: read_slot_color(&s->slot2, r); break;
    case kTagSlot3Color: read_slot_color(&s->slot3, r); break;
    case kTagSlot5Color: read_slot_color(&s->slot5, r); break;
    case kTagColorPart: read_part(&s->shared_f0, args, size, owner, true); break;
    case kTagVectorPart: read_part(&s->shared_1cc, args, size, owner, false); break;
    case kTagFlag: s->flag_1c8 = core::read_be<u8>(r) != 0; break;
    case kTagLightmaps: texture_set_read(&s->set, args); break;
    case kTagIgnored: {
        be<u32> skipped;
        core::reader_read(r, &skipped, 4);
        break;
    }
    default:
        assets::debug_log("Unknown property 0x%08x in component properties loader CCPLdrShaderDefaultShader.\n", tag);
        core::reader_read(r, nullptr, size);
        break;
    }
}

}  // namespace

// an optional 16-byte id, then the property records
// @gow1 0022f120 @gow2 00323640
void default_shader_read(DefaultShader* s, ComponentReadArgs* args, void* owner) {
    if (core::read_be<u8>(args->reader.get()) != 0) core::read_16(s->id, args->reader.get());
    const u16 count = core::read_be<be<u16>>(args->reader.get());
    for (u32 i = 0; i < count; ++i) {
        const u32 tag = core::read_be<be<u32>>(args->reader.get());
        const u16 size = core::read_be<be<u16>>(args->reader.get());
        read_property(s, args, tag, size, owner);
    }
}

namespace {

constexpr u32 kTagLightmap0 = 0x2eab4f40;
constexpr u32 kTagLightmap1 = 0x3699ea33;
constexpr u32 kTagLightmap2 = 0x419edaa5;
constexpr u32 kTagLightmap3 = 0xd8978b1f;

}  // namespace

// the four lightmap names (the string read and assigned inline)
// @gow1 002300e4 @gow2 00324604
void texture_set_read(TextureSet* s, ComponentReadArgs* args) {
    const u16 count = core::read_be<be<u16>>(args->reader.get());
    for (u32 i = 0; i < count; ++i) {
        core::Reader* r = args->reader.get();
        const u32 tag = core::read_be<be<u32>>(r);
        const u16 size = core::read_be<be<u16>>(r);
        switch (tag) {
        case kTagLightmap0: read_slot_name(&s->slots[0], r); break;
        case kTagLightmap1: read_slot_name(&s->slots[1], r); break;
        case kTagLightmap2: read_slot_name(&s->slots[2], r); break;
        case kTagLightmap3: read_slot_name(&s->slots[3], r); break;
        default:
            assets::debug_log("Unknown property 0x%08x in property object loader CPOLdrShaderCommonLightmapProperties.\n",
                        tag);
            core::reader_read(r, nullptr, size);
            break;
        }
    }
}

// ---- finishing (vt slot 0x0c): every named slot gets its texture

namespace {

// the handle's reference dropped, the entry deleted with its last one (also inlined in the destructors)
// @gow1 003d08c0 @gow2 00464e14
void handle_release(assets::AssetHandle* h) {
    assets::AssetEntry* e = h->entry.get();
    if (assets::entry_release(e) == 0) {
        if (e) {
            assets::entry_destruct(e);
            mem::free_checked(e);
        }
        h->entry = nullptr;
    }
}

// optional<texture handle>::reset
// @gow1 003d1d50 @gow2 004661e8
void slot_reset_texture(TextureSlot* slot) {
    if (!slot->has_texture) return;
    slot->texture.vt = &assets::g_handle_ctxr_vt;
    assets::handle_destruct(&slot->texture);
    slot->has_texture = 0;
}

// optional<texture handle> = tex: constructed in place, or assigned through a copy of tex
void slot_set_texture(TextureSlot* slot, const assets::AssetHandle& tex) {
    if (!slot->has_texture) {
        assets::handle_copy(&slot->texture, &assets::g_handle_ctxr_vt, tex);
        slot->has_texture = 1;
        return;
    }
    assets::AssetHandle copy;
    assets::handle_copy(&copy, &assets::g_handle_base_vt, tex);
    assets::AssetHandle& h = slot->texture;
    if (h.locked) {
        assets::entry_unlock(h.entry.get());
        h.locked = 0;
    }
    handle_release(&h);
    assets::AssetEntry* e = copy.entry.get();
    h.entry = e;
    e->refs = s32(e->refs) + 1;
    if (copy.locked && !h.locked) {
        assets::entry_lock(e);
        h.locked = 1;
    }
    if (copy.locked) assets::entry_unlock(e);   // the copy's destructor
    handle_release(&copy);
}

// the slot's texture from the package loader by its (platform) name, locked; none for an empty name
void slot_load_texture(TextureSlot* slot) {
    if (u32(slot->name.size) == 0) {
        slot_reset_texture(slot);
        return;
    }
    game::StdString name;
    // game::StdString and ps3std::basic_string<char> are the same 0x1c-byte Dinkumware string
    core::platform_name_copy(reinterpret_cast<ps3std::basic_string<char>*>(&name),
                             reinterpret_cast<const ps3std::basic_string<char>*>(&slot->name));
    assets::PackageLoader* loader = assets::g_package_loader.get();
    assets::AssetHandle found;
    loader->vt->find(&found, loader, &name);
    if (!found.locked) {
        assets::entry_lock(found.entry.get());
        found.locked = 1;
    }
    assets::AssetHandle tex;
    assets::handle_copy(&tex, &assets::g_handle_base_vt, found);
    slot_set_texture(slot, tex);
    assets::handle_destruct(&tex);
    assets::handle_destruct(&found);
    game::destruct(&name);
}

}  // namespace

// @gow1 00231454 @gow2 00325974
void texture_set_finish(TextureSet* s) {
    for (TextureSlot& slot : s->slots) slot_load_texture(&slot);
}

// @gow1 0022da74 @gow2 00321f94
void default_shader_finish(DefaultShader* s) {
    slot_load_texture(&s->slot0.slot);
    slot_load_texture(&s->slot1.slot);
    slot_load_texture(&s->slot2.slot);
    if (ShaderPart* p = s->shared_f0.px.get()) p->vt->finish(p);
    slot_load_texture(&s->slot3.slot);
    slot_load_texture(&s->slot4);
    slot_load_texture(&s->slot5.slot);
    slot_load_texture(&s->slot6);
    if (ShaderPart* p = s->shared_1cc.px.get()) p->vt->finish(p);
    texture_set_finish(&s->set);
}

}  // namespace gowc::render
