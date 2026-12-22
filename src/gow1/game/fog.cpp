// SuperMedo God of War Collection PC - decompiled GOW1: SCR_Fog and SCR_LayeredFog, class-4 script objects
// that put their colour, depth range and scrolling layer into the light target (light_target.h) each frame
// their level is seen (0x63884-0x64600, the run callbacks 0x354738-0x354d88).
#include <cmath>
#include <cstring>
#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/game/light_target.h"
#include "gow1/game/fog.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "platform/pc_camera.h"   // PC feature: visibility eye anchor (issue #100)
#include "sdk/libc.h"

extern "C" {
extern gowc::be<gowc::f32> g_0052b750;   // the frame time (seconds)
}

namespace gowc::engine {
u32 vis_zones_see_level(u8* zones, Vec4 pos, const void* level);   // 0x1a8da0 vis_zones.cpp
}

namespace gowc::game {

u8* level_perm_or_innermost();   // 0x36de8 level_loader.cpp

using engine::C4Obj;
using engine::Vec4;

be<u32> g_fog_applied;   // @gow1 0053a6ac the frame a fog was last applied in

namespace {

struct Fog;
struct FogVt {
    void (*dtor)(Fog* self);                 // 0x00
    void (*destroy)(Fog* self);              // 0x04
    void (*apply)(Fog* self, C4Obj* o);      // 0x08
};

// the state of both kinds (the object's +0x4c)
struct Fog {
    bep<const FogVt> vt;     // 0x00
    bep<C4Obj> owner;        // 0x04
    bep<void> texture;       // 0x08 TXR_FOG, or the texture of the material MAT_<name>
};
GOWC_SIZE(Fog, 0xc);

// SCR_Fog's words, copied to +0x0c
struct PlainFog : Fog {
    Vec4 colour;             // 0x0c
    be<u32> depth;           // 0x1c
    be<f32> speed_u;         // 0x20 texture scroll per second
    be<f32> speed_v;         // 0x24
    be<f32> spin_speed;      // 0x28 degrees per second
    be<u32> scale;           // 0x2c
    char name[0x18];         // 0x30 the texture's name
    be<s32> mode;            // 0x48
    be<s32> word_38;         // 0x4c -1 unless 0..0x80
};
GOWC_SIZE(PlainFog, 0x50);

// SCR_LayeredFog's words, copied to +0x0c
struct LayeredFog : Fog {
    Vec4 colour;             // 0x0c
    Vec4 v10;                // 0x1c
    Vec4 v20;                // 0x2c
    be<f32> f[3];            // 0x3c
    be<u32> depth;           // 0x48
    be<f32> speed_u;         // 0x4c
    be<f32> speed_v;         // 0x50
    be<f32> spin_speed;      // 0x54
    be<u32> scale;           // 0x58
    char name[0x18];         // 0x5c
    be<s32> mode;            // 0x74
    be<s32> word_38;         // 0x78
};
GOWC_SIZE(LayeredFog, 0x7c);

// @gow1 00063884  @gow1 000642e8  the light target lets go of its texture
void fog_dtor(Fog* f) {
    f->vt = nullptr;   // (the base table 0x4d1b48)
    LightTarget* t = light_target();
    if (!f->texture) return;
    if (t->own.texture.get() != f->texture.get()) return;
    t->own.texture = nullptr;
    t->own.flags = u32(t->own.flags) | 1;
}

// @gow1 00064260
void fog_destroy(Fog* f) {
    fog_dtor(f);
    mem::free_checked(f);
}

// the scroll of this frame added in the light set (the speeds per second, the spin in degrees)
void fog_scroll(LightSet* s, Fog* f, f32 speed_u, f32 speed_v, f32 spin_speed, u32 scale) {
    void* tex = f->texture.get();
    const f32 dt = g_0052b750;
    if (tex) {
        if (s->texture.get() != tex) {
            s->texture = tex;
            s->flags = u32(s->flags) | 1;
        }
        const f32 spin = dt * spin_speed;
        s->scale = scale;
        s->scroll_u = std::fmaf(speed_u, dt, f32(s->scroll_u));
        s->scroll_v = std::fmaf(dt, speed_v, f32(s->scroll_v));
        s->spin = std::fmaf(spin / 360.0f, 6.28318405f, f32(s->spin));
    } else if (s->texture) {
        s->texture = nullptr;
        s->flags = u32(s->flags) | 1;
    }
}

// @gow1 00064118  SCR_Fog into the light target's set
void plain_fog_apply(Fog* self, C4Obj* o) {
    auto* f = static_cast<PlainFog*>(self);
    LightSet* s = &light_target()->own;
    s->owner = o;
    light_set_colour(s, f->colour, u32(s32(f->word_38)), f->depth, f->mode);
    fog_scroll(s, f, f->speed_u, f->speed_v, f->spin_speed, f->scale);
}

// @gow1 0006451c  SCR_LayeredFog: the same with its three colours and floats
void layered_fog_apply(Fog* self, C4Obj* o) {
    auto* f = static_cast<LayeredFog*>(self);
    LightSet* s = &light_target()->own;
    s->owner = o;
    light_set_colour(s, f->colour, u32(s32(f->word_38)), f->depth, f->mode);
    light_set_layers(f->f[0], f->f[1], f->f[2], s, f->colour, f->v10, f->v20);
    fog_scroll(s, f, f->speed_u, f->speed_v, f->spin_speed, f->scale);
}

// @gow1 0035466c
void plain_fog_dtor(Fog* f) { fog_dtor(f); }
// @gow1 0035462c
void plain_fog_destroy(Fog* f) {
    fog_dtor(f);
    mem::free_checked(f);
}
// @gow1 0035461c
void layered_fog_dtor(Fog* f) { fog_dtor(f); }
// @gow1 003545dc
void layered_fog_destroy(Fog* f) {
    fog_dtor(f);
    mem::free_checked(f);
}

const FogVt k_plain_fog_vt = {plain_fog_dtor, plain_fog_destroy, plain_fog_apply};           // @gow1 004d1b30
const FogVt k_layered_fog_vt = {layered_fog_dtor, layered_fog_destroy, layered_fog_apply};   // @gow1 004d1b18

// @gow1 000639f8  nonzero when the level should show its fog: always in CXT_default, else when the
// viewport camera stands in a visibility zone that sees the level (or the level has no zones)
u32 fog_level_seen(u8* level) {
    const char* cxt = reinterpret_cast<const char*>(ptr<u8>(*reinterpret_cast<be<u32>*>(level + 0x7c)) + 0x34);
    if (sdk::stricmp(cxt, "CXT_default") == 0) return 1;
    u8* owner = ptr<u8>(*reinterpret_cast<be<u32>*>(level + 0x88));
    auto* vp = static_cast<render::View*>(engine::find_named("The_Viewport"));
    u8* sheet = ptr<u8>(*reinterpret_cast<be<u32>*>(owner + 0x19c));
    if (!sheet) return 1;
    auto* head = reinterpret_cast<render::ViewLink*>(&vp->cameras);
    render::ViewLink* l = vp->cameras.next.get();
    if (l == head) return 1;
    auto* cam = reinterpret_cast<engine::WorldNode*>(l->camera.get());
    if (!cam) return 1;
    u8* zones = ptr<u8>(*reinterpret_cast<be<u32>*>(sheet + 0x48));
    const engine::Mat4* m = &cam->local;
    if (s16(cam->joint) != engine::kJointNone) {
        if (u64(cam->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(cam, engine::g_xform_stamp);
        m = &cam->world;
    }
    Vec4 pos;
    pos.x = f32(m->m[12]);
    pos.y = f32(m->m[13]);
    pos.z = f32(m->m[14]);
    pos.w = f32(m->m[15]);
    // PC feature (no PS3 counterpart): anchor fog visibility-zone check to the PS3 eye when pc_camera displaced it.
    float vis_eye[3];
    if (platform::pc_camera::visibility_eye(vis_eye)) {
        pos.x = vis_eye[0];
        pos.y = vis_eye[1];
        pos.z = vis_eye[2];
    }
    return engine::vis_zones_see_level(zones, pos, level);
}

u8* owner_level(C4Obj* o) {
    engine::ObjClass* c = g_006cffd0[1].get();
    return static_cast<u8*>(c->vt->slot_50(c, reinterpret_cast<engine::ObjHdr*>(o->owner.get())));
}

// @gow1 0006407c  the object's level entered: its fog applied when the level is seen
void fog_enter(C4Obj* o) {
    if (fog_level_seen(owner_level(o)) == 0) return;
    auto* f = static_cast<Fog*>(o->type_state.get());
    f->vt->apply(f, o);
}

// @gow1 00064330  the object left: the light target forgets it (and its material's texture)
void fog_leave(C4Obj* o) {
    LightTarget* t = light_target();
    if (t->own.owner.get() != o) return;
    t->own.owner = nullptr;
    g_fog_applied = 0;
    auto* f = static_cast<Fog*>(o->type_state.get());
    if (!f || !f->texture) return;
    if (t->own.texture.get() != f->texture.get()) return;
    t->own.texture = nullptr;
    t->own.flags = u32(t->own.flags) | 1;
}

// @gow1 00063d1c @gow1 00063b30  the light target made with the first fog; the object's enter callback set and the
// texture looked up: "FOG" is TXR_FOG, another name the texture of MAT_<name> (then the leave callback too)
void fog_construct(Fog* f, C4Obj* o, const char* name) {
    f->vt = nullptr;   // (the base table 0x4d1b48)
    f->owner = o;
    if (!light_target()) light_target_create(level_perm_or_innermost());
    o->enter = reinterpret_cast<void*>(fog_enter);
    f->texture = nullptr;
    if (!name || name[0] == 0) return;
    char buf[0x20] = "MAT_";
    std::strcat(buf, name);   // @lib gow1 00323894 strcat
    if (sdk::stricmp("FOG", name) == 0) {
        f->texture = engine::find_named("TXR_FOG");
        return;
    }
    u8* mat = static_cast<u8*>(engine::find_named(buf));
    if (!mat) return;
    void* tex = ptr<void>(*reinterpret_cast<be<u32>*>(ptr<u8>(*reinterpret_cast<be<u32>*>(mat + 0x64)) + 0x38));
    f->texture = tex;
    if (!tex) return;
    f->owner->_38 = bfn<void(C4Obj*)>::to_addr(fog_leave);
}

// @gow1 00064000 @gow1 000643cc  SCR_Fog's state from its words (0x44 bytes, the name at +0x24)
void plain_fog_construct(PlainFog* f, C4Obj* o, const u8* words) {
    fog_construct(f, o, reinterpret_cast<const char*>(words + 0x24));
    f->vt = &k_plain_fog_vt;
    std::memcpy(&f->colour, words, 0x44);   // @lib gow1 0031c028 memcpy
    if (u32(s32(f->word_38)) + 1 > 0x81) f->word_38 = -1;
}

// @gow1 00063f08 @gow1 00063f84  SCR_LayeredFog's (0x70 bytes, the name at +0x50)
void layered_fog_construct(LayeredFog* f, C4Obj* o, const u8* words) {
    fog_construct(f, o, reinterpret_cast<const char*>(words + 0x50));
    f->vt = &k_layered_fog_vt;
    std::memcpy(&f->colour, words, 0x70);   // @lib gow1 0031c028 memcpy
    if (u32(s32(f->word_38)) + 1 > 0x81) f->word_38 = -1;
}

// @gow1 00064448  the run: applied once a frame (by the first fog to run) while its level is seen
void fog_run(Fog* f, C4Obj* o) {
    if (fog_level_seen(owner_level(o)) == 0) return;
    if (u32(s32(render::g_video.frame)) == u32(g_fog_applied)) return;
    f->vt->apply(f, o);
    g_fog_applied = u32(s32(render::g_video.frame));
}

// @gow1 0035479c  @gow1 00354738 @gow1 003577b4 @gow1 00356c68  the release: the state destroyed
void scr_fog_release(C4Obj* o) {
    if (auto* f = static_cast<Fog*>(o->type_state.get())) f->vt->destroy(f);
    o->type_state = nullptr;
}

// @gow1 003549e0  @gow1 003549d4
void scr_fog_run(C4Obj* o) { fog_run(static_cast<Fog*>(o->type_state.get()), o); }

bool c4_runs(C4Obj* o) {
    if (!(u16(o->state) & 4)) return false;
    engine::Instance* owner = o->owner.get();
    return !owner || !(u16(owner->state) & 1);
}

void fog_first_run_rest(C4Obj* o) {
    o->release = scr_fog_release;
    if (!c4_runs(o)) return;
    o->run = scr_fog_run;
    if (s16(o->delay) < 0) return;
    fog_run(static_cast<Fog*>(o->type_state.get()), o);
}

}  // namespace

// @gow1 00354bc0  SCR_Fog's first run
void scr_fog_first_run(C4Obj* o) {
    if (!o->type_state) {
        const u8* words = o->data.get() + u32(o->data_offset);
        auto* f = static_cast<PlainFog*>(mem::alloc(sizeof(PlainFog)));
        plain_fog_construct(f, o, words);
        o->type_state = f;
    }
    fog_first_run_rest(o);
}

// @gow1 00354cbc  SCR_LayeredFog's first run
void scr_layered_fog_first_run(C4Obj* o) {
    if (!o->type_state) {
        const u8* words = o->data.get() + u32(o->data_offset);
        auto* f = static_cast<LayeredFog*>(mem::alloc(sizeof(LayeredFog)));
        layered_fog_construct(f, o, words);
        o->type_state = f;
    }
    fog_first_run_rest(o);
}

}  // namespace gowc::game
