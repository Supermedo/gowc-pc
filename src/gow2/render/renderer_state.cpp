// SuperMedo God of War Collection PC - decompiled GOW2: the static initializer of the renderer state's unit
// (GOW1: src/gow1/render/renderer_state_gow1.cpp). GOW2's state (g_renderer_state, 0x6ba098) is 0x4c bytes
// larger: most fields after R+0x30000 moved by 8 (the shaders) or by 0x38 (the 256 colour records), the owned
// objects at the end by 8, and the 1.0 constants sit elsewhere.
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

struct Deletable;
struct DeletableVt { void (*destruct)(Deletable*); void (*destroy)(Deletable*); };
struct Deletable { bep<const DeletableVt> vt; };
void delete_virtual(u32 off) {
    if (auto* o = static_cast<Deletable*>(ptr(off))) o->vt->destroy(o);
}
CallbackShader* cb(u32 off) { return reinterpret_cast<CallbackShader*>(at(off)); }
}  // namespace

// @gow2 00249f2c
static void renderer_state_init_and_destruction(int initialize, int priority) {
    constexpr u32 S = 0x30000;
    if (initialize == 1) {
        if (priority != 0xffff) return;
        word(0x134964) = 0;
        word(0x13495c) = 0;
        word(0x134960) = 0;
        for (u32 i = 0; i < 8; ++i) construct(reinterpret_cast<BasicShader*>(at(S + 0x870 + i * 0x80)));
        construct(reinterpret_cast<GOWShader*>(at(0xb48c8)));
        for (u32 off = S + 0xd54; off != S + 0x2554; off += 0x18) word(off) = 0xff000000u;
        for (u32 off : {S + 0x4610, 0x134980u, 0x134974u, 0x134978u, 0x13497cu, S + 0x4658}) word(off) = 0;
        for (u32 off = 0x84c; off <= 0x868; off += 4) word(S + off) = 0;
        construct(cb(S + 0x008));
        construct(cb(S + 0x0b0));
        word(S + 0xc80) = 0;
        word(S + 0xc84) = 0;
        construct(cb(S + 0x158));
        for (u32 off : {0xc70u, 0xc74u, 0xc78u, 0xc7cu}) real(S + off) = 1.0f;
        construct(cb(S + 0x200));
        construct(cb(S + 0x2a8));
        for (u32 off = 0x350; off <= 0x36c; off += 4) word(S + off) = 0;
        construct(cb(S + 0x780));
        construct(cb(S + 0x370));
        construct(cb(S + 0x418));
        construct(cb(S + 0x4c0));
        for (u32 off : {0x4550u, 0x4558u, 0x455cu, 0x4648u, 0x464cu, 0x4650u, 0x4654u, 0x4548u, 0x454cu})
            real(S + off) = 1.0f;
        for (u32 off : {0x4554u, 0x4560u, 0x4564u}) word(S + off) = 0;
        construct(cb(S + 0x568));
        construct(cb(S + 0x610));
        construct(cb(S + 0x6b8));
    } else if (initialize == 0 && priority == 0xffff) {
        for (u32 off : {0x6b8u, 0x610u, 0x568u, 0x4c0u, 0x418u, 0x370u, 0x780u, 0x2a8u, 0x200u, 0x158u, 0x0b0u,
                        0x008u})
            destruct(cb(S + off));
        if (void* o = ptr(S + 0x4658)) {   // (GOW2 0x157000, near GOW1's draw context destructor)
            draw_context_destruct(static_cast<DrawContext*>(o));
            mem::free_checked(o);
        }
        if (void* o = ptr(0x134980)) {   // (GOW2 0x152b2c)
            gfx_destruct(static_cast<Gfx*>(o));
            mem::free_checked(o);
        }
        mem::free_checked(ptr(0x13497c));
        delete_virtual(S + 0x4610);
        if (void* o = ptr(0x134978)) {   // the sound event queue
            sound::event_queue_destruct(static_cast<sound::EventQueue*>(o));
            mem::free_checked(o);
        }
        delete_virtual(0x134974);
        destruct(reinterpret_cast<GOWShader*>(at(0xb48c8)));
        for (int i = 7; i >= 0; --i) {
            auto* s = reinterpret_cast<Shader*>(at(S + 0x870 + u32(i) * 0x80));
            s->vt->destruct(s);
        }
        if (void* b = ptr(0x13495c)) mem::free_checked(b);
        word(0x134964) = 0;
        word(0x13495c) = 0;
        word(0x134960) = 0;
    }
}
// @gow2 0024a3c8
void renderer_state_static_init() { renderer_state_init_and_destruction(1, 0xffff); }
// @gow2 0024a3b8
void renderer_state_static_term() { renderer_state_init_and_destruction(0, 0xffff); }

}  // namespace gowc::render
