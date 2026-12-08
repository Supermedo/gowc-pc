// SuperMedo God of War Collection PC - decompiled GOW1 (P15/P27): the static initializer of the renderer state's
// unit, which builds its shader objects (moved verbatim out of renderer_state.cpp, so gow2
// shares the rest; GOW2's own is src/gow2/render/renderer_state.cpp).
#include <initializer_list>

#include "gowc/types.h"
#include "gow1/mem/heap.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/gfx.h"
#include "gow1/render/shader.h"
#include "gow1/sound/event_queue.h"

namespace gowc::render {

extern u8 g_renderer_state[];

namespace {
u8* at(u32 off) { return g_renderer_state + off; }
be<u32>& word(u32 off) { return *reinterpret_cast<be<u32>*>(at(off)); }
be<f32>& real(u32 off) { return *reinterpret_cast<be<f32>*>(at(off)); }
void* ptr(u32 off) { return reinterpret_cast<void*>(uintptr_t(u32(word(off)))); }

// an object with a virtual deleting destructor in slot 1
struct Deletable;
struct DeletableVt { void (*destruct)(Deletable*); void (*destroy)(Deletable*); };
struct Deletable { bep<const DeletableVt> vt; };
void delete_virtual(u32 off) {
    if (auto* o = static_cast<Deletable*>(ptr(off))) o->vt->destroy(o);
}
template <void (*Dtor)(void*)>
void delete_owned(u32 off) {
    if (void* o = ptr(off)) {
        Dtor(o);
        mem::free_checked(o);
    }
}
}  // namespace

// @gow1 00155fd4
static void renderer_init_and_destruction(int initialize, int priority) {
    constexpr u32 S = 0x30000;   // r31
    if (initialize == 1) {
        if (priority != 0xffff) return;
        word(0x13495c) = 0;
        word(0x134954) = 0;
        word(0x134958) = 0;
        for (u32 i = 0; i < 8; ++i) construct(reinterpret_cast<BasicShader*>(at(0x30868 + i * 0x80)));
        construct(reinterpret_cast<GOWShader*>(at(0xb48c0)));
        for (u32 off = 0x30d1c; off != S + 0x251c; off += 0x18) word(off) = 0xff000000u;
        word(S + 0x4628) = 0;
        word(0x134978) = 0;
        word(0x13496c) = 0;
        word(0x134970) = 0;
        word(0x134974) = 0;
        word(S + 0x4664) = 0;
        for (u32 off = 0x844; off <= 0x860; off += 4) word(S + off) = 0;
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x008)));
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x0b0)));
        word(S + 0xc70) = 0;
        word(S + 0xc74) = 0;
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x158)));
        for (u32 off : {0x458cu, 0x4590u, 0x4594u, 0x4598u}) real(S + off) = 1.0f;   // TOC 0x4ff818
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x200)));
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x2a8)));
        for (u32 off = 0x350; off <= 0x36c; off += 4) word(S + off) = 0;
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x780)));
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x370)));
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x418)));
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x4c0)));
        for (u32 off : {0x4518u, 0x4520u, 0x4524u, 0x4654u, 0x4658u, 0x465cu, 0x4660u, 0x4510u, 0x4514u})
            real(S + off) = 1.0f;
        for (u32 off : {0x451cu, 0x4528u, 0x452cu}) word(S + off) = 0;
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x568)));
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x610)));
        construct(reinterpret_cast<CallbackShader*>(at(S + 0x6b8)));
    } else if (initialize == 0 && priority == 0xffff) {
        for (u32 off : {0x6b8u, 0x610u, 0x568u, 0x4c0u, 0x418u, 0x370u, 0x780u, 0x2a8u, 0x200u, 0x158u, 0x0b0u,
                        0x008u})
            destruct(reinterpret_cast<CallbackShader*>(at(S + off)));
        if (void* o = ptr(S + 0x4664)) {
            draw_context_destruct(static_cast<DrawContext*>(o));
            mem::free_checked(o);
        }
        if (void* o = ptr(0x134978)) {
            gfx_destruct(static_cast<Gfx*>(o));
            mem::free_checked(o);
        }
        mem::free_checked(ptr(0x134974));
        delete_virtual(S + 0x4628);
        if (void* o = ptr(0x134970)) {   // the sound event queue
            sound::event_queue_destruct(static_cast<sound::EventQueue*>(o));
            mem::free_checked(o);
        }
        delete_virtual(0x13496c);
        auto* gow = reinterpret_cast<GOWShader*>(at(0xb48c0));
        gow->vt = &g_gow_shader_vt;
        destruct(static_cast<Shader*>(gow));
        for (int i = 7; i >= 0; --i) {
            auto* s = reinterpret_cast<Shader*>(at(0x30868 + i * 0x80));
            s->vt->destruct(s);
        }
        if (void* b = ptr(0x134954)) mem::free_checked(b);
        word(0x13495c) = 0;
        word(0x134954) = 0;
        word(0x134958) = 0;
    }
}
// @gow1 00156470
void renderer_static_init() { renderer_init_and_destruction(1, 0xffff); }
// @gow1 00156460
void renderer_static_term() { renderer_init_and_destruction(0, 0xffff); }

}  // namespace gowc::render
