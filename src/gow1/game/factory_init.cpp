// SuperMedo God of War Collection PC - decompiled GOW1: the engine init ("CGameObjectFactoryGame recreated"),
// called once by app_setup with the game's per-frame callback. It makes, in the renderer state R (0x563a78):
// the system-utility manager, the trophy thread, the data root, the asset manager with its five factories,
// the package loader and its asset directory, the renderer (with the screen layouts of the four output
// modes) and the object at R+0x34664.
#include <cstdio>
#include <cstring>

#include "gowc/game.h"

#include "gow1/assets/asset_manager.h"
#include "gow1/core/log.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/media.h"
#include "gow1/platform/sysutil_manager.h"
#include "gow1/platform/trophy.h"
#include "gow1/render/gfx.h"
#include "gow1/render/effect_file.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/font.h"
#include "gow1/render/model_file.h"

namespace gowc::render {
extern u8 g_renderer_state[GOWC_PICK(0x134980, 0x1349cc)];
// R+0x134950: the GS packet handles (render/gs_packet.cpp: a reference into the state block; its words
// R+0x134954.. are that vector's first/last/end)
extern ps3std::vector<be<u32>>& g_gs_packet_handles;   // 0x6983c8
}

extern "C" {
extern gowc::u8 g_007fd4e0[];    // the forced reference the log line prints
}

namespace gowc::game {

namespace {

u8* R(u32 off) { return render::g_renderer_state + off; }
// the renderer state's slots this init fills (GOW2 0x24a3d8: the same fields at other offsets)
constexpr u32 kFrameFn = GOWC_PICK(0x34624, 0x3460c);        // the game's per-frame callback
constexpr u32 kAssets = GOWC_PICK(0x34628, 0x34610);         // the asset manager
constexpr u32 kDrawContext = GOWC_PICK(0x34664, 0x34658);    // the draw context
constexpr u32 kPacketHandles = GOWC_PICK(0x134954, 0x13495c);   // the GS packet handles' {first, last, end}
constexpr u32 kSysutil = GOWC_PICK(0x13496c, 0x134974);      // the system-utility manager
constexpr u32 kLoader = GOWC_PICK(0x134974, 0x13497c);       // the package loader
constexpr u32 kGfx = GOWC_PICK(0x134978, 0x134980);          // the renderer (Gfx)
template <class T>
bep<T>& slot(u32 off) { return *reinterpret_cast<bep<T>*>(R(off)); }

struct Deletable;
struct DeletableVt { void (*dtor)(Deletable*); void (*destroy)(Deletable*); };
struct Deletable { bep<const DeletableVt> vt; };

using render::ScreenLayout;
using render::ScreenLayouts;

// a {begin, end, capacity} buffer of words (the GS packet handles at R+0x134954), given room for 0x1000 entries
struct WordBuffer {
    bep<be<u32>> begin, end, capacity;
};

void reserve_words(WordBuffer& b) {
    if (b.begin && u32(b.capacity.get() - b.begin.get()) > 0xfff) return;
    auto* buf = static_cast<be<u32>*>(mem::alloc_aligned(0x4000, 4));
    be<u32>* d = buf;
    for (be<u32>* s = b.begin; s != b.end.get(); ++s) *d++ = *s;
    u32 n = 0;
    if (b.begin) {
        n = u32(b.end.get() - b.begin.get());
        mem::free_checked(b.begin.get());
    }
    b.begin = buf;
    b.capacity = buf + 0x1000;
    b.end = buf + n;
}

void add_factory(u32 type, void (*fn)()) {
    assets::AssetFactory f;
    assets::asset_factory_make(&f, 0, fn);
    assets::asset_manager_add_factory(slot<assets::AssetManager>(kAssets), type, f);
    if (f.owner.pn) render::shared_release(f.owner.pn.get());
}

constexpr u32 fourcc(const char (&s)[5]) {
    return (u32(u8(s[0])) << 24) | (u32(u8(s[1])) << 16) | (u32(u8(s[2])) << 8) | u32(u8(s[3]));
}

}  // namespace

// @gow1 00156480 @gow2 0024a3d8  (GOW1 calls the draw context constructor through its clone 0x1fd8b4, the same C++)
void engine_init(void (*frame)()) {
    *reinterpret_cast<bfn<void()>*>(R(kFrameFn)) = frame;
    mem::heap_push(mem::g_heaps.bp);
    core::log_printf("CGameObjectFactoryGame recreated. Forceref: %x\n", addr_of(g_007fd4e0));
    reserve_words(*reinterpret_cast<WordBuffer*>(R(kPacketHandles)));   // the GS packet handles' words (R+0x134954)

    auto* sys = static_cast<platform::SysutilManager*>(mem::alloc(sizeof(platform::SysutilManager)));
    platform::sysutil_manager_construct(sys);
    Deletable* old_sys = slot<Deletable>(kSysutil);
    slot<platform::SysutilManager>(kSysutil) = sys;
    if (old_sys) old_sys->vt->destroy(old_sys);

    platform::trophy_init();

    char path[0x104];
    std::memset(path, 0, sizeof path);
    std::sprintf(path, "%s../bp", media::media_root());
    media::set_data_root(path);

    auto* am = static_cast<assets::AssetManager*>(mem::alloc(sizeof(assets::AssetManager)));
    assets::asset_manager_construct(am);
    assets::AssetManager* old_am = slot<assets::AssetManager>(kAssets);
    slot<assets::AssetManager>(kAssets) = am;
    if (old_am) old_am->vt->destroy(old_am);
    add_factory(fourcc("ctxr"), reinterpret_cast<void (*)()>(render::texture_factory));
    add_factory(fourcc("cfon"), reinterpret_cast<void (*)()>(render::font_factory));
    add_factory(fourcc(".cfx"), reinterpret_cast<void (*)()>(render::effect_factory));
    add_factory(fourcc("cmdl"), reinterpret_cast<void (*)()>(render::mesh_factory));
    add_factory(fourcc("cgmd"), reinterpret_cast<void (*)()>(render::game_model_factory));

    auto* loader = static_cast<assets::PackageLoader*>(mem::alloc(sizeof(assets::PackageLoader)));
    assets::package_loader_construct(loader, slot<assets::AssetManager>(kAssets));
    mem::free_checked(slot<void>(kLoader).get());
    slot<assets::PackageLoader>(kLoader) = loader;
    assets::g_package_loader = loader;
    auto* dir = static_cast<assets::AssetDirectory*>(mem::alloc(sizeof(assets::AssetDirectory)));
    assets::asset_directory_construct(dir);
    loader->vt->set_directory(loader, dir);

    ScreenLayouts layouts;
    layouts.modes = &layouts.mode[0];
    layouts.count = 4;
    layouts.capacity = 4;
    layouts._0c = 0;
    const f32 aspect = 16.0f / 9.0f;
    layouts.mode[0] = {1, aspect, 0x500, 0x4c0, 0x500, 0x2d0, 0x2ac, 0x2d0};
    layouts.mode[1] = {1, aspect, 0x3c0, 0x390, 0x3c0, 0x438, 0x402, 0x438};
    layouts.mode[2] = {1, aspect, 0x2d0, 0x29a, 0x2bc, 0x1e0, 0x1bc, 0x1d4};
    layouts.mode[3] = {0, aspect, 0x2d0, 0x29a, 0x2bc, 0x1e0, 0x14d, 0x15e};
    void* renderer = mem::alloc(0x310);
    render::gfx_construct(static_cast<render::Gfx*>(renderer), slot<assets::PackageLoader>(kLoader), &layouts);
    void* old_renderer = slot<void>(kGfx);
    slot<void>(kGfx) = renderer;
    if (old_renderer) {
        render::gfx_destruct(static_cast<render::Gfx*>(old_renderer));
        mem::free_checked(old_renderer);
    }

    void* obj = mem::alloc(0xa8);
    render::draw_context_construct(static_cast<render::DrawContext*>(obj));
    void* old_obj = slot<void>(kDrawContext);
    slot<void>(kDrawContext) = obj;
    if (old_obj) {
        render::draw_context_destruct(static_cast<render::DrawContext*>(old_obj));
        mem::free_checked(old_obj);
    }

    render::create_screen_targets();
    render::init_render_passes();
    mem::heap_pop();
}

}  // namespace gowc::game
